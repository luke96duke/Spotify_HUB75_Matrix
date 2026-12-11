#include "spotify_artwork.h"
#include "rgb565_resampling.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <tjpgd.h>
#include <algorithm>
#include <memory>
#include <new>

namespace spotify {
namespace {

constexpr int kMaxJpegBytes = 48 * 1024;
constexpr int kMaxSourceSide = 1024;
constexpr std::uint32_t kConnectTimeoutMs = 10000;
constexpr std::uint32_t kDownloadTimeoutMs = 6000;
constexpr char kPrimaryCdn[] = "i.scdn.co";
constexpr char kAlternateCdn[] = "image-cdn-fa.spotifycdn.com";

class JpegBody {
public:
    JpegBody(WiFiClient& stream, int length) : stream_(stream), length_(length) {}

    std::size_t read(std::uint8_t* output, std::size_t requested) {
        std::uint8_t discard[128];
        const int limit = length_ >= 0 ? length_ : kMaxJpegBytes;
        std::size_t copied = 0;
        while (copied < requested && received_ < limit && millis() - started_ < kDownloadTimeoutMs) {
            const int available = stream_.available();
            if (available < 0 || (available == 0 && !stream_.connected())) {
                ended_ = true;
                break;
            }
            if (available == 0) {
                delay(1);
                continue;
            }
            const auto planned = std::min(requested - copied,
                                           static_cast<std::size_t>(std::min(available, limit - received_)));
            auto* buffer = output ? output + copied : discard;
            const auto count = stream_.read(buffer, output ? planned : std::min(planned, sizeof(discard)));
            if (count < 0) {
                break;
            }
            if (count == 0) {
                delay(1);
                continue;
            }
            // Only the first and last two bytes are needed to check the JPEG markers.
            if (received_ < 2) {
                for (int i = 0; i < count && received_ + i < 2; ++i) {
                    startMarker_ = (startMarker_ << 8) | buffer[i];
                }
            }
            endMarker_ = count >= 2 ? (buffer[count - 2] << 8) | buffer[count - 1]
                                    : (endMarker_ << 8) | buffer[0];
            received_ += count;
            copied += count;
        }
        return copied;
    }

    bool complete() {
        std::uint8_t remainder[128];
        while (read(remainder, sizeof(remainder)) == sizeof(remainder)) {}
        return (length_ >= 0 ? received_ == length_ : ended_) &&
               received_ >= 4 && startMarker_ == 0xffd8 && endMarker_ == 0xffd9;
    }

    int received() const { return received_; }

private:
    WiFiClient& stream_;
    const int length_;
    const std::uint32_t started_ = millis();
    int received_ = 0;
    std::uint16_t startMarker_ = 0;
    std::uint16_t endMarker_ = 0;
    bool ended_ = false;
};

struct DecodedImage {
    std::uint16_t* pixels;
    int width;
    int height;
};

struct JpegDecode {
    JpegBody& body;
    DecodedImage image;
};

std::size_t readTileData(JDEC* decoder, std::uint8_t* data, std::size_t size) {
    return static_cast<JpegDecode*>(decoder->device)->body.read(data, size);
}

int copyTile(JDEC* decoder, void* pixels, JRECT* rect) {
    const auto& image = static_cast<JpegDecode*>(decoder->device)->image;
    const int width = rect->right - rect->left + 1;
    const int height = rect->bottom - rect->top + 1;
    if (width <= 0 || height <= 0 || rect->right >= image.width || rect->bottom >= image.height) {
        return 0;
    }
    const auto* tile = static_cast<const std::uint16_t*>(pixels);
    for (int row = 0; row < height; ++row) {
        std::copy_n(tile + row * width, width, image.pixels + (rect->top + row) * image.width + rect->left);
    }
    return 1;
}

bool decodeArtwork(JpegBody& body, ArtworkFrame& frame) {
    // The network task is the decoder's sole caller.
    alignas(4) static std::uint8_t workspace[TJPGD_WORKSPACE_SIZE];
    JDEC decoder{};
    JpegDecode decode{body, {}};
    const auto header = jd_prepare(&decoder, readTileData, workspace, sizeof(workspace), &decode);
    if (header != JDR_OK) {
        Serial.printf("Spotify | JPEG-Kopf unlesbar (Decoder %d, %d Bytes gelesen)\n", header, body.received());
        return false;
    }
    const int width = decoder.width;
    const int height = decoder.height;
    if (width <= 0 || height <= 0 || width > kMaxSourceSide || height > kMaxSourceSide) {
        Serial.printf("Spotify | JPEG-Abmessungen ausserhalb des Limits (%d x %d)\n", width, height);
        return false;
    }
    // Let the JPEG decoder reduce large images first to bound the RGB buffer.
    // A 300x300 cover decodes to 75x75 before the final area resampling.
    const int longSide = std::max(width, height);
    const int shortSide = std::min(width, height);
    std::uint8_t reduction = 0;
    while (reduction < 3 && (longSide >> (reduction + 1)) >= kArtworkSide &&
           (shortSide >> (reduction + 1)) > 0) {
        ++reduction;
    }
    const int decodedWidth = width >> reduction;
    const int decodedHeight = height >> reduction;
    const int fittedWidth = std::max(1, (width * kArtworkSide + longSide / 2) / longSide);
    const int fittedHeight = std::max(1, (height * kArtworkSide + longSide / 2) / longSide);
    const bool fitsFrame = decodedWidth == kArtworkSide && decodedHeight == kArtworkSide &&
                           fittedWidth == kArtworkSide && fittedHeight == kArtworkSide;
    std::unique_ptr<std::uint16_t[]> source;
    auto* pixels = frame.pixels.data();
    if (!fitsFrame) {
        const int pixelCount = decodedWidth * decodedHeight;
        source.reset(new (std::nothrow) std::uint16_t[pixelCount]);
        if (!source) {
            Serial.printf("Spotify | Zu wenig Speicher fuer JPEG-Pixel (%u Bytes benoetigt)\n",
                          static_cast<unsigned>(pixelCount * sizeof(std::uint16_t)));
            return false;
        }
        pixels = source.get();
    }
    decode.image = {pixels, decodedWidth, decodedHeight};
    const auto result = jd_decomp(&decoder, copyTile, reduction);
    if (result != JDR_OK) {
        Serial.printf("Spotify | JPEG-Daten unlesbar (Decoder %d, %d Bytes gelesen)\n", result, body.received());
        return false;
    }
    if (!body.complete()) {
        Serial.printf("Spotify | JPEG unvollstaendig (%d Bytes gelesen)\n", body.received());
        return false;
    }

    if (!fitsFrame) {
        const int left = (kArtworkSide - fittedWidth) / 2;
        const int top = (kArtworkSide - fittedHeight) / 2;
        frame.pixels.fill(0);
        for (int y = 0; y < fittedHeight; ++y) {
            for (int x = 0; x < fittedWidth; ++x) {
                frame.pixels[(top + y) * kArtworkSide + left + x] =
                    sampleRgb565Area(pixels, decodedWidth, decodedHeight, x, y, fittedWidth, fittedHeight);
            }
        }
    }
    frame.width = static_cast<std::uint8_t>(fittedWidth);
    frame.height = static_cast<std::uint8_t>(fittedHeight);
    frame.visible = true;
    return true;
}

ArtworkResult fetchArtwork(WiFiClientSecure& tls, const char* url, const char* host, ArtworkFrame& frame) {
    const auto lookupStarted = millis();
    IPAddress address;
    if (WiFi.hostByName(host, address) != 1) {
        Serial.printf("Spotify | DNS fuer Cover-Server %s fehlgeschlagen (%lu ms)\n", host,
                      static_cast<unsigned long>(millis() - lookupStarted));
        return ArtworkResult::originUnavailable;
    }

    HTTPClient http;
    if (!http.begin(tls, url)) {
        Serial.printf("Spotify | Cover-Verbindung zu %s konnte nicht gestartet werden\n", host);
        return ArtworkResult::originUnavailable;
    }
    http.useHTTP10(true);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    http.setConnectTimeout(kConnectTimeoutMs);
    http.setTimeout(kDownloadTimeoutMs);
    const char* headers[] = {"Content-Type", "Content-Encoding", "Transfer-Encoding"};
    http.collectHeaders(headers, 3);
    const auto started = millis();
    const int status = http.GET();
    const int size = http.getSize();
    if (status != 200) {
        if (status < 0) {
            char tlsError[128]{};
            const int tlsCode = tls.lastError(tlsError, sizeof(tlsError));
            const auto elapsed = static_cast<unsigned long>(millis() - started);
            Serial.printf("Spotify | HTTPS zu %s fehlgeschlagen (%lu ms, HTTPClient %d, TLS %d)\n",
                          host, elapsed, status, tlsCode);
            if (tlsCode < -1 && tlsError[0]) {
                Serial.printf("Spotify | TLS-Detail: %s\n", tlsError);
            }
        } else {
            Serial.printf("Spotify | Cover-Server %s antwortet mit HTTP %d\n", host, status);
        }
        http.end();
        if (status < 0 || status >= 500) {
            return ArtworkResult::originUnavailable;
        }
        return status == 404 ? ArtworkResult::badImage : ArtworkResult::httpRejected;
    }
    const String type = http.header("Content-Type");
    const String encoding = http.header("Content-Encoding");
    const String transfer = http.header("Transfer-Encoding");
    if (size == 0 || size > kMaxJpegBytes || !type.equalsIgnoreCase("image/jpeg") ||
        (encoding.length() && !encoding.equalsIgnoreCase("identity")) ||
        (transfer.length() && !transfer.equalsIgnoreCase("identity"))) {
        Serial.printf("Spotify | Cover-Antwort abgelehnt (%d Bytes, JPEG %s, Kodierung %s)\n", size,
                      type.equalsIgnoreCase("image/jpeg") ? "ja" : "nein",
                      transfer.length() ? "gesetzt" : "standard");
        http.end();
        return ArtworkResult::badImage;
    }
    JpegBody body(http.getStream(), size);
    const bool decoded = decodeArtwork(body, frame);
    http.end();
    return decoded ? ArtworkResult::ready : ArtworkResult::badImage;
}

ArtworkResult fetchFromCdn(WiFiClientSecure& tls, const char* url, ArtworkFrame& frame, bool alternate) {
    if (!alternate) {
        return fetchArtwork(tls, url, kPrimaryCdn, frame);
    }

    // Both Spotify CDNs serve the same image key. Only the known host changes.
    const char* imageKey = url + sizeof(kSpotifyCoverUrlPrefix) - 1;
    const String alternateUrl = String("https://") + kAlternateCdn + "/image/" + imageKey;
    return fetchArtwork(tls, alternateUrl.c_str(), kAlternateCdn, frame);
}

}  // namespace

ArtworkResult loadArtwork(WiFiClientSecure& tls, const char* url, ArtworkFrame& frame, bool& preferAlternateCdn) {
    frame.visible = false;
    tls.setHandshakeTimeout(kConnectTimeoutMs / 1000);
    const auto initialResult = fetchFromCdn(tls, url, frame, preferAlternateCdn);
    if (initialResult != ArtworkResult::originUnavailable) {
        return initialResult;
    }

    const auto replacement = fetchFromCdn(tls, url, frame, !preferAlternateCdn);
    if (replacement == ArtworkResult::ready || replacement == ArtworkResult::badImage) {
        preferAlternateCdn = !preferAlternateCdn;
        Serial.printf("Spotify | Cover-CDN gewechselt zu %s\n", preferAlternateCdn ? kAlternateCdn : kPrimaryCdn);
    }
    return replacement;
}

}  // namespace spotify
