#include <gtest/gtest.h>

#include <string_view>
#include <vector>

#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {

class ScreenCanvasTest : public ::testing::Test {
  protected:
    // Keeps the panels that a canvas draws and draws nothing else.
    class Recorder final : public ScreenCanvas {
      public:
        void begin(const Options&) override {}
        [[nodiscard]] math::Rect2D getBounds() const override {
            return {};
        }
        void drawRect(const math::Rect2D&, math::Color) override {}
        void drawRectOutline(const math::Rect2D&, float, math::Color) override {}
        void drawLine(math::Vec2, math::Vec2, float, math::Color) override {}
        void drawPanel(const Panel& panel) override {
            panels.push_back(panel);
        }
        void drawText(text::FontFamily&, std::string_view, math::Vec2, const text::Style&) override {}
        void drawImage(const Texture&, const math::Rect2D&, BlendMode::Type, math::Color) override {}
        void pushClip(const math::Rect2D&) override {}
        void popClip() override {}

        std::vector<Panel> panels;
    };

    static constexpr math::Rect2D kTrack{10.0F, 20.0F, 200.0F, 8.0F};

    Recorder canvas;
};

// The fill of a progress bar is a pill at least as wide as the track is tall and never longer than the track, and nothing fills at 0.
TEST_F(ScreenCanvasTest, DrawsProgressAsAPillThatStaysOnItsTrack) {
    canvas.drawProgress(kTrack, 0.0F, math::Color::black(), math::Color::white());
    ASSERT_EQ(canvas.panels.size(), 1U);
    EXPECT_EQ(canvas.panels[0].bounds, kTrack);
    EXPECT_FLOAT_EQ(canvas.panels[0].radius, 4.0F);

    canvas.drawProgress(kTrack, 0.01F, math::Color::black(), math::Color::white());
    ASSERT_EQ(canvas.panels.size(), 3U);
    EXPECT_FLOAT_EQ(canvas.panels[2].bounds.width, 8.0F);
    EXPECT_EQ(canvas.panels[2].color, math::Color::white());

    canvas.drawProgress(kTrack, 0.5F, math::Color::black(), math::Color::white());
    ASSERT_EQ(canvas.panels.size(), 5U);
    EXPECT_FLOAT_EQ(canvas.panels[4].bounds.width, 100.0F);

    canvas.drawProgress(kTrack, 2.0F, math::Color::black(), math::Color::white());
    ASSERT_EQ(canvas.panels.size(), 7U);
    EXPECT_EQ(canvas.panels[6].bounds, kTrack);
}

} // namespace haylen::graphics
