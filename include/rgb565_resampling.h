#pragma once

#include <algorithm>
#include <cstdint>

// Average each source pixel by the area it covers in the destination pixel.
inline std::uint16_t sampleRgb565Area(const std::uint16_t* pixels, int sourceWidth, int sourceHeight,
                                    int x, int y, int width, int height) {
    const int left = x * sourceWidth;
    const int right = left + sourceWidth;
    const int top = y * sourceHeight;
    const int bottom = top + sourceHeight;
    int red = 0;
    int green = 0;
    int blue = 0;
    for (int sy = top / height; sy * height < bottom; ++sy) {
        const int rows = std::min(bottom, (sy + 1) * height) - std::max(top, sy * height);
        for (int sx = left / width; sx * width < right; ++sx) {
            const int columns = std::min(right, (sx + 1) * width) - std::max(left, sx * width);
            const int weight = rows * columns;
            const auto color = pixels[sy * sourceWidth + sx];
            red += weight * (color >> 11);
            green += weight * ((color >> 5) & 63);
            blue += weight * (color & 31);
        }
    }
    const int total = sourceWidth * sourceHeight;
    return (((red + total / 2) / total) << 11) |
           (((green + total / 2) / total) << 5) |
           ((blue + total / 2) / total);
}
