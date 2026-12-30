#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/GpuUiTest.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class GpuFloatingSurfaceTest : public test::GpuUiTest {
  protected:
    // How a surface comes on screen: with its GUI, with a click, with the pointer resting on its node, as the menu of a node or as a message.
    enum class Opening : std::uint8_t {
        Mounted,
        Click,
        Hover,
        Menu,
        Message,
    };

    struct Floating {
        std::string_view name;
        Opening opening = Opening::Click;
        std::string_view node;
    };

    // Mounts the node on a white page, away from its edges, and opens what floats over it until it rests.
    [[nodiscard]] std::shared_ptr<Gui> open(const Floating& floating) {
        const std::string page = R"({"kind": "column", "padding": 200, "style": {"background": "#FFFFFF"}, "children": [{"kind": "row", "children": [)" + std::string(floating.node) + "]}]}";
        std::shared_ptr<Gui> gui = app->mount(page);
        app->frames(2);
        switch (floating.opening) {
        case Opening::Mounted:
            break;
        case Opening::Click:
            app->click(*gui, "node");
            break;
        case Opening::Hover:
            app->pointer(platform::Event::Type::MouseMove, app->getBounds(*gui, "node").getCenter());
            app->frames(static_cast<int>(app->getMetric(Theme::Metric::TooltipDelay) * 60.0F) + 5);
            break;
        case Opening::Menu:
            gui->command(app->getUi().getContext(), "node", "open", core::Json::object());
            break;
        case Opening::Message:
            static_cast<void>(app->getUi().getNavigation().showMessage({{"text", "Saved"}, {"duration", 0}}));
            break;
        }

        app->frames(60);
        return gui;
    }

    // The frame on the screen of the one surface that casts a shadow, in UI coordinates. What floats beside its node draws at its frame, and a node that floats itself has it as its bounds.
    [[nodiscard]] std::optional<math::Rect2D> findCaster(const Gui& gui, Opening opening) {
        std::vector<graphics2d::DrawList2D::Box> casters = test::UiFixture::inspect(app->getUi()).boxes;
        std::erase_if(casters, [](const graphics2d::DrawList2D::Box& box) { return box.box.shadows.empty(); });
        if (casters.size() != 1) {
            return std::nullopt;
        }

        return opening == Opening::Mounted ? app->getBounds(gui, "node") : casters.front().rect;
    }
};

// Whatever floats over the GUIs shows its shadow on the page around it, past the area of its pane, on every side.
TEST_P(GpuFloatingSurfaceTest, ShowsItsShadowPastItsEdge) {
    constexpr float kAway = 3.0F;
    constexpr std::array<Floating, 10> kFloating{{
        {.name = "menu", .node = R"({"kind": "menuButton", "id": "node", "text": "File", "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}]})"},
        {.name = "select", .node = R"({"kind": "combo", "id": "node", "width": 300, "selected": "easy", "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}]})"},
        {.name = "context menu", .opening = Opening::Menu, .node = R"({"kind": "contextMenu", "id": "node", "items": [{"id": "copy", "text": "Copy"}], "children": [{"kind": "button", "text": "Song"}]})"},
        {.name = "date picker", .node = R"({"kind": "datePicker", "id": "node", "width": 300, "value": "2026-05-20"})"},
        {.name = "time picker", .node = R"({"kind": "timePicker", "id": "node", "width": 300, "value": "10:30"})"},
        {.name = "color picker", .node = R"({"kind": "colorField", "id": "node", "width": 300, "value": "#FF3A7D44"})"},
        {.name = "tooltip", .opening = Opening::Hover, .node = R"({"kind": "button", "id": "node", "text": "Save", "tooltip": "Saves the song"})"},
        {.name = "dialog", .opening = Opening::Mounted, .node = R"({"kind": "dialog", "id": "node", "title": "Quit?", "buttons": [{"id": "no", "text": "Stay"}]})"},
        {.name = "window", .opening = Opening::Mounted, .node = R"({"kind": "window", "id": "node", "title": "Bag", "width": 300, "height": 200})"},
        {.name = "message", .opening = Opening::Message, .node = R"({"kind": "label", "id": "node", "text": "Page"})"},
    }};
    for (const Floating& floating : kFloating) {
        SCOPED_TRACE(floating.name);
        const std::shared_ptr<Gui> gui = open(floating);
        const std::optional<math::Rect2D> frame = findCaster(*gui, floating.opening);
        std::optional<graphics::Image> image;
        ASSERT_NO_FATAL_FAILURE(readScreen(image));
        app->getUi().unmount(*gui);
        if (!frame) {
            ADD_FAILURE() << "Not exactly one surface casts a shadow.";
            continue;
        }

        const math::Vec2 center = frame->getCenter();
        EXPECT_GT(getShade(*image, {center.x, frame->getBottom() + kAway}), 1.5F);
        EXPECT_GT(getShade(*image, {frame->x - kAway, center.y}), 1.5F);
        EXPECT_GT(getShade(*image, {frame->getRight() + kAway, center.y}), 1.5F);
        EXPECT_LT(getShade(*image, {center.x, frame->getBottom() + app->getMetric(Theme::Metric::ShadowSize) * 4.0F}), 1.0F);
    }
}

// A menu whose style takes its shadow away shows the page untouched right at its edge.
TEST_P(GpuFloatingSurfaceTest, LeavesThePageAroundAMenuWithoutAShadow) {
    const std::shared_ptr<Gui> gui = open({.name = "menu", .node = R"({"kind": "menuButton", "id": "node", "text": "File", "style": {"popup": {"shadows": []}}, "items": [{"id": "new", "text": "New"}, {"id": "open", "text": "Open"}]})"});
    ASSERT_FALSE(findCaster(*gui, Opening::Click).has_value());
    ASSERT_EQ(app->getUi().getFocus().getOverlays().getEntries().size(), 1U);
    const math::Rect2D frame = app->getUi().getFocus().getOverlays().getEntries().front().frame;
    std::optional<graphics::Image> image;
    ASSERT_NO_FATAL_FAILURE(readScreen(image));
    EXPECT_LT(getShade(*image, {frame.getCenter().x, frame.getBottom() + 3.0F}), 1.0F);
    EXPECT_LT(getShade(*image, {frame.getRight() + 3.0F, frame.getCenter().y}), 1.0F);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuFloatingSurfaceTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuFloatingSurfaceTest);

} // namespace haylen::ui
