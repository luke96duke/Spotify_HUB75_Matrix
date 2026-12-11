#ifndef PIO_UNIT_TESTING

#include <charconv>
#include <cstring>
#include <fstream>
#include <iostream>

#include "cd_renderer.h"

namespace {

CdFrame frame;

bool writePreview(const char* path) {
    constexpr auto width = static_cast<std::uint32_t>(hardware_config::kPanelWidth);
    constexpr auto height = static_cast<std::uint32_t>(hardware_config::kPanelHeight);
    constexpr auto rowBytes = (width * 3u + 3u) & ~3u;
    constexpr auto imageBytes = rowBytes * height;

    // BMP file header (14 bytes) followed by a BITMAPINFOHEADER (40 bytes).
    std::array<std::uint8_t, 54> header{};
    const auto setField = [&header](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4; ++byte) {
            header[offset + byte] = static_cast<std::uint8_t>(value >> (byte * 8));
        }
    };
    header[0] = 'B';
    header[1] = 'M';
    setField(2, static_cast<std::uint32_t>(header.size()) + imageBytes);
    setField(10, static_cast<std::uint32_t>(header.size()));
    setField(14, 40);
    setField(18, width);
    setField(22, height);
    header[26] = 1;   // Color planes.
    header[28] = 24;  // Bits per pixel.
    setField(34, imageBytes);

    std::ofstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }
    file.write(reinterpret_cast<const char*>(header.data()), header.size());
    std::array<std::uint8_t, rowBytes> row{};
    for (std::size_t y = height; y > 0; --y) {
        for (std::size_t x = 0; x < width; ++x) {
            const auto pixel = frame[(y - 1) * width + x];
            row[3 * x] = static_cast<std::uint8_t>((pixel & 31u) * 255u / 31u);
            row[3 * x + 1] = static_cast<std::uint8_t>(((pixel >> 5) & 63u) * 255u / 63u);
            row[3 * x + 2] = static_cast<std::uint8_t>((pixel >> 11) * 255u / 31u);
        }
        file.write(reinterpret_cast<const char*>(row.data()), row.size());
    }
    file.close();
    return static_cast<bool>(file);
}

}  // namespace

int main(int argc, char* argv[]) {
    std::uint32_t timeMs = 0;
    if (argc > 3) {
        std::cerr << "Usage: program [output.bmp] [elapsed_ms]\n";
        return 2;
    }
    if (argc == 3) {
        const char* end = argv[2] + std::strlen(argv[2]);
        const auto result = std::from_chars(argv[2], end, timeMs);
        if (result.ec != std::errc{} || result.ptr != end) {
            std::cerr << "Elapsed time must be an unsigned 32-bit integer in milliseconds.\n";
            return 2;
        }
    }

    const char* path = argc > 1 ? argv[1] : "cd-preview.bmp";
    CdAnimation animation(0);
    animation.advance(timeMs);
    renderCd(frame, animation.angleRadians());
    if (!writePreview(path)) {
        std::cerr << "Could not write " << path << '\n';
        return 1;
    }
    std::cout << "Wrote " << path << '\n';
    return 0;
}

#endif  // PIO_UNIT_TESTING
