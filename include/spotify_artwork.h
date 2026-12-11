#pragma once

#include <array>
#include <cstdint>

#include "hardware_config.h"

class WiFiClientSecure;

namespace spotify {

constexpr int kArtworkSide = hardware_config::kPanelWidth;
static_assert(kArtworkSide == hardware_config::kPanelHeight, "Artwork uses a square panel");
constexpr char kSpotifyCoverUrlPrefix[] = "https://i.scdn.co/image/";

struct ArtworkFrame {
    std::array<std::uint16_t, kArtworkSide * kArtworkSide> pixels{};
    std::uint8_t width = 0;
    std::uint8_t height = 0;
    bool visible = false;
};

enum class ArtworkResult { ready, badImage, originUnavailable, httpRejected };

// The session supplies a validated Spotify cover URL and remembers the working CDN.
ArtworkResult loadArtwork(WiFiClientSecure& tls, const char* url, ArtworkFrame& frame, bool& preferAlternateCdn);

}  // namespace spotify
