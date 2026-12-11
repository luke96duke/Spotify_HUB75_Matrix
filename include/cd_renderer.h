#pragma once

#include <array>
#include <cstdint>

#include "hardware_config.h"

using CdFrame = std::array<std::uint16_t,
                           hardware_config::kPanelWidth * hardware_config::kPanelHeight>;
struct CdArtwork {
    const CdFrame& pixels;
    int width;
    int height;
};

constexpr std::uint16_t rgb565(std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
    return static_cast<std::uint16_t>(((red & 0xF8u) << 8u) |
                                      ((green & 0xFCu) << 3u) | (blue >> 3u));
}

class CdAnimation {
public:
    explicit CdAnimation(std::uint32_t nowMs);

    void advance(std::uint32_t nowMs);
    void setPlaying(bool playing, std::uint32_t nowMs);
    float angleRadians() const;

private:
    std::uint32_t lastUpdateMs_;
    std::uint32_t positionMs_ = 0;
    bool playing_ = true;
};

void renderCd(CdFrame& frame, float angleRadians, const CdArtwork* artwork = nullptr);
