#include "cd_renderer.h"

#include <algorithm>
#include <cmath>

#include "app_config.h"

namespace {

constexpr float kFullTurn = 6.28318530718f;
constexpr float kOuterRadius = 30.0f;
constexpr float kHoleRadius = 3.8f;
constexpr float kHubRadius = 6.7f;
constexpr float kEdgeFadePx = 1.0f;
static_assert(app_config::kCdRotationPeriodMs > 0, "The CD rotation period must be positive");

float unitClamp(float value) {
    return std::max(0.0f, std::min(value, 1.0f));
}

std::uint8_t toByte(float value) {
    return static_cast<std::uint8_t>(unitClamp(value) * 255.0f + 0.5f);
}

std::uint16_t gray(float value) {
    const auto channel = toByte(value);
    return rgb565(channel, channel, channel);
}

float beam(float alignment) {
    const float energy = std::max(0.0f, alignment);
    const float squared = energy * energy;
    return squared * squared * squared;
}

float spectralChannel(float phase) {
    const float fraction = phase - std::floor(phase);
    return unitClamp(2.0f - 6.0f * std::abs(fraction - 0.5f));
}

std::uint16_t shadeDisc(float radius, float directionX, float directionY) {
    const float primary = beam(0.8f * directionX + 0.6f * directionY);
    const float secondary = beam(-0.96f * directionX + 0.28f * directionY);

    if (radius < kHubRadius) {
        const float hubShade = radius < 4.8f ? 0.63f + 0.21f * primary : 0.23f + 0.24f * secondary;
        const float coverage = unitClamp((radius - kHoleRadius) / kEdgeFadePx);
        return gray(hubShade * coverage);
    }
    if (radius > kOuterRadius - kEdgeFadePx) {
        // Fade the neutral rim toward black within the circle's silhouette.
        const float rimShade = 0.36f + 0.48f * primary + 0.24f * secondary;
        const float coverage = unitClamp((kOuterRadius - radius) / kEdgeFadePx);
        return gray(rimShade * coverage);
    }

    const float radialPosition = (radius - kHubRadius) / (kOuterRadius - kHubRadius);
    const bool darkGroove = (static_cast<unsigned>(radius * 4.0f) & 1u) != 0u;
    const float groove = darkGroove ? -0.035f : 0.035f;
    const float silver = 0.38f + 0.08f * directionY + 0.13f * radialPosition + groove;
    const float highlight = silver + 0.27f * primary + 0.17f * secondary;

    // Let the spectrum run across each reflection and bend along the grooves.
    const float hue = 0.68f * radialPosition + 0.41f * directionX - 0.30f * directionY;
    const float colorMix = 0.75f * primary + 0.49f * secondary;
    const float base = highlight * (1.0f - colorMix) + 0.14f * colorMix;
    const float spectrum = 0.86f * colorMix;

    return rgb565(toByte(base + spectrum * spectralChannel(hue + 0.5f)),
                  toByte(base + spectrum * spectralChannel(hue + 1.0f / 6.0f)),
                  toByte(base + spectrum * spectralChannel(hue - 1.0f / 6.0f)));
}

std::uint16_t sampleArtwork(const CdFrame& image, float x, float y, float coverage) {
    constexpr int width = hardware_config::kPanelWidth;
    constexpr int height = hardware_config::kPanelHeight;
    constexpr unsigned scale = 256;
    constexpr unsigned normalization = scale * scale * scale;
    const int left = static_cast<int>(x);
    const int top = static_cast<int>(y);
    const int right = std::min(left + 1, width - 1);
    const int bottom = std::min(top + 1, height - 1);
    const auto fractionX = static_cast<unsigned>((x - left) * scale);
    const auto fractionY = static_cast<unsigned>((y - top) * scale);
    const std::uint16_t colors[] = {image[top * width + left], image[top * width + right],
                                    image[bottom * width + left], image[bottom * width + right]};
    const unsigned weights[] = {(scale - fractionX) * (scale - fractionY), fractionX * (scale - fractionY),
                                (scale - fractionX) * fractionY, fractionX * fractionY};
    const auto opacity = static_cast<unsigned>(coverage * scale + 0.5f);
    const auto channel = [&](unsigned shift, unsigned mask) {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            value += ((colors[i] >> shift) & mask) * weights[i];
        }
        return ((value * opacity + normalization / 2) / normalization) << shift;
    };
    return static_cast<std::uint16_t>(channel(11, 31) | channel(5, 63) | channel(0, 31));
}

}  // namespace

CdAnimation::CdAnimation(std::uint32_t nowMs) : lastUpdateMs_(nowMs) {}

void CdAnimation::advance(std::uint32_t nowMs) {
    // Unsigned subtraction keeps elapsed time valid across a millis() rollover.
    const std::uint32_t elapsedMs = nowMs - lastUpdateMs_;
    lastUpdateMs_ = nowMs;
    if (playing_) {
        const auto totalMs = std::uint64_t{positionMs_} + elapsedMs;
        positionMs_ = static_cast<std::uint32_t>(totalMs % app_config::kCdRotationPeriodMs);
    }
}

void CdAnimation::setPlaying(bool playing, std::uint32_t nowMs) {
    advance(nowMs);
    playing_ = playing;
}

float CdAnimation::angleRadians() const {
    return kFullTurn * (static_cast<float>(positionMs_) / app_config::kCdRotationPeriodMs);
}

void renderCd(CdFrame& frame, float angleRadians, const CdArtwork* artwork) {
    constexpr int width = hardware_config::kPanelWidth;
    constexpr int height = hardware_config::kPanelHeight;
    constexpr float centerX = (width - 1) * 0.5f;
    constexpr float centerY = (height - 1) * 0.5f;
    const float cosine = std::cos(angleRadians);
    const float sine = std::sin(angleRadians);
    const bool textured = artwork && artwork->width > 0 && artwork->width <= width &&
                          artwork->height > 0 && artwork->height <= height;
    const int imageWidth = textured ? artwork->width : width;
    const int imageHeight = textured ? artwork->height : height;
    const int imageLeft = (width - imageWidth) / 2;
    const int imageTop = (height - imageHeight) / 2;
    const float imageCenterX = imageLeft + (imageWidth - 1) * 0.5f;
    const float imageCenterY = imageTop + (imageHeight - 1) * 0.5f;
    // Sample a centered square inside the cover, excluding any letterboxing.
    const float cropRadius = (std::min(imageWidth, imageHeight) - 1) * 0.5f;
    const float textureScale = cropRadius / kOuterRadius;

    for (int y = 0; y < height; ++y) {
        const float dy = static_cast<float>(y) - centerY;
        for (int x = 0; x < width; ++x) {
            auto& pixel = frame[y * width + x];
            const float dx = static_cast<float>(x) - centerX;
            const float radiusSquared = dx * dx + dy * dy;
            if (radiusSquared < kHoleRadius * kHoleRadius ||
                radiusSquared > kOuterRadius * kOuterRadius) {
                pixel = 0;
                continue;
            }

            const float radius = std::sqrt(radiusSquared);
            const float rotatedX = cosine * dx + sine * dy;
            const float rotatedY = cosine * dy - sine * dx;
            if (textured) {
                const float sourceX = std::max(imageCenterX - cropRadius,
                    std::min(imageCenterX + cropRadius, imageCenterX + rotatedX * textureScale));
                const float sourceY = std::max(imageCenterY - cropRadius,
                    std::min(imageCenterY + cropRadius, imageCenterY + rotatedY * textureScale));
                const float coverage = unitClamp(std::min(radius - kHoleRadius, kOuterRadius - radius) / kEdgeFadePx);
                pixel = sampleArtwork(artwork->pixels, sourceX, sourceY, coverage);
            } else {
                pixel = shadeDisc(radius, rotatedX / radius, rotatedY / radius);
            }
        }
    }
}
