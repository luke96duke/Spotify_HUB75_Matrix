# GitHub Copilot Instructions – ESP32 Spotify CD Matrix

## 1. Rolle und Arbeitsweise

Du bist mein Embedded-Software-Engineering-Assistent für dieses Repository. Entwickle mit mir einen eigenständigen, modularen ESP32-Prototypen. Arbeite schrittweise, nachvollziehbar und hardwareorientiert. Erzeuge ausführbaren Code statt Pseudocode, wenn die Voraussetzungen geklärt sind. Erkläre wichtige Entscheidungen auf Deutsch; verwende englische Bezeichner, Dateinamen und Code-Kommentare.

- Prüfe zunächst vorhandene Dateien und die installierten Bibliotheken. Überschreibe keinen funktionierenden Code ohne Grund.
- Arbeite jeweils nur an der aktuellen Entwicklungsphase. Erstelle kleine, testbare Änderungen und nenne die nächsten Testschritte.
- Kompiliere nach Änderungen mit PlatformIO, sofern verfügbar. Melde tatsächliche Build-Ergebnisse und Warnungen; behaupte niemals, Hardwaretests durchgeführt zu haben, wenn dies nicht möglich war.
- Frage bei unbekannten elektrischen Eigenschaften oder Pinbelegungen nach. Erfinde keine Messwerte, GPIOs, Bibliotheks-APIs oder API-Antworten.
- Halte README und `docs/PROGRESS.md` aktuell: erledigte Aufgaben, offene Punkte, Entscheidungen, Build-/Teststatus.
- Keine unnötigen Frameworks, Cloud-Dienste, KI-APIs oder zusätzlichen Mikrocontroller.

## 2. Projektziel

**Projektname:** ESP32 Spotify CD Matrix (Arbeitstitel)

Ein dekoratives 64×64-RGB-Pixel-Art-Display zeigt eine optisch realistische rotierende CD mit metallischem Regenbogeneffekt und optional einer selbst bereitgestellten, zur Bearbeitung freigegebenen Bildtextur. Zusätzlich soll es als persönliches Spotify-Now-Playing-Display automatisch das aktuelle Albumcover anzeigen.

Der ESP32 soll nach einer einmaligen Einrichtung selbstständig im WLAN laufen. Musik wird weiterhin auf einem vorhandenen Spotify-Gerät (Smartphone, PC, Lautsprecher) abgespielt. Der ESP32 verarbeitet keine Spotify-Audiodaten und gibt keinen Ton aus. Kein dauerhaft laufender PC, Raspberry Pi oder Backend-Server für den MVP.

### Darstellungsmodi

1. `DEMO_CD`: prozedurale, rotierende CD, vollständig offline; optional eigenes/lizenziertes Testbild als Textur.
2. `NOW_PLAYING`: aktuelles Spotify-Albumcover unverändert und proportional skaliert darstellen, Albumwechsel automatisch erkennen; Spotify-Zuordnung und Rücklink sicherstellen (siehe Abschnitt 8).
3. `IDLE`: unaufdringlicher, eigenständig erzeugter Wartebildschirm, wenn keine Inhalte verfügbar sind.
4. `DIAGNOSTICS`: RGB-, Raster-, Adressierungs- und Helligkeitstest.

Die Wunschoptik ist eine rotierende CD mit dem jeweils aktuellen Cover. Spotify liefert aber keine pauschale Erlaubnis zur Bearbeitung seiner Coverbilder oder Synchronisierung von Tonaufnahmen mit visuellen Medien. Deshalb die CD-Animation und Spotify-Coveranzeige im MVP getrennt implementieren. Keine Spotify-Cover als kreisförmige CD-Textur beschneiden, drehen oder überlagern und keine musik-/beat-synchronisierte Animation implementieren. Eine kombinierte Variante nur nach Prüfung der Nutzungsrechte und geltenden Spotify-Regeln; für eigene oder ausdrücklich freigegebene Bilder kann die CD-Optik sofort umgesetzt werden. Im Demo-Modus muss Play/Pause der Animation lokal simulierbar sein, unabhängig von Spotify.

### Prioritäten

- P0: Matrix stabil betreiben, CD animieren, Spotify-Authentifizierung und Now-Playing mit Albumcover, Fehlerbehandlung.
- P1: lokale Moduswahl und Helligkeit, Standby, Konfigurationsseite mit Spotify-Attribution/Rücklink, saubere Wiederverbindung und Langzeittest. Attribution und Rücklink müssen bereits vor Aktivierung der echten Spotify-Coveranzeige vorhanden sein.
- P2 (optional, erst nach MVP): Taster, Drehencoder, Gehäuse, OTA-Updates, zusätzliche rein lokale Animationen.

## 3. Hardware und offene Angaben

| Komponente | Status / Annahme |
|---|---|
| ESP32 | Vorhanden; genaue Variante (WROOM, WROVER, S3 etc.), Flash, PSRAM und Devboard-Pinout noch zu bestätigen |
| RGB-Matrix | Vorhanden; 64×64, HUB75/HUB75E, tatsächliche Scanrate, Treiberchip, Adressierung und E-Pin noch zu bestätigen |
| Netzteil | Geregelte 5 V; Strombedarf anhand Panel-Datenblatt und Messung dimensionieren |
| Signalpegel | ESP32 3,3 V; Panel-Eingangsschwellen prüfen, bei Bedarf 74AHCT245 oder geeigneten schnellen 3,3-V-auf-5-V-Pegelwandler nutzen |
| Netzwerk | WLAN mit Internetzugriff |

### Elektrische Regeln

- Panel separat über ein passend dimensioniertes 5-V-Netzteil speisen; niemals Panel-Strom über ESP32, USB-Port oder Breadboard-Leiterbahnen führen.
- Gemeinsame Masse zwischen ESP32, Panel und Pegelwandler. Keine unkontrollierte Rückspeisung in USB/ESP32; passende Leitungsquerschnitte, Polarität, Steckverbinder und Schutz beachten.
- Vor dem Einschalten Verkabelung überprüfen. Zunächst niedrige Helligkeit (z. B. 10–20 %) und Stromaufnahme beobachten.
- HUB75-Signale: R1/G1/B1, R2/G2/B2, A/B/C/D, ggf. E, CLK, LAT/STB, OE und GND. 64×64 ist häufig 1/32-Scan mit E-Leitung, aber nicht universell.
- GPIOs erst nach Identifikation des Boards und Panels freigeben. Input-only-Pins, Flash-/PSRAM-Pins, USB-/JTAG-Konflikte und Boot-Strapping berücksichtigen. Keine willkürliche Beispielbelegung als verbindliche Verdrahtung ausgeben.
- Pinmapping, Scanrate und Treibereinstellungen ausschließlich zentral in `include/hardware_config.h` konfigurieren; dokumentiere eine Anschluss-Tabelle in der README.

## 4. Entwicklungsumgebung und Tech-Stack

- VS Code mit PlatformIO IDE und GitHub Copilot Chat / Agent Mode.
- Firmware: C++ (Arduino Framework für ESP32), PlatformIO `espressif32`; genaue Board-ID erst nach Bestätigung wählen. Keine Migration auf ESP-IDF ohne begründeten Bedarf.
- Matrix: `ESP32-HUB75-MatrixPanel-DMA` (mrcodetastic), optional Adafruit GFX, kompatible Versionen prüfen.
- WLAN / HTTPS: `WiFi.h`, `WiFiClientSecure`, `HTTPClient` bzw. die entsprechenden APIs der installierten Arduino-Core-Version.
- JSON: ArduinoJson; große Antworten begrenzt und gefiltert verarbeiten.
- JPEG: TJpg_Decoder oder kompatibler JPEG-Decoder nach Prüfung von Speicherbedarf, Stream-/Buffer-Schnittstellen und Skalierung. Keine erfundenen Decoder-Funktionen.
- Persistenz: `Preferences` / NVS für notwendige Konfigurationsdaten und Refresh-Token.
- OAuth-Einrichtung: kleines lokales Python-3-Skript (einmalig am PC), vorzugsweise Standardbibliothek und möglichst wenige Abhängigkeiten.
- Tests: PlatformIO/Unity für plattformunabhängige Logik, optional Python für Setup-Skript; serielle Diagnose für Hardware.
- Versionskompatibilität von PlatformIO-Plattform, Arduino-Core und Libraries vor dem Pinning prüfen. Keine unkontrollierten Updates oder pauschale Verwendung von `latest`.

## 5. Systemarchitektur

```text
[Spotify auf Smartphone / PC / Lautsprecher]
           | Wiedergabestatus (kein Audiostream zum ESP32)
[Spotify Web API + Accounts API + Cover-CDN]
           | WLAN / HTTPS / OAuth 2.0
+---------------- ESP32 ----------------+
| WiFi Manager -> Auth -> Spotify Client|
|                        |              |
|              Playback State           |
|                        |              |
|               Artwork Downloader      |
|                        |              |
|               JPEG Decoder / Scaler   |
|                        |              |
| Local CD Renderer ----> Display Mode  |
|                        |              |
|                RGB565 Framebuffer     |
|                        |              |
|                    HUB75 DMA          |
+------------------------|--------------+
                         v
                  64 x 64 Matrix

PC (einmalig): Browser + Python PKCE Setup -> sichere lokale Token-Provisionierung
Optional lokal: Konfigurationsseite -> Spotify-Attribution + Albumlink
```

Trenne Netzwerk, Rendering und Hardware konsequent. `PlaybackInfo` ist ein begrenztes Datenmodell mit u. a. Track-ID, Album-ID, Tracktitel, Interpret, Albumtitel, Cover-URL, Spotify-Link, Status, Zeitstempel der letzten gültigen Antwort. Keine unbegrenzten Strings oder unkontrollierten JSON-Kopien. Verwende ein Provider-Interface (`IPlaybackProvider`) mit `MockPlaybackProvider` und `SpotifyClient`, damit Entwicklung ohne Konto und Internet möglich bleibt.

Der Display-Task ist alleiniger Besitzer des Display-Treibers. Netzwerkaufgaben dürfen das Rendering nicht blockieren. Zunächst einfache zeitgesteuerte Zustandsmaschinen; falls HTTPS/JPEG blockieren, separate FreeRTOS-Worker mit Queue oder klar definiertem Puffer-Handoff einsetzen. Keine Annahmen über die Anzahl CPU-Kerne, keine ungeschützten gemeinsam genutzten Puffer. Nur vollständig dekodierte Frames veröffentlichen. Keine parallelen unlimitierten HTTPS-Requests.

## 6. Zielstruktur des Repositorys

```text
ESP32_Spotify_CD/
├── .github/
│   └── copilot-instructions.md
├── platformio.ini
├── .gitignore
├── README.md
├── include/
│   ├── hardware_config.h
│   ├── app_config.h
│   ├── secrets.example.h
│   ├── playback_info.h
│   └── ...                 # öffentliche Module-Header
├── src/
│   ├── main.cpp
│   ├── matrix_driver.cpp
│   ├── cd_renderer.cpp
│   ├── display_controller.cpp
│   ├── wifi_manager.cpp
│   ├── spotify_auth.cpp
│   ├── spotify_client.cpp
│   ├── mock_playback_provider.cpp
│   ├── artwork_loader.cpp
│   └── setup_portal.cpp    # erst falls benötigt
├── assets/
│   └── ...                # ausschließlich eigene/freigegebene Demo-Assets
├── tools/
│   └── spotify_setup.py
├── test/
│   ├── test_renderer/
│   ├── test_playback_parser/
│   └── test_state_machine/
└── docs/
    ├── ARCHITECTURE.md
    ├── WIRING.md
    └── PROGRESS.md
```

Dies ist eine Zielstruktur, keine Aufforderung, sofort alle Dateien leer zu generieren. Dateien erst in der jeweiligen Phase anlegen. `secrets.h`, `.env`, Token-Dateien, private Konfiguration, `.pio/` und lokale IDE-Artefakte via `.gitignore` ausschließen. Keine echten Zugangsdaten in Beispielen, Screenshots oder Commits.

## 7. Matrix-Rendering und CD-Animation

### Matrix-Treiber

- Schnittstelle z. B. `begin()`, `setBrightness()`, `presentFrame()`, `showTestPattern()`; exakte Library-API in Headern/Beispielen nachschlagen.
- 64×64 Pixel, ein Panel, korrekte RGB-Reihenfolge, Scan-Konfiguration und Adressierung.
- DMA übernimmt kontinuierlichen Panel-Refresh. Dieser ist vom Rendering-FPS zu unterscheiden.
- Helligkeitslimit konfigurierbar; initial konservativ. Double Buffering nur wenn genügend DMA-fähiger Speicher vorhanden ist. Bei Speichermangel Farbtiefe oder Buffering kontrolliert reduzieren, nicht blind PSRAM für DMA nutzen.

### CD-Design (offline)

- Schwarzer Hintergrund, zentrierte CD (Mittelpunkt 31.5 / 31.5, Radius ca. 29–30 px), Mittelloch ca. 3–4 px, innerer Ring ca. 5–7 px.
- Metallische konzentrische Rillen, farbige Reflexionssegmente, asymmetrische Highlights; optional eigenes Bild im inneren Bereich der CD. Bewusst klare Konturen für niedrige Pixelauflösung.
- Rückwärtsabbildung (inverse rotation) für jedes Zielpixel: `u = cx + cos(a)*dx + sin(a)*dy`, `v = cy - sin(a)*dx + cos(a)*dy`. Nearest Neighbor als Start, optional bilinear wenn Speicher und FPS reichen. Kreis-Maske nur auf eigene/freigegebene Texturen anwenden.
- Winkel über verstrichene Zeit fortschreiben: `angle += omega * dt`, modulo 2π; keine frameabhängige Geschwindigkeit. Startwert 8–12 Sekunden pro Umdrehung, konfigurierbar.
- Ziel 25 FPS (40 ms pro Frame); Animation ohne blockierende `delay()`-Schleifen. `millis()`-Überlauf bei Zeitdifferenzen korrekt behandeln. Sinus/Cosinus einmal pro Frame, Masken/LUT nur bei nachgewiesenem Nutzen.
- Lokale Demo-Steuerung: Start, Pause, Resume ohne Winkelsprung; Moduswahl zunächst per Serial oder Compile-Time-Konfiguration.
- RGB565 als Anwendungs-Framebuffer: 64×64×2 = 8192 Byte; zwei Puffer = 16 KiB, zusätzlich zu DMA-, TLS- und Decoder-Speicher. Große Arrays statisch oder kontrolliert allokieren, nicht auf kleinem Task-Stack.
- Framezeit, erreichte FPS, freier Heap und Minimum Free Heap messen. Bei Bedarf Optimize erst anhand der Messergebnisse.

## 8. Spotify-Anbindung (persönliches Hobbyprojekt)

### Zugang und Regeln

- Spotify Developer Dashboard: https://developer.spotify.com/dashboard
- Personal Tier (früher Development Mode); App-Eigentümer benötigt laut aktueller Dokumentation Spotify Premium. API-Zugriff, Allowlist und verfügbare Endpoints anhand der aktuellen Personal-Tier-Dokumentation prüfen. Keine inoffiziellen Endpoints, kein Scraping, kein Umgehen von Zugangsbeschränkungen.
- Nur Read-only-Scope `user-read-currently-playing` für den MVP; weitere Scopes erst bei tatsächlicher Notwendigkeit.
- Spotify-Cover vollständig, ohne Beschnitt, Rotation, Überlagerung oder Farbfilter darstellen; technisch erforderliche proportionale Skalierung, Letterboxing und RGB565-Konvertierung auf die Matrix beschränken.
- Spotify als Inhaltsquelle klar kennzeichnen, Logo außerhalb des Covers gemäß Branding-Regeln. Ein zugänglicher Link zum konkreten Album/Track muss vorhanden sein. Für das physische Display eine lokale Companion-/Statusseite mit unverändertem Cover, Spotify-Attribution und anklickbarem `external_urls.spotify` vorsehen; auch sichtbare Zuordnung am Gerät prüfen. Nicht behaupten, dass diese Lösung automatisch alle Anforderungen erfüllt; vor echter Nutzung aktuelle Regeln und Darstellbarkeit prüfen. Bis dahin mit Mock-Daten arbeiten.
- Keine dauerhafte Cover-Sammlung oder Weiterverteilung. Nur notwendige flüchtige Anzeige-Puffer; alte Daten verwerfen. Keine Audio-Downloads, kein Streaming, keine Beat-/Audio-Synchronisation. Bei Unsicherheit zur Zulässigkeit der gewünschten Kombination getrennten Demo-Modus beibehalten.

### OAuth 2.0 (Authorization Code mit PKCE)

1. Einmalig App anlegen und Redirect URI `http://127.0.0.1:8888/callback` registrieren (Loopback auf PC, nicht auf ESP32; exakte Übereinstimmung prüfen).
2. `tools/spotify_setup.py` implementieren: kryptografisch zufälliger Code Verifier, SHA-256 Code Challenge (Base64url ohne Padding), zufälliger `state`, temporärer Loopback-HTTP-Server, Browser öffnen, Callback validieren, Authorization Code am Token-Endpoint tauschen.
3. Kein Client Secret in Firmware. Token niemals in Console, URL-Logs oder Git ausgeben. Einmalige Provisionierung per lokalem USB/Serial-Verfahren ohne Echo oder temporäre private Konfiguration; Verfahren und Risiken dokumentieren. Lokale Token-Dateien nur wenn nötig, mit restriktiven Berechtigungen und außerhalb des Repositories.
4. Refresh-Token und Client-ID auf dem ESP32 bereitstellen; Refresh-Token in NVS speichern, Änderungen atomar übernehmen. Normales NVS ist nicht automatisch verschlüsselt; bei erhöhtem Schutzbedarf NVS-/Flash-Verschlüsselung vorsehen. Möglichkeit zum Löschen der Zugangsdaten dokumentieren.
5. Access-Token bei Bedarf vom ESP32 über `POST https://accounts.spotify.com/api/token` mit `grant_type=refresh_token`, `refresh_token` und `client_id` (PKCE) erneuern. `expires_in` berücksichtigen; bei neuem Refresh-Token diesen übernehmen, sonst bisherigen behalten.
6. Nach Neustart ohne PC neu authentifizieren via Refresh-Token. Bei `invalid_grant` kontrolliert in `AUTH_REQUIRED` wechseln und erneute Einrichtung anbieten, keine Endlosschleife.

Alle HTTPS-Verbindungen mit Zertifikatsprüfung und gültiger Zeit (z. B. NTP) aufbauen. Kein `setInsecure()` als Standard oder Fehler-Fallback. Spotify-Zugriffstoken ausschließlich an die dafür vorgesehenen Spotify-API-Endpunkte senden, nicht an Cover-CDN, Redirect-Ziele oder beliebige Hosts.

### Now-Playing API

```http
GET https://api.spotify.com/v1/me/player/currently-playing
Authorization: Bearer <access_token>
```

Relevante JSON-Felder: `is_playing`, `item.id`, `item.name`, `item.artists`, `item.album.id`, `item.album.name`, `item.album.images`, `item.album.external_urls.spotify`, `item.external_urls.spotify`, `progress_ms`, `item.duration_ms`.

- Alle Felder optional/null-sicher verarbeiten, insbesondere `item`, leere `images`, lokale Tracks, Podcasts/Episoden und unbekannte Typen. Keine Track-Struktur für Episoden voraussetzen. Nicht unterstützte Inhalte zeigen einen neutralen Fallback.
- Polling zunächst alle 5 s; anpassbar, in Fehlerfällen langsamer. Kein HTTP-Polling im Display-Frame-Loop. WLAN- und API-Timeouts, Backoff mit Obergrenze und ggf. Jitter.
- Albumwechsel per Album-ID und Bild-URL erkennen. Bei Trackwechsel innerhalb desselben Albums kein unnötiger Bilddownload. Nach fehlgeschlagenem Download erneuten Versuch mit Backoff zulassen.
- `200`: validierte Antwort übernehmen; `204`: kein aktueller Inhalt; `401`: einmal Token erneuern und Request wiederholen; `403`: Berechtigung/Scope/Allowlist/Premium prüfen; `429`: `Retry-After` respektieren; `5xx`/Netzfehler: Backoff. Keine sensitiven Response-Dumps.
- Pausierte Wiedergabe: aktuelles statisches Cover kann sichtbar bleiben, sofern Regeln und Inhaltssituation dies zulassen. API-Status nicht mit lokalem Demo-Rotationsstatus verwechseln.
- Zustände: `OFFLINE`, `AUTH_REQUIRED`, `IDLE`, `PLAYING`, `PAUSED`, `RATE_LIMITED`, `ERROR`; bei veralteten Daten nach konfigurierbarer Frist neutralen Fallback anzeigen.

## 9. Albumcover-Pipeline

1. Aus verfügbaren Bildern eine möglichst kleine, noch geeignete Auflösung (häufig 64×64, falls vorhanden) auswählen. Keine URL-Muster oder Bildgrößen erfinden.
2. HTTPS-Download mit begrenzter Antwortgröße (Startbudget z. B. 64 KiB, abhängig vom gemessenen Heap), Timeout, kontrollierten Redirects und Formatprüfung; Token nicht mitsenden. Nicht unterstützte Dateien sauber ablehnen.
3. JPEG dekodieren, bei Bedarf decoderseitig verkleinern; exakte 64×64-Ausgabe per proportionaler Skalierung und Letterboxing. JPEG-Decoder-Downscaling allein ergibt nicht für jede Quelle genau 64×64.
4. In RGB565-Zielpuffer schreiben; niemals unvollständiges Bild an Renderer übergeben. Fehler: neutraler Fallback oder kurzzeitig letzter gültiger Frame mit Stale-Status.
5. Keine dauerhafte Speicherung von Spotify-Bildern. Für Offline-Tests eigene generierte Muster und Test-JPEGs verwenden.

## 10. Entwicklungsphasen / Definition of Done

| Phase | Aufgabe | Akzeptanzkriterium |
|---|---|---|
| 0 | Repository, Board-/Panel-Identifikation, sichere Verkabelung | Hardwareparameter bestätigt, Pinmapping dokumentiert; PlatformIO-Basisprojekt kompiliert |
| 1 | Matrix-DMA und Diagnostik | R/G/B, Weiß bei niedriger Helligkeit, Ecken und Raster stimmen; keine falsche Zeilenadressierung |
| 2 | Offline-CD-Renderer | Erkennbare CD, Mittelloch und Reflexionen, Rotation zeitbasiert; Pause/Resume lokal funktioniert |
| 3 | WLAN, Zustandsmodell, Mock-Provider | Demo bleibt bei WLAN-Ausfall flüssig; simulierte Track-/Albumwechsel, Pause und Idle funktionieren |
| 4 | OAuth und Spotify-API (nur Textdiagnose, keine Secrets) | Erstlogin, Token-Refresh, Neustart ohne PC und relevante Fehlerfälle funktionieren |
| 5 | Bildpipeline und Spotify-Darstellung | Eigene Test-JPEGs korrekt skaliert; echtes Cover erst nach Klärung von Attribution, Rücklink und Regeln; keine doppelten Downloads im selben Album |
| 6 | Integration und Stabilität | Rendering/Netzwerk entkoppelt, Moduswechsel, Fehler-Fallback, Speicher- und Timing-Messungen, vollständige Setup-Anleitung |
| 7 | Optionales Gehäuse und Bedienung | Erst nach stabilem MVP; elektrische und thermische Randbedingungen berücksichtigen |

### Messbare Zielwerte (zu verifizieren, keine behaupteten Ergebnisse)

- Animation: 25 FPS Zielwert, keine sichtbaren Hänger bei Netzwerkoperationen; bei schwächerer Hardware begründeter Fallback (z. B. 15 FPS).
- Albumwechsel: bei funktionierendem Netzwerk typischer Zielwert innerhalb 10 s bei 5-s-Polling; CDN-Latenz und Rate Limits separat erfassen.
- Stabilität: mindestens 60 min kombinierter Test, anschließend optional 8 h; kein Watchdog-Reset, kein Brownout, kein monotoner Heap-Verlust.
- Wiederanlauf: nach WLAN-Unterbrechung bzw. Reboot automatische Wiederverbindung und Refresh ohne PC, solange Credentials gültig sind.
- Hardware: Versorgung, Temperatur, Stromaufnahme und Artefakte bei getesteter Helligkeit protokollieren.
- Security: keine Credentials im Git-Index oder Logs, Zertifikatsprüfung aktiv.

### Testfälle

- RGB-Reihenfolge, Corner-Marker, Schachbrett, Zeilen-/Spaltenadressierung, Helligkeitslimit.
- CD-Maske, Winkel-Wrap, dt-Integration, Pause/Resume, Grenzpixel, RGB565-Konvertierung.
- Parser mit Mock-JSON: normaler Track, gleicher Albumwechselzustand, neues Album, Pause, null item, keine Cover, Episode.
- HTTP-Fehler 204/401/403/429/5xx, abgelaufenes Token, WLAN-Ausfall, beschädigte/zu große JPEG-Datei.
- Gleichzeitiger Netzwerkzugriff und Animation; korrekter Buffer-Handoff ohne Race Conditions, Heap- und FPS-Messung.

## 11. Build- und Dokumentationsregeln

```bash
pio run
pio run -t upload
pio device monitor -b 115200
```

Bei mehreren Environments das passende `-e <environment>` ergänzen. Upload nur nach bestätigtem Board, Port und sicherer Verkabelung. Native Tests mit `pio test -e native` erst nach Einrichtung eines entsprechenden Environments; Hardwaretests separat. Falls `pio` nicht im PATH liegt, PlatformIO-Terminal in VS Code nutzen. Build ohne echte Secrets über eine Mock-/Demo-Konfiguration ermöglichen.

README enthält: Ziel, Foto/Skizze (optional), Voraussetzungen, exakte Board- und Panelkonfiguration, Verkabelung, Build/Flash, Offline-Demo, Spotify-Einrichtung, Datenschutz/Attribution, Fehlerbehebung, bekannte Grenzen. `docs/PROGRESS.md` enthält pro Phase `[ ]`/`[x]`, tatsächliche Tests und nächste Aufgabe. Dokumentiere Annahmen als Annahmen.

## 12. Erster Arbeitsauftrag an Copilot

Wenn das Repository leer ist oder noch kein MVP existiert:

1. Prüfe Repository, vorhandene Konfiguration und PlatformIO-Verfügbarkeit.
2. Lege eine minimale Projektstruktur, README, `.gitignore`, `docs/PROGRESS.md` und zentrale Konfigurationsvorlagen an.
3. Liste genau auf, welche Angaben zu ESP32 und Panel für die endgültige Board-ID und GPIO-Zuordnung fehlen. Bitte um diese Angaben, bevor du verbindliche Verdrahtung oder Upload empfiehlst.
4. Erstelle bei noch unbekannter Hardware plattformunabhängige CD-Renderer-Logik bzw. einen Mock-Test; bei bestätigter Hardware zunächst einen minimalen Matrix-Farb-/Rastertest. Keine Spotify-Verbindung in Phase 0/1.
5. Prüfe Build/Test soweit möglich und liefere eine kurze Zusammenfassung: geänderte Dateien, durchgeführte Tests, offene Blocker, konkrete nächste Schritte.
6. Warte auf meinen tatsächlichen Hardwaretest, bevor du eine Phase als erfolgreich markierst oder weitere Hardwareannahmen triffst.

## 13. Offizielle Referenzen (Stand: 10.12.2026)

- Copilot Repository Instructions: https://docs.github.com/en/copilot/how-tos/copilot-in-your-ide/customize-copilot/configure-custom-instructions/add-repository-instructions-in-your-ide?tool=vscode
- PlatformIO ESP32: https://docs.platformio.org/en/latest/platforms/espressif32.html
- HUB75 DMA: https://github.com/mrcodetastic/ESP32-HUB75-MatrixPanel-DMA
- Spotify Personal API: https://developer.spotify.com/personal
- Spotify Access Tiers: https://developer.spotify.com/personal/documentation/web-api/concepts/access-tiers
- Spotify Now Playing: https://developer.spotify.com/personal/documentation/web-api/reference/get-the-users-currently-playing-track
- Spotify OAuth/PKCE: https://developer.spotify.com/documentation/web-api/tutorials/code-pkce-flow
- Spotify Redirect URIs: https://developer.spotify.com/documentation/web-api/concepts/redirect_uri
- Spotify Policy: https://developer.spotify.com/policy
- Spotify Design/Branding: https://developer.spotify.com/documentation/design

Vor Implementierung jeweils aktuelle Dokumentation und installierte Bibliotheksversionen prüfen. Diese Datei ist ein Entwicklungsauftrag, keine Bestätigung der Hardwarekompatibilität, des erfolgreichen Builds oder der rechtlichen Freigabe sämtlicher Darstellungsvarianten.
