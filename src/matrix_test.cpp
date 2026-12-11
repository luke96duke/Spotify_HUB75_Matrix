#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "app_config.h"
#include "cd_renderer.h"
#include "hardware_config.h"
#ifdef ENABLE_SPOTIFY
#include "spotify_artwork.h"
#include "spotify_client.h"
#endif

namespace {

constexpr int kWidth = hardware_config::kPanelWidth;
constexpr int kHeight = 2 * hardware_config::kScanRows;
constexpr int kGridStep = 8;
constexpr auto kBrightness = 255 * app_config::kInitialBrightnessPercent / 100;
constexpr std::uint32_t kStatsIntervalMs = 5000;

static_assert(kHeight == hardware_config::kPanelHeight, "The test assumes two rows per scan address");

HUB75_I2S_CFG makeConfig() {
    constexpr auto& pins = hardware_config::kPins;
    HUB75_I2S_CFG config(kWidth, kHeight, hardware_config::kPanelCount);
    config.gpio = {pins.r1, pins.g1, pins.b1, pins.r2, pins.g2, pins.b2,
                   pins.a, pins.b, pins.c, pins.d, pins.e,
                   pins.lat, pins.oe, pins.clk};
    return config;
}

MatrixPanel_I2S_DMA matrix(makeConfig());
bool displayReady = false;

enum class DemoMode { inactive, running, paused };

DemoMode demoMode = DemoMode::inactive;
CdFrame cdFrame;
CdAnimation cdAnimation(0);
std::uint32_t lastFrameMs = 0;
std::uint32_t statsStartMs = 0;
std::uint32_t frameCount = 0;
std::uint32_t maxFrameUs = 0;

#ifdef ENABLE_SPOTIFY
enum class ArtworkMode { inactive, fullScreen, cd };

ArtworkMode artworkMode = ArtworkMode::inactive;
spotify::ArtworkFrame artwork;

void drawArtwork() {
    if (!artwork.visible) {
        matrix.clearScreen();
        return;
    }

    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            matrix.drawPixel(x, y, artwork.pixels[y * kWidth + x]);
        }
    }
}

void startArtwork() {
    demoMode = DemoMode::inactive;
    artworkMode = ArtworkMode::fullScreen;
    spotify::receiveArtwork(artwork);
    drawArtwork();
    Serial.println("HUB75 | Albumcover-Modus");
}
#endif

void drawCdFrame(std::uint32_t nowMs) {
    const std::uint32_t startedUs = micros();
    cdAnimation.advance(nowMs);
#ifdef ENABLE_SPOTIFY
    const CdArtwork texture{artwork.pixels, artwork.width, artwork.height};
    renderCd(cdFrame, cdAnimation.angleRadians(),
             artworkMode == ArtworkMode::cd && artwork.visible ? &texture : nullptr);
#else
    renderCd(cdFrame, cdAnimation.angleRadians());
#endif
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            matrix.drawPixel(x, y, cdFrame[y * kWidth + x]);
        }
    }
    lastFrameMs = nowMs;
    const std::uint32_t frameUs = micros() - startedUs;
    if (frameUs > maxFrameUs) {
        maxFrameUs = frameUs;
    }
    ++frameCount;
}

void resetStats(std::uint32_t nowMs) {
    statsStartMs = nowMs;
    frameCount = 0;
    maxFrameUs = 0;
}

void startCd(std::uint32_t nowMs) {
    cdAnimation = CdAnimation(nowMs);
    demoMode = DemoMode::running;
    drawCdFrame(nowMs);
    resetStats(nowMs);
}

#ifdef ENABLE_SPOTIFY
void startArtworkCd(std::uint32_t nowMs) {
    artworkMode = ArtworkMode::cd;
    spotify::receiveArtwork(artwork);
    startCd(nowMs);
    Serial.println("HUB75 | Albumcover als CD. Mit p Drehung pausieren oder fortsetzen.");
}

void updateArtwork(std::uint32_t nowMs) {
    if (artworkMode == ArtworkMode::inactive || !spotify::receiveArtwork(artwork)) {
        return;
    }
    if (artworkMode == ArtworkMode::fullScreen) {
        drawArtwork();
        return;
    }
    if (demoMode == DemoMode::paused) {
        drawCdFrame(nowMs);
    }
}
#endif

void toggleDemoPause(std::uint32_t nowMs) {
    if (demoMode == DemoMode::running) {
        // Freeze at the angle already visible on the panel.
        cdAnimation.setPlaying(false, lastFrameMs);
        demoMode = DemoMode::paused;
        Serial.println("CD paused.");
    } else if (demoMode == DemoMode::paused) {
        cdAnimation.setPlaying(true, nowMs);
        lastFrameMs = nowMs;
        resetStats(nowMs);
        demoMode = DemoMode::running;
        Serial.println("CD resumed.");
    }
}

void updateDemo(std::uint32_t nowMs) {
    if (demoMode != DemoMode::running || nowMs - lastFrameMs < app_config::kTargetFrameIntervalMs) {
        return;
    }
    drawCdFrame(nowMs);

    const std::uint32_t elapsedMs = nowMs - statsStartMs;
    if (elapsedMs >= kStatsIntervalMs) {
        const double fps = frameCount * 1000.0 / elapsedMs;
        Serial.printf("CD | %.1f FPS | max frame %lu us | heap %lu B | min heap %lu B\n",
                      fps, static_cast<unsigned long>(maxFrameUs),
                      static_cast<unsigned long>(ESP.getFreeHeap()),
                      static_cast<unsigned long>(ESP.getMinFreeHeap()));
        resetStats(nowMs);
    }
}

void showColorBars() {
    const std::uint16_t colors[] = {matrix.color565(255, 0, 0), matrix.color565(0, 255, 0),
                                    matrix.color565(0, 0, 255), matrix.color565(255, 255, 255)};
    constexpr int stripeWidth = kWidth / 4;
    for (int stripe = 0; stripe < 4; ++stripe) {
        matrix.fillRect(stripe * stripeWidth, 0, stripeWidth, kHeight, colors[stripe]);
    }
}

void showGrid() {
    matrix.clearScreen();
    const auto white = matrix.color565(255, 255, 255);
    for (int x = 0; x < kWidth; x += kGridStep) {
        matrix.drawFastVLine(x, 0, kHeight, white);
    }
    for (int y = 0; y < kHeight; y += kGridStep) {
        matrix.drawFastHLine(0, y, kWidth, white);
    }
    matrix.fillRect(0, 0, 4, 4, matrix.color565(255, 0, 0));
    matrix.fillRect(kWidth - 4, 0, 4, 4, matrix.color565(0, 255, 0));
    matrix.fillRect(0, kHeight - 4, 4, 4, matrix.color565(0, 0, 255));
    matrix.fillRect(kWidth - 4, kHeight - 4, 4, 4, white);
}

}  // namespace

void setup() {
#ifdef ENABLE_SPOTIFY
    Serial.setRxBufferSize(2048);
#endif
    Serial.begin(115200);
    digitalWrite(hardware_config::kPins.oe, HIGH);
    pinMode(hardware_config::kPins.oe, OUTPUT);
    Serial.println("HUB75 | s: start | d: CD | p: pause/resume | c: RGBW | g: grid | x: black");
#ifdef ENABLE_SPOTIFY
    Serial.println("HUB75 | a: Albumcover | r: Albumcover als CD");
    spotify::begin();
#endif
}

void loop() {
    const std::uint32_t nowMs = millis();
    int command = Serial.read();
#ifdef ENABLE_SPOTIFY
    // Drain provisioning bytes promptly without forwarding them as display commands.
    const bool provisioning = spotify::handleSerial(command);
    if (provisioning) {
        for (int count = 0; count < 63 && Serial.available() && spotify::handleSerial(Serial.peek()); ++count) {
            Serial.read();
        }
        command = -1;
    }
#endif
    if (command == 's' && !displayReady) {
        displayReady = matrix.begin();
        if (displayReady) {
            matrix.clearScreen();
            matrix.setBrightness8(kBrightness);
#ifdef ENABLE_SPOTIFY
            startArtwork();
#else
            Serial.println("HUB75 ready. Send d for the CD, c for colors or g for the grid.");
#endif
        } else {
            Serial.println("HUB75 initialization failed.");
        }
    } else if (displayReady) {
#ifdef ENABLE_SPOTIFY
        if (command == 'd' || command == 'c' || command == 'g' || command == 'x') {
            artworkMode = ArtworkMode::inactive;
        }
#endif
        switch (command) {
#ifdef ENABLE_SPOTIFY
            case 'a':
                startArtwork();
                break;
            case 'r':
                startArtworkCd(nowMs);
                break;
#endif
            case 'd':
                startCd(nowMs);
                Serial.println("CD running. Send p to pause or resume.");
                break;
            case 'p':
                toggleDemoPause(nowMs);
                break;
            case 'c':
                demoMode = DemoMode::inactive;
                showColorBars();
                break;
            case 'g':
                demoMode = DemoMode::inactive;
                showGrid();
                break;
            case 'x':
                demoMode = DemoMode::inactive;
                matrix.clearScreen();
                break;
        }
    }
#ifdef ENABLE_SPOTIFY
    updateArtwork(nowMs);
#endif
    updateDemo(nowMs);
    delay(1);
}
