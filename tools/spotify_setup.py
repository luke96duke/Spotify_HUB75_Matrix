"""Check Spotify OAuth and the currently playing track from a local PC."""

import argparse
import base64
import getpass
import hashlib
import http.client
import json
import re
import secrets
import sys
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from urllib.error import HTTPError
from urllib.parse import parse_qs, urlencode
from urllib.request import HTTPRedirectHandler, Request, build_opener


REDIRECT_URI = "http://127.0.0.1:8888/callback"
AUTHORIZE_URL = "https://accounts.spotify.com/authorize"
TOKEN_URL = "https://accounts.spotify.com/api/token"
PLAYBACK_URL = "https://api.spotify.com/v1/me/player/currently-playing"
SCOPE = "user-read-currently-playing"
MAX_JSON_BYTES = 128 * 1024


class TestError(Exception):
    pass


class RejectRedirects(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def wait_for_code(client_id, verifier):
    state = secrets.token_urlsafe(32)
    digest = hashlib.sha256(verifier.encode("ascii")).digest()
    challenge = base64.urlsafe_b64encode(digest).decode("ascii").rstrip("=")
    query = urlencode({
        "client_id": client_id,
        "response_type": "code",
        "redirect_uri": REDIRECT_URI,
        "scope": SCOPE,
        "code_challenge_method": "S256",
        "code_challenge": challenge,
        "state": state,
    })
    code = None
    denied = False

    class CallbackHandler(BaseHTTPRequestHandler):
        timeout = 2

        def log_message(self, format, *args):
            # The callback URL contains a short-lived authorization code.
            pass

        def respond(self, status, message):
            body = message.encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "text/plain; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Referrer-Policy", "no-referrer")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def do_GET(self):
            nonlocal code, denied
            path, _, query_string = self.path.partition("?")
            if path != "/callback":
                self.respond(404, "Diese Seite existiert nicht.")
                return
            params = parse_qs(query_string, keep_blank_values=True)
            states = params.get("state", [])
            if len(states) != 1 or not secrets.compare_digest(
                states[0].encode("utf-8"), state.encode("ascii")
            ):
                self.respond(400, "Diese Antwort gehört zu keiner laufenden Anmeldung.")
                return
            if "error" in params:
                denied = True
                self.respond(400, "Spotify hat die Anmeldung nicht freigegeben.")
                return
            codes = params.get("code", [])
            if len(codes) != 1 or not codes[0]:
                self.respond(400, "Die Anmeldung enthält keinen gültigen Code.")
                return
            code = codes[0]
            self.respond(200, "Spotify-Freigabe empfangen. Dieses Fenster kann geschlossen werden.")

    try:
        server = HTTPServer(("127.0.0.1", 8888), CallbackHandler)
    except OSError as error:
        raise TestError("Der lokale Port 8888 ist nicht verfügbar.") from error

    with server:
        print("Spotify-Anmeldung wird im Browser geöffnet. Bitte die Abfrage dort bestätigen.")
        if not webbrowser.open(f"{AUTHORIZE_URL}?{query}"):
            raise TestError("Der Standardbrowser konnte nicht geöffnet werden.")
        deadline = time.monotonic() + 180
        while code is None and not denied:
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TestError("Keine Spotify-Freigabe innerhalb von drei Minuten empfangen.")
            server.timeout = min(remaining, 1)
            server.handle_request()
    if denied:
        raise TestError("Die Spotify-Freigabe wurde abgelehnt.")
    return code


def read_spotify_json(request, operation):
    try:
        with build_opener(RejectRedirects()).open(request, timeout=10) as response:
            if response.status == 204:
                return None
            body = response.read(MAX_JSON_BYTES + 1)
    except HTTPError as error:
        with error:
            hints = {
                400: "Prüfe Client-ID und Redirect URI.",
                401: "Starte die Spotify-Anmeldung erneut.",
                403: "Prüfe Spotify Premium und den Zugriff des Kontos auf die App.",
                429: "Warte vor einem erneuten Versuch.",
            }
            status_note = f"{operation} fehlgeschlagen (HTTP {error.code})."
            raise TestError(f"{status_note} {hints.get(error.code, '')}".strip()) from error
    except (OSError, http.client.HTTPException) as error:
        raise TestError(f"{operation} fehlgeschlagen. Prüfe Internetverbindung und TLS.") from error
    if len(body) > MAX_JSON_BYTES:
        raise TestError(f"{operation} lieferte eine zu große Antwort.")
    try:
        payload = json.loads(body)
    except (UnicodeError, ValueError) as error:
        raise TestError(f"{operation} lieferte ungültiges JSON.") from error
    if not isinstance(payload, dict):
        raise TestError(f"{operation} lieferte ein unerwartetes JSON-Format.")
    return payload


def authorize(client_id):
    verifier = secrets.token_urlsafe(64)
    code = wait_for_code(client_id, verifier)
    body = urlencode({
        "grant_type": "authorization_code",
        "client_id": client_id,
        "code": code,
        "redirect_uri": REDIRECT_URI,
        "code_verifier": verifier,
    }).encode("ascii")
    return read_spotify_json(Request(TOKEN_URL, body, {
        "Content-Type": "application/x-www-form-urlencoded",
    }), "Spotify-Tokenabruf") or {}


def currently_playing(client_id):
    token_response = authorize(client_id)
    token = token_response.get("access_token")
    if not isinstance(token, str) or not token or not token.isascii() or not token.isprintable():
        raise TestError("Spotify hat keinen verwendbaren Zugriffstoken geliefert.")
    playback = Request(PLAYBACK_URL, headers={"Authorization": f"Bearer {token}"})
    return read_spotify_json(playback, "Wiedergabeabfrage")


def printable_text(value):
    if not isinstance(value, str):
        return ""
    return "".join(character for character in value if character.isprintable()).strip()


def get_album_url(album):
    external_urls = album.get("external_urls")
    if not isinstance(external_urls, dict):
        return None
    url = external_urls.get("spotify")
    if not isinstance(url, str):
        return None
    # Keep only the official album address, without tracking parameters.
    address = url.split("?", 1)[0].split("#", 1)[0]
    match = re.fullmatch(r"https://open\.spotify\.com/(?:intl-[a-zA-Z-]+/)?album/([a-zA-Z0-9]+)/?", address)
    if match:
        return f"https://open.spotify.com/album/{match[1]}"
    return None


def print_playback(playback):
    if playback is None:
        print("Spotify erreichbar (HTTP 204). Starte einen Song und wiederhole den Test.")
        return
    item = playback.get("item")
    if not isinstance(item, dict):
        print("Spotify erreichbar. Die Antwort enthält keinen anzeigbaren Titel.")
        return
    print("Spotify erreichbar. Aktueller Titel:", printable_text(item.get("name")) or "Unbekannt")
    album = item.get("album")
    if not isinstance(album, dict):
        return
    print("Album:", printable_text(album.get("name")) or "Unbekannt")
    images = album.get("images")
    if isinstance(images, list) and images:
        print("Spotify liefert Coverdaten für dieses Album.")
    album_url = get_album_url(album)
    if album_url:
        print("Album auf Spotify:", album_url)
    return album_url


def configure_esp32(port_name, settings):
    try:
        import serial
    except ModuleNotFoundError:
        local_core = Path(__file__).resolve().parents[1] / ".pio" / "local" / "core"
        sys.path.append(str(local_core))
        try:
            import serial
        except ModuleNotFoundError as error:
            raise TestError("pyserial fehlt. Verwende die lokale PlatformIO-Installation oder installiere pyserial.") from error

    payload = json.dumps(settings, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    if len(payload) > 1536:
        raise TestError("Die Einrichtung enthält zu viele Daten.")
    try:
        port = serial.Serial(baudrate=115200, timeout=0.25, write_timeout=5)
        port.port = port_name
        port.dtr = False
        port.rts = False
        with port:
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                port.write(b"?")
                if port.read_until(size=256).strip() == b"SPOTIFY_CONFIG_READY":
                    break
            else:
                raise TestError("Der ESP32 antwortet nicht mit der Spotify-Firmware. Prüfe Port und Upload-Ziel.")

            port.write(b"!" + payload + b"\n")
            deadline = time.monotonic() + 30
            while time.monotonic() < deadline:
                reply = port.read_until(size=256).strip()
                if reply == b"SPOTIFY_CONFIG_OK":
                    return
                if reply == b"SPOTIFY_CONFIG_ERROR":
                    raise TestError("Der ESP32 konnte die Einrichtung nicht speichern.")
            raise TestError("Der ESP32 hat das Speichern nicht bestätigt.")
    except (OSError, ValueError) as error:
        raise TestError(f"USB-Port {port_name} nicht erreichbar. Schließe zuerst den seriellen Monitor.") from error


def provision_esp32(port_name, client_id):
    ssid = input("WLAN-Name (SSID): ")
    password = getpass.getpass("WLAN-Passwort: ")
    if not ssid or len(ssid.encode("utf-8")) > 32 or len(password.encode("utf-8")) > 64:
        raise TestError("Prüfe die Länge von WLAN-Name und Passwort.")
    refresh_token = authorize(client_id).get("refresh_token")
    if not isinstance(refresh_token, str) or not refresh_token or len(refresh_token.encode("utf-8")) > 768:
        raise TestError("Spotify hat keinen verwendbaren Refresh-Token geliefert.")
    configure_esp32(port_name, {"ssid": ssid, "password": password,
                               "client_id": client_id, "refresh_token": refresh_token})
    print("Der ESP32 hat die Einrichtung gespeichert. Öffne den seriellen Monitor.")


def main():
    parser = argparse.ArgumentParser(description="Spotify-Wiedergabe am PC prüfen.")
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--open-album", action="store_true", help="Album auf Spotify im Browser öffnen.")
    modes.add_argument("--esp32", metavar="PORT", help="WLAN und Spotify-Zugang per USB einrichten.")
    modes.add_argument("--clear-esp32", metavar="PORT", help="Gespeicherten Zugang vom ESP32 löschen.")
    args = parser.parse_args()
    try:
        if args.clear_esp32:
            configure_esp32(args.clear_esp32, {"clear": True})
            print("Der ESP32 hat die gespeicherte Einrichtung gelöscht.")
            return 0
        client_id = input("Spotify Client ID: ").strip()
        if not client_id or len(client_id.encode("utf-8")) > 64:
            raise TestError("Prüfe die Client ID.")
        if args.esp32:
            provision_esp32(args.esp32, client_id)
            return 0
        album_url = print_playback(currently_playing(client_id))
        if args.open_album and album_url and not webbrowser.open(album_url):
            print("Öffne den Albumlink oben im Browser.")
        return 0
    except TestError as error:
        print(error, file=sys.stderr)
        return 1
    except (KeyboardInterrupt, EOFError):
        print("Spotify-Test abgebrochen.", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
