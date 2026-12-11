#pragma once

#include <cstddef>

namespace hardware_config {

constexpr std::size_t kPanelWidth = 64;
constexpr std::size_t kPanelHeight = 64;
constexpr std::size_t kPanelCount = 1;

// Diagnostic geometry for the 32S-M1 layout, pending a physical raster test.
constexpr unsigned kScanRows = 32;

// Output assignments for the photographed 30-pin ESP32 DevKit layout.
struct Hub75Pins {
    int r1 = 25;
    int g1 = 26;
    int b1 = 27;
    int r2 = 14;
    int g2 = 13;
    int b2 = 23;
    int a = 19;
    int b = 21;
    int c = 22;
    int d = 17;  // HUB75 pin 12 may be marked GND; check for continuity before wiring.
    int e = 32;
    int clk = 18;
    int lat = 4;
    int oe = 33;
};

constexpr Hub75Pins kPins{};

}  // namespace hardware_config
