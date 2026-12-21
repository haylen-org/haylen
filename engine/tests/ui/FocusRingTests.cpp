#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A UI with an image for the focus frame of a theme, whose ring the focus layer of the focused node paints.
class FocusRingTest : public ::testing::Test, public test::UiFixture {
  protected:
    FocusRingTest() : UiFixture({{"content/ui/frame.png", test::TestFiles::toText(test::TestFiles::pngImage(12, 12, 0xFFFFFFFFU))}}) {}

    [[nodiscard]] bool drawsRing() {
        const math::Color focus = getUi().getTheme().getColor(Theme::Color::Focus);
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return std::ranges::any_of(drawn.shapes, [focus](const graphics2d::Shape& shape) { return shape.borderColor == focus && shape.borderWidth > 0.0F; });
    }

    [[nodiscard]] static bool paintsFocusLayer(const Gui& gui, std::string_view id) {
        return !getComponent(gui, id).getLayer(PaintLayer::Focus).empty();
    }
};

// A node that turns the ring off leaves it out for itself and its children, so the app draws the focus its own way, while the focus still moves to them.
TEST_F(FocusRingTest, LeavesTheRingOutOfNodesThatDrawTheirOwnFocus) {
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}, {"kind": "column", "focusRing": false, "children": [{"kind": "button", "id": "quit", "text": "Quit"}]}]})");
    key(input::Key::Down);
    frames(1);
    key(input::Key::Up);
    frames(1);
    EXPECT_TRUE(drawsRing());
    EXPECT_TRUE(paintsFocusLayer(*gui, "play"));

    // The ring leaves the focus layer of the node the focus left.
    key(input::Key::Down);
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "quit"));
    EXPECT_FALSE(drawsRing());
    EXPECT_FALSE(paintsFocusLayer(*gui, "play"));
    EXPECT_FALSE(paintsFocusLayer(*gui, "quit"));
}

// A theme with a focus ring surface frames the focused control with its image where the ring would run, instead of the line.
TEST_F(FocusRingTest, FramesTheFocusWithTheImageOfTheTheme) {
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "padding": 40, "style": {"surfaces": {"focusRing": {"image": "ui/frame.png", "slice": 4}}}, "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    key(input::Key::Right);
    std::vector<math::Rect2D> frame;
    bool framing = false;
    graphics2d::Renderer2D& renderer = getEngine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    // clang-format off
    const std::uint64_t overlay = renderer.addCanvasOverlay([&](graphics2d::Renderer2D& drawing) {
        frame.clear();
        drawing.visitDrawn([&](const graphics2d::Renderer2D::Drawn& drawn) {
            if (drawn.text || !drawn.label.empty()) {
                framing = drawn.label == "ui/frame.png";
            }

            if (framing) {
                frame.push_back(math::Geometry2D::bounds(drawn.corners));
            }
        });
    });
    // clang-format on

    // The image loads on the worker threads, so the frames go on until the frame draws with it.
    ASSERT_TRUE(getFixture().frameUntil([&] { return !frame.empty(); }));
    frames(1);
    renderer.removeCanvasOverlay(overlay);
    math::Rect2D covered = frame.front();
    for (const math::Rect2D& piece : frame) {
        covered = covered.merged(piece);
    }

    const float reach = getMetric(Theme::Metric::FocusGap) + getMetric(Theme::Metric::FocusWidth);
    const math::Rect2D expected = getBounds(*gui, "play").expanded(reach);
    EXPECT_NEAR(covered.x, expected.x, 1.0F);
    EXPECT_NEAR(covered.getRight(), expected.getRight(), 1.0F);
    EXPECT_FALSE(drawsRing());
}

} // namespace haylen::ui
