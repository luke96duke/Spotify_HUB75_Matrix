#include <limits>

#include <unity.h>

#include "app_config.h"
#include "cd_renderer.h"

namespace {

constexpr auto kPeriod = app_config::kCdRotationPeriodMs;
constexpr auto kQuarterMs = kPeriod / 4;
constexpr float kQuarterTurn = 1.57079632679f;
constexpr float kAngleAtQuarterMs = 4.0f * kQuarterTurn * (static_cast<float>(kQuarterMs) / kPeriod);
CdFrame frame;
CdFrame rotatedFrame;

std::uint16_t pixelAt(unsigned x, unsigned y) {
    return frame[y * hardware_config::kPanelWidth + x];
}

void packsRgb565Primaries() {
    TEST_ASSERT_EQUAL_HEX16(0x0000, rgb565(0, 0, 0));
    TEST_ASSERT_EQUAL_HEX16(0xF800, rgb565(255, 0, 0));
    TEST_ASSERT_EQUAL_HEX16(0x07E0, rgb565(0, 255, 0));
    TEST_ASSERT_EQUAL_HEX16(0x001F, rgb565(0, 0, 255));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, rgb565(255, 255, 255));
}

void paintsDiscWithClearEdgesAndCenter() {
    frame.fill(0xFFFF);
    renderCd(frame, 0.0f);

    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(0, 0));
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(63, 63));
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(31, 31));
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(35, 31));
    TEST_ASSERT_NOT_EQUAL(0, pixelAt(36, 31));
    TEST_ASSERT_NOT_EQUAL(0, pixelAt(61, 31));
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(62, 31));
    TEST_ASSERT_NOT_EQUAL(0xFFFF, pixelAt(45, 37));
}

void fadesIntoBlackAtBothEdges() {
    renderCd(frame, 0.0f);
    const auto greenAt = [](unsigned x, unsigned y) {
        return static_cast<unsigned>((pixelAt(x, y) >> 5) & 0x3Fu);
    };

    TEST_ASSERT_GREATER_THAN(0, greenAt(61, 31));
    TEST_ASSERT_LESS_THAN(greenAt(60, 31), greenAt(61, 31));
    TEST_ASSERT_GREATER_THAN(0, greenAt(35, 29));
    TEST_ASSERT_LESS_THAN(greenAt(36, 31), greenAt(35, 29));
}

void movesHighlightsWhileKeepingTheMask() {
    renderCd(frame, 0.0f);
    renderCd(rotatedFrame, kQuarterTurn);

    TEST_ASSERT_TRUE(frame != rotatedFrame);
    for (std::size_t i = 0; i < frame.size(); ++i) {
        TEST_ASSERT_EQUAL(frame[i] == 0, rotatedFrame[i] == 0);
    }
}

void coversAndRotatesTheDiscSurface() {
    constexpr int width = hardware_config::kPanelWidth;
    constexpr int height = hardware_config::kPanelHeight;
    constexpr auto red = rgb565(255, 0, 0);
    constexpr auto blue = rgb565(0, 0, 255);
    CdFrame artwork{};
    for (int y = height / 4; y < 3 * height / 4; ++y) {
        for (int x = 0; x < width; ++x) {
            artwork[y * width + x] = x < width / 2 ? red : blue;
        }
    }

    const CdArtwork texture{artwork, width, height / 2};
    renderCd(frame, 0.0f, &texture);
    renderCd(rotatedFrame, kQuarterTurn, &texture);

    TEST_ASSERT_EQUAL_HEX16(red, pixelAt(5, 32));
    TEST_ASSERT_EQUAL_HEX16(blue, pixelAt(58, 32));
    TEST_ASSERT_EQUAL_HEX16(red, rotatedFrame[5 * width + 32]);
    TEST_ASSERT_EQUAL_HEX16(blue, rotatedFrame[58 * width + 32]);
    TEST_ASSERT_EQUAL_HEX16(0, rotatedFrame[31 * width + 31]);
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(0, 0));
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(31, 31));
    TEST_ASSERT_EQUAL_HEX16(0, pixelAt(62, 32));
    TEST_ASSERT_GREATER_THAN(0, pixelAt(61, 32) & 31);
    TEST_ASSERT_LESS_THAN(31, pixelAt(61, 32) & 31);
    const auto blended = pixelAt(31, 12);
    TEST_ASSERT_GREATER_THAN(0, blended >> 11);
    TEST_ASSERT_GREATER_THAN(0, blended & 31);
}

void advancesByElapsedTimeAndWrapsAtFullTurn() {
    CdAnimation stepped(0);
    stepped.advance(kQuarterMs / 2);
    stepped.advance(kQuarterMs);

    CdAnimation direct(0);
    direct.advance(kQuarterMs);

    TEST_ASSERT_FLOAT_WITHIN(0.0001f, kAngleAtQuarterMs, direct.angleRadians());
    TEST_ASSERT_EQUAL_FLOAT(direct.angleRadians(), stepped.angleRadians());

    stepped.advance(2 * kPeriod);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, stepped.angleRadians());
}

void pausesAndResumesWithoutCatchingUp() {
    CdAnimation animation(0);
    animation.setPlaying(false, kQuarterMs);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, kAngleAtQuarterMs, animation.angleRadians());

    animation.advance(kPeriod / 2);
    animation.setPlaying(false, kPeriod - kQuarterMs);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, kAngleAtQuarterMs, animation.angleRadians());

    animation.setPlaying(true, kPeriod);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, kAngleAtQuarterMs, animation.angleRadians());
    animation.advance(kPeriod + kQuarterMs);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.0f * kAngleAtQuarterMs, animation.angleRadians());
}

void handlesMillisecondCounterRollover() {
    constexpr auto maxTime = std::numeric_limits<std::uint32_t>::max();
    constexpr auto timeBeforeWrap = kQuarterMs / 2;
    CdAnimation animation(maxTime - timeBeforeWrap + 1);
    animation.advance(kQuarterMs - timeBeforeWrap);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, kAngleAtQuarterMs, animation.angleRadians());
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(packsRgb565Primaries);
    RUN_TEST(paintsDiscWithClearEdgesAndCenter);
    RUN_TEST(fadesIntoBlackAtBothEdges);
    RUN_TEST(movesHighlightsWhileKeepingTheMask);
    RUN_TEST(coversAndRotatesTheDiscSurface);
    RUN_TEST(advancesByElapsedTimeAndWrapsAtFullTurn);
    RUN_TEST(pausesAndResumesWithoutCatchingUp);
    RUN_TEST(handlesMillisecondCounterRollover);
    return UNITY_END();
}
