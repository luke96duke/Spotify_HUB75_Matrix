#include "spotify_client.h"
#include "spotify_artwork.h"
#include "spotify_brand.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <algorithm>
#include <cstring>
#include <ctime>

extern const std::uint8_t spotifyCaBundle[] asm("_binary_x509_crt_bundle_start");

namespace spotify {
namespace {

constexpr char kTokenUrl[] = "https://accounts.spotify.com/api/token";
constexpr char kPlaybackUrl[] = "https://api.spotify.com/v1/me/player/currently-playing";
constexpr std::uint32_t kTrackPollMs = 5000;
constexpr std::uint32_t kIdlePollMs = 10000;
constexpr std::uint32_t kInitialBackoffMs = 10000;
constexpr std::uint32_t kMaxBackoffMs = 300000;
constexpr std::uint32_t kMaxRetrySeconds = 86400;
constexpr std::uint32_t kHttpTimeoutMs = 6000;
constexpr std::size_t kMaxBodyBytes = 32 * 1024;
constexpr std::uint32_t kArtworkLifetimeMs = 90000;
constexpr std::size_t kMaxLinkLength = 128;
constexpr std::time_t kValidClock = 1735689600;

struct Credentials {
    char ssid[33];
    char password[65];
    char clientId[65];
    char refreshToken[769];
};

QueueHandle_t configQueue = nullptr;
QueueHandle_t artworkQueue = nullptr;
char serialLine[1536];
std::size_t serialLength = 0;
std::uint32_t lastSerialByteMs = 0;
bool receiving = false;
bool overflow = false;

// ArduinoJson reads only the needed fields, with a byte limit and a body deadline.
class ResponseReader {
public:
    explicit ResponseReader(WiFiClient& stream) : stream_(stream), startedMs_(millis()) {}

    int read() {
        if (remaining_ == 0 || millis() - startedMs_ >= kHttpTimeoutMs) {
            return -1;
        }
        int available = stream_.available();
        while (available == 0) {
            if (!stream_.connected() || millis() - startedMs_ >= kHttpTimeoutMs) {
                return -1;
            }
            delay(1);
            available = stream_.available();
        }
        if (available < 0) {
            return -1;
        }
        --remaining_;
        return stream_.read();
    }

    std::size_t readBytes(char* buffer, std::size_t length) {
        std::size_t readCount = 0;
        while (readCount < length) {
            const int byte = read();
            if (byte < 0) {
                break;
            }
            buffer[readCount++] = static_cast<char>(byte);
        }
        return readCount;
    }

private:
    WiFiClient& stream_;
    const std::uint32_t startedMs_;
    std::size_t remaining_ = kMaxBodyBytes;
};

template <std::size_t Size>
bool copyField(char (&destination)[Size], JsonVariantConst field, bool allowEmpty = false) {
    if (!field.is<const char*>()) {
        return false;
    }
    const JsonString value = field.as<JsonString>();
    if (value.size() >= Size || (!allowEmpty && value.size() == 0) ||
        std::strlen(value.c_str()) != value.size()) {
        return false;
    }
    std::memcpy(destination, value.c_str(), value.size() + 1);
    return true;
}

bool configure(const Credentials& credentials) {
    Preferences prefs;
    if (!prefs.begin("spotify", false)) {
        return false;
    }
    return credentials.ssid[0] == '\0'
        ? !prefs.isKey("config") || prefs.remove("config")
        : prefs.putBytes("config", &credentials, sizeof(credentials)) == sizeof(credentials);
}

Credentials loadConfig() {
    Preferences prefs;
    Credentials credentials{};
    if (prefs.begin("spotify", true) && prefs.getBytesLength("config") == sizeof(credentials)) {
        prefs.getBytes("config", &credentials, sizeof(credentials));
        credentials.ssid[sizeof(credentials.ssid) - 1] = '\0';
        credentials.password[sizeof(credentials.password) - 1] = '\0';
        credentials.clientId[sizeof(credentials.clientId) - 1] = '\0';
        credentials.refreshToken[sizeof(credentials.refreshToken) - 1] = '\0';
    }
    return credentials;
}

bool isUnreserved(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') ||
           (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' || byte == '.' || byte == '~';
}

bool isSpotifyLink(const char* url, const char* prefix) {
    const auto prefixLength = std::strlen(prefix);
    if (std::strncmp(url, prefix, prefixLength) != 0) {
        return false;
    }
    const auto length = std::strlen(url);
    if (length <= prefixLength || length >= kMaxLinkLength) {
        return false;
    }
    // Both the album ID and CDN image key are alphanumeric path segments.
    for (const char* c = url + prefixLength; *c; ++c) {
        if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z'))) {
            return false;
        }
    }
    return true;
}

void printField(const char* field) {
    for (const unsigned char* byte = reinterpret_cast<const unsigned char*>(field); *byte; ++byte) {
        if (*byte >= 32 && *byte != 127) {
            Serial.write(*byte);
        }
    }
}

String formEncode(const char* value) {
    constexpr char hex[] = "0123456789ABCDEF";
    String encoded;
    encoded.reserve(3 * std::strlen(value));
    for (const unsigned char* byte = reinterpret_cast<const unsigned char*>(value); *byte; ++byte) {
        if (isUnreserved(*byte)) {
            encoded += static_cast<char>(*byte);
        } else {
            encoded += '%';
            encoded += hex[*byte >> 4];
            encoded += hex[*byte & 15];
        }
    }
    return encoded;
}

struct Response {
    int status;
    bool parsed;
    long retrySeconds;
};

Response request(WiFiClientSecure& tls, const char* url, const String* form, const char* token,
                 JsonDocument& body, const JsonDocument& filter) {
    body.clear();
    tls.setHandshakeTimeout(kHttpTimeoutMs / 1000);
    HTTPClient http;
    if (!http.begin(tls, url)) {
        return {-1, false, 0};
    }
    http.useHTTP10(true);
    http.setConnectTimeout(kHttpTimeoutMs);
    http.setTimeout(kHttpTimeoutMs);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    const char* headers[] = {"Retry-After", "Transfer-Encoding"};
    http.collectHeaders(headers, 2);

    if (form) {
        http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    } else {
        http.addHeader("Authorization", String("Bearer ") + token);
    }
    const int status = form ? http.POST(*form) : http.GET();
    bool parsed = false;
    const String encoding = http.header("Transfer-Encoding");
    const int size = http.getSize();
    if ((status == 200 || status == 400 || status == 429) &&
        size <= static_cast<int>(kMaxBodyBytes) &&
        (!encoding.length() || encoding.equalsIgnoreCase("identity"))) {
        ResponseReader reader(http.getStream());
        const auto error = deserializeJson(body, reader, DeserializationOption::Filter(filter),
                                           DeserializationOption::NestingLimit(12));
        parsed = !error;
        if (status == 200 && error) {
            Serial.printf("Spotify | API-Antwort konnte nicht gelesen werden (%s, HTTP 200)\n", error.c_str());
        }
    } else if (status == 200) {
        Serial.printf("Spotify | API-Antwort abgelehnt (HTTP 200, %d Bytes, Transfer-Encoding %s)\n",
                      size, encoding.length() ? "gesetzt" : "standard");
    }
    const long retry = http.header("Retry-After").toInt();
    http.end();
    return {status, parsed, retry};
}

class Session {
public:
    Session() : credentials_(loadConfig()) {
        tls_.setCACertBundle(spotifyCaBundle);
        filter_["access_token"] = true;
        filter_["refresh_token"] = true;
        filter_["expires_in"] = true;
        filter_["error"] = true;
        filter_["is_playing"] = true;
        filter_["item"]["id"] = true;
        filter_["item"]["type"] = true;
        filter_["item"]["name"] = true;
        filter_["item"]["album"]["name"] = true;
        filter_["item"]["album"]["external_urls"]["spotify"] = true;
        filter_["item"]["album"]["images"][0]["url"] = true;
        filter_["item"]["album"]["images"][0]["width"] = true;
        filter_["item"]["album"]["images"][0]["height"] = true;
        server_.on("/", HTTP_GET, [this] { serveStatus(); });
        server_.on("/spotify.svg", HTTP_GET, [this] {
            server_.send_P(200, "image/svg+xml", kIconSvg);
        });
        connect();
    }

    void accept(const Credentials& candidate) {
        if (!configure(candidate)) {
            Serial.println("SPOTIFY_CONFIG_ERROR");
            return;
        }
        credentials_ = candidate;
        Serial.println("SPOTIFY_CONFIG_OK");
        connect();
    }

    void update() {
        if (!credentials_.ssid[0]) {
            return;
        }
        if (WiFi.status() != WL_CONNECTED) {
            if (online_) {
                Serial.println("Spotify | WLAN getrennt");
                online_ = false;
                server_.stop();
                clearArtwork();
            }
            return;
        }
        if (!online_) {
            configTime(0, 0, "pool.ntp.org", "time.cloudflare.com");
            Serial.println("Spotify | WLAN verbunden, warte auf Uhrzeit");
            server_.begin();
            Serial.print("Spotify | Albumseite im WLAN: http://");
            Serial.println(WiFi.localIP());
            online_ = true;
        }
        if (coverFrame_.visible && millis() - lastArtworkCheckMs_ >= kArtworkLifetimeMs) {
            clearArtwork();
        }
        server_.handleClient();
        const auto now = millis();
        if (blocked_ || std::time(nullptr) < kValidClock ||
            static_cast<std::int32_t>(now - nextRequestMs_) < 0) {
            return;
        }

        if ((!accessToken_[0] || static_cast<std::int32_t>(now - refreshAtMs_) >= 0) && !refresh()) {
            return;
        }
        auto result = request(tls_, kPlaybackUrl, nullptr, accessToken_, body_, filter_);
        if (result.status == 401) {
            accessToken_[0] = '\0';
            if (!refresh()) {
                return;
            }
            result = request(tls_, kPlaybackUrl, nullptr, accessToken_, body_, filter_);
        }
        if (result.status == 204 || (result.status == 200 && result.parsed)) {
            const bool hasTrack = showPlayback();
            consecutiveRateLimits_ = 0;
            backoffMs_ = kInitialBackoffMs;
            nextRequestMs_ = millis() + (hasTrack ? kTrackPollMs : kIdlePollMs);
        } else {
            handleFailure(result, false);
        }
    }

private:
    void connect() {
        if (online_) {
            server_.stop();
        }
        clearArtwork();
        WiFi.persistent(false);
        WiFi.disconnect();
        accessToken_[0] = '\0';
        lastTrack_[0] = '\0';
        preferAlternateCdn_ = false;
        idle_ = false;
        online_ = false;
        blocked_ = false;
        backoffMs_ = kInitialBackoffMs;
        consecutiveRateLimits_ = 0;
        nextRequestMs_ = millis();
        if (credentials_.ssid[0]) {
            WiFi.mode(WIFI_STA);
            WiFi.setAutoReconnect(true);
            WiFi.begin(credentials_.ssid, credentials_.password);
        } else {
            WiFi.mode(WIFI_OFF);
            Serial.println("Spotify | Einrichtung per USB erforderlich");
        }
    }

    bool refresh() {
        const String form = String("grant_type=refresh_token&refresh_token=") +
                            formEncode(credentials_.refreshToken) + "&client_id=" + formEncode(credentials_.clientId);
        const auto result = request(tls_, kTokenUrl, &form, nullptr, body_, filter_);
        const unsigned expires = body_["expires_in"] | 0u;
        if (result.status != 200 || !result.parsed || expires == 0 || expires > kMaxRetrySeconds ||
            !copyField(accessToken_, body_["access_token"]) ||
            std::strpbrk(accessToken_, "\r\n\t ") != nullptr) {
            handleFailure(result, true);
            return false;
        }
        Credentials replacement = credentials_;
        if (copyField(replacement.refreshToken, body_["refresh_token"]) &&
            std::strcmp(replacement.refreshToken, credentials_.refreshToken) != 0) {
            credentials_ = replacement;
            if (!configure(credentials_)) {
                Serial.println("Spotify | Refresh-Token konnte nicht im Flash gespeichert werden");
            }
        }
        refreshAtMs_ = millis() + (expires > 30 ? expires - 30 : expires) * 1000u;
        return true;
    }

    bool showPlayback() {
        const auto item = body_["item"];
        const char* id = item["id"] | "";
        const char* title = item["name"] | "";
        const char* album = item["album"]["name"] | "";
        const bool playing = body_["is_playing"] | false;
        if (!*id || !*title || std::strcmp(item["type"] | "", "track") != 0) {
            clearArtwork();
            if (!idle_) {
                Serial.println("Spotify | Kein laufender Titel verfuegbar");
                idle_ = true;
                lastTrack_[0] = '\0';
            }
            return false;
        }
        if (std::strncmp(id, lastTrack_, sizeof(lastTrack_) - 1) != 0 || playing != lastPlaying_) {
            const char* url = item["album"]["external_urls"]["spotify"] | "";
            Serial.print(playing ? "Spotify | Spielt | " : "Spotify | Pausiert | ");
            printField(title);
            Serial.print(" | ");
            printField(album);
            Serial.println();
            if (std::strncmp(url, "https://open.spotify.com/", 25) == 0) {
                printField(url);
                Serial.println();
            }
            std::strncpy(lastTrack_, id, sizeof(lastTrack_) - 1);
            lastPlaying_ = playing;
        }
        idle_ = false;
        updateArtwork(item["album"]);
        return true;
    }

    void clearArtwork() {
        if (coverFrame_.visible) {
            coverFrame_.pixels.fill(0);
            coverFrame_.visible = false;
            preferredCoverUrl_[0] = albumUrl_[0] = originalUrl_[0] = '\0';
            xQueueOverwrite(artworkQueue, &coverFrame_);
        }
    }

    void updateArtwork(JsonObjectConst album) {
        const char* albumUrl = album["external_urls"]["spotify"] | "";
        if (!isSpotifyLink(albumUrl, "https://open.spotify.com/album/")) {
            clearArtwork();
            return;
        }
        const char* firstUrl = nullptr;
        const char* largestUrl = nullptr;
        const char* smallestFitUrl = nullptr;
        const char* detailUrl = nullptr;
        int largest = 0;
        int smallestFit = 0;
        int detailSize = 0;
        for (const JsonObjectConst image : album["images"].as<JsonArrayConst>()) {
            const char* url = image["url"] | "";
            if (!isSpotifyLink(url, kSpotifyCoverUrlPrefix)) {
                continue;
            }
            if (!firstUrl) {
                firstUrl = url;
            }
            const int side = std::max(image["width"] | 0, image["height"] | 0);
            if (side > largest) {
                largest = side;
                largestUrl = url;
            }
            if (side >= kArtworkSide && (!smallestFitUrl || side < smallestFit)) {
                smallestFit = side;
                smallestFitUrl = url;
            }
            if (side >= 2 * kArtworkSide && (!detailUrl || side < detailSize)) {
                detailSize = side;
                detailUrl = url;
            }
        }
        if (!firstUrl) {
            clearArtwork();
            return;
        }
        const char* original = largestUrl ? largestUrl : firstUrl;
        const char* fallback = smallestFitUrl ? smallestFitUrl : original;
        const char* preferred = detailUrl ? detailUrl : fallback;
        if (std::strcmp(preferredCoverUrl_, preferred) != 0) {
            clearArtwork();
            auto result = loadArtwork(tls_, preferred, coverFrame_, preferAlternateCdn_);
            if (result == ArtworkResult::badImage && std::strcmp(preferred, fallback) != 0) {
                result = loadArtwork(tls_, fallback, coverFrame_, preferAlternateCdn_);
            }
            if (result != ArtworkResult::ready) {
                Serial.println("Spotify | Cover konnte nicht geladen oder dekodiert werden");
                return;
            }
            std::strcpy(preferredCoverUrl_, preferred);
            xQueueOverwrite(artworkQueue, &coverFrame_);
            Serial.println("Spotify | Albumcover bereit");
        }
        std::strcpy(albumUrl_, albumUrl);
        std::strcpy(originalUrl_, original);
        lastArtworkCheckMs_ = millis();
    }

    void serveStatus() {
        String page;
        page.reserve(1024);
        page += F("<!doctype html><html lang='de'><meta charset='utf-8'>"
                  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                  "<meta http-equiv='refresh' content='10'><meta name='referrer' content='no-referrer'>"
                  "<title>Album auf der LED-Matrix</title>"
                  "<style>body{background:#000;color:#fff;font:1rem system-ui;text-align:center;margin:24px}"
                  "img.cover{max-width:min(100%,480px);height:auto;display:block;margin:auto}"
                  "a{color:inherit}a:focus-visible{outline:2px solid #fff}.source{display:inline-flex;"
                  "align-items:center;gap:12px;padding:12px;margin-top:12px}</style>"
                  "<h1>Album auf der LED-Matrix</h1>");
        if (coverFrame_.visible) {
            page += F("<a href='");
            page += albumUrl_;
            page += F("'><img class='cover' alt='Album auf Spotify &ouml;ffnen' src='");
            page += originalUrl_;
            page += F("'></a><a class='source' href='");
            page += albumUrl_;
            page += F("'><img src='/spotify.svg' width='32' height='32' alt=''>Album auf Spotify &ouml;ffnen</a>");
        } else {
            page += F("<p>Gerade ist kein Albumcover verf&uuml;gbar.</p>");
        }
        page += F("</html>");
        server_.sendHeader("Cache-Control", "no-store");
        server_.sendHeader("Content-Security-Policy",
                           "default-src 'none'; img-src 'self' https://i.scdn.co; style-src 'unsafe-inline'; frame-ancestors 'none'");
        server_.send(200, "text/html; charset=utf-8", page);
    }

    void handleFailure(const Response& result, bool tokenRequest) {
        const auto status = result.status;
        const char* error = body_["error"] | "";
        const bool quota = status == 429 && std::strcmp(body_["error"]["reason"] | "", "QUOTA_EXCEEDED") == 0;
        consecutiveRateLimits_ = status == 429 ? consecutiveRateLimits_ + 1 : 0;
        const bool waitManually = status == 429 && (consecutiveRateLimits_ >= 4 || result.retrySeconds > kMaxRetrySeconds);
        if (quota || waitManually || status == 401 || status == 403 ||
            (tokenRequest && status == 400 && (std::strcmp(error, "invalid_grant") == 0 ||
                                               std::strcmp(error, "invalid_client") == 0))) {
            blocked_ = true;
            clearArtwork();
            if (quota || waitManually) {
                Serial.println(quota ? "Spotify | Kontingent erreicht" : "Spotify | Ratenlimit erreicht");
                if (result.retrySeconds > 0) {
                    Serial.printf("Spotify | Nach mindestens %ld s neu starten.\n", result.retrySeconds);
                }
            } else {
                Serial.println("Spotify | Zugriff abgelehnt. App-Zugriff pruefen und neu einrichten.");
            }
            return;
        }
        const auto wait = status == 429 && result.retrySeconds > 0
            ? static_cast<std::uint32_t>(result.retrySeconds) * 1000u
            : backoffMs_;
        Serial.printf("Spotify | %s fehlgeschlagen (Status %d), neuer Versuch in %lu s\n",
                      tokenRequest ? "Token-Abruf" : "Titelabfrage", status, static_cast<unsigned long>(wait / 1000));
        nextRequestMs_ = millis() + wait;
        backoffMs_ = std::min(backoffMs_ * 2, kMaxBackoffMs);
        lastTrack_[0] = '\0';
    }

    Credentials credentials_;
    WiFiClientSecure tls_;
    WebServer server_{80};
    StaticJsonDocument<768> filter_;
    StaticJsonDocument<4096> body_;
    ArtworkFrame coverFrame_;
    char preferredCoverUrl_[kMaxLinkLength]{};
    char originalUrl_[kMaxLinkLength]{};
    char albumUrl_[kMaxLinkLength]{};
    char accessToken_[1025]{};
    char lastTrack_[64]{};
    std::uint32_t refreshAtMs_ = 0;
    std::uint32_t nextRequestMs_ = 0;
    std::uint32_t lastArtworkCheckMs_ = 0;
    std::uint32_t backoffMs_ = kInitialBackoffMs;
    unsigned consecutiveRateLimits_ = 0;
    bool lastPlaying_ = false;
    bool idle_ = false;
    bool online_ = false;
    bool blocked_ = false;
    bool preferAlternateCdn_ = false;
};

void worker(void*) {
    static Session session;
    Credentials candidate{};
    for (;;) {
        if (xQueueReceive(configQueue, &candidate, pdMS_TO_TICKS(40)) == pdTRUE) {
            session.accept(candidate);
            candidate = {};
        }
        session.update();
    }
}

void finishSerialMessage() {
    StaticJsonDocument<384> message;
    Credentials credentials{};
    const bool validJson = !overflow && !deserializeJson(message, serialLine, serialLength);
    const bool valid = validJson && (message["clear"] == true ||
        (copyField(credentials.ssid, message["ssid"]) &&
         copyField(credentials.password, message["password"], true) &&
         copyField(credentials.clientId, message["client_id"]) &&
         copyField(credentials.refreshToken, message["refresh_token"])));
    std::memset(serialLine, 0, serialLength);
    if (!valid || !configQueue || xQueueOverwrite(configQueue, &credentials) != pdPASS) {
        Serial.println("SPOTIFY_CONFIG_ERROR");
    }
    receiving = false;
    serialLength = 0;
}

}  // namespace

void begin() {
    configQueue = xQueueCreate(1, sizeof(Credentials));
    artworkQueue = xQueueCreate(1, sizeof(ArtworkFrame));
    if (!configQueue || !artworkQueue || xTaskCreate(worker, "spotify", 12288, nullptr, 1, nullptr) != pdPASS) {
        Serial.println("Spotify | Netzwerkaufgabe konnte nicht starten");
        if (configQueue) {
            vQueueDelete(configQueue);
            configQueue = nullptr;
        }
        if (artworkQueue) {
            vQueueDelete(artworkQueue);
            artworkQueue = nullptr;
        }
    }
}

bool receiveArtwork(ArtworkFrame& frame) {
    return artworkQueue && xQueueReceive(artworkQueue, &frame, 0) == pdTRUE;
}

bool handleSerial(int byte) {
    const auto now = millis();
    if (receiving && now - lastSerialByteMs > 2000) {
        std::memset(serialLine, 0, serialLength);
        receiving = false;
        serialLength = 0;
    }
    if (!receiving) {
        if (byte == '?') {
            Serial.println("SPOTIFY_CONFIG_READY");
            return true;
        }
        if (byte != '!') {
            return false;
        }
        receiving = true;
        overflow = false;
    } else if (byte == '\n') {
        finishSerialMessage();
    } else if (byte >= 0 && serialLength < sizeof(serialLine)) {
        serialLine[serialLength++] = static_cast<char>(byte);
    } else if (byte >= 0) {
        overflow = true;
    }
    if (byte >= 0) {
        lastSerialByteMs = now;
    }
    return true;
}

}  // namespace spotify
