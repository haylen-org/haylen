#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// The GUIs of a surface lay out in its area, hear the pointers that the app or the window of its output hands it and keep a focus of their own.
class SurfaceTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Mounts a GUI of the JSON on the surface and runs a frame, so it lays out.
    std::shared_ptr<Gui> mountOn(Surface& surface, const std::string& json, Placement placement = Placement::Screen) {
        std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(json), placement);
        getUi().mount(gui, surface);
        frames(2);
        return gui;
    }

    void press(Surface& surface, math::Vec2 point) {
        surface.pointer({.kind = PointerEvent::Kind::Down, .position = point});
        frames();
        surface.pointer({.kind = PointerEvent::Kind::Up, .position = point});
        frames();
    }

    [[nodiscard]] static bool hasFocus(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getInteraction().has(InteractionState::State::Focused);
    }

    static constexpr std::string_view kTwoButtons = R"({"kind": "column", "children": [{"kind": "button", "id": "one", "text": "One", "autofocus": true}, {"kind": "button", "id": "two", "text": "Two"}]})";
};

// A surface of 400 by 200 pixels at two pixels a unit is 200 by 100 units, and a GUI of the safe placement starts inside its insets.
TEST_F(SurfaceTest, LaysOutTheGuisOfASurfaceInItsArea) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 400, .height = 200, .scale = 2.0F, .safeInsets = {.left = 10.0F, .top = 20.0F}});
    EXPECT_EQ(surface->getSize(), (math::Vec2{200.0F, 100.0F}));
    EXPECT_EQ(surface->getSafeRect(), (math::Rect2D{10.0F, 20.0F, 190.0F, 80.0F}));

    const std::shared_ptr<Gui> safe = mountOn(*surface, R"({"kind": "column", "children": [{"kind": "label", "id": "title", "text": "Panel"}]})", Placement::Safe);
    const std::shared_ptr<Gui> whole = mountOn(*surface, R"({"kind": "column", "children": [{"kind": "label", "id": "corner", "text": "Corner"}]})");
    EXPECT_EQ(getBounds(*safe, "title").getMin(), (math::Vec2{10.0F, 20.0F}));
    EXPECT_EQ(getBounds(*whole, "corner").getMin(), (math::Vec2{0.0F, 0.0F}));
    EXPECT_TRUE(getUi().isMounted(*safe));

    // Closing the surface unmounts its GUIs in the next update, and a closed surface takes no GUI.
    surface->close();
    frames();
    EXPECT_FALSE(getUi().isMounted(*safe));
    EXPECT_FALSE(getUi().isMounted(*whole));
    EXPECT_THROW(getUi().mount(getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Late"})")), *surface), std::invalid_argument);
}

// A pointer that the app hands a surface presses its button, while the same place on the screen presses nothing of the surface.
TEST_F(SurfaceTest, TakesThePointersThatTheAppHandsIt) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> gui = mountOn(*surface, std::string(kTwoButtons));
    const math::Vec2 two = getBounds(*gui, "two").getCenter();

    click(two);
    EXPECT_TRUE(getEventNames().empty());

    press(*surface, two);
    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "two:click");
    EXPECT_FALSE(getUi().isUsingPointer());
}

// The keys go to the surface that holds them and leave the focus of the screen alone, and the screen takes them back once no surface holds them.
TEST_F(SurfaceTest, KeepsAFocusOfItsOwn) {
    const std::shared_ptr<Gui> screen = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First", "autofocus": true}, {"kind": "button", "id": "second", "text": "Second"}]})");
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> panel = mountOn(*surface, std::string(kTwoButtons));
    ASSERT_TRUE(isFocused(*screen, "first"));
    ASSERT_TRUE(hasFocus(*panel, "one"));

    getUi().setFocusedSurface(surface.get());
    key(input::Key::Down);
    EXPECT_TRUE(hasFocus(*panel, "two"));
    EXPECT_TRUE(isFocused(*screen, "first"));

    getUi().setFocusedSurface(nullptr);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*screen, "second"));
    EXPECT_TRUE(hasFocus(*panel, "two"));
}

// The surface of an output takes the size and the scale of the output, and the pointer over the window of the output in its points.
TEST_F(SurfaceTest, ShowsAGuiOnAnOutputWithTheInputOfItsWindow) {
    getFixture().device().setDisplays({
        {.id = "main-id", .name = "main", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1080.0F}, .scale = 1.0F, .refreshRate = 60.0F, .primary = true},
        {.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1600.0F, 900.0F}, .workArea = {1920.0F, 0.0F, 1600.0F, 900.0F}, .scale = 2.0F, .refreshRate = 60.0F},
    });
    getEngine().handleEvent({.type = platform::Event::Type::DisplaysChanged});
    const std::shared_ptr<platform::Output> output = getEngine().getOutputs().open("side-id", {.fullscreen = false, .size = {800.0F, 450.0F}});
    getFixture().device().setOutputReport(output->getId(), {.surface = gpu::Surface{.size = {.width = 1600, .height = 900, .windowWidth = 1600, .windowHeight = 900}}, .scale = 2.0F});
    getEngine().handleEvent({.type = platform::Event::Type::OutputChanged, .output = output->getId()});
    frames();
    ASSERT_EQ(output->getState(), platform::Output::State::Shown);

    const std::shared_ptr<Surface> surface = getUi().createSurface(output);
    EXPECT_EQ(surface->getSize(), (math::Vec2{800.0F, 450.0F}));
    EXPECT_THROW(static_cast<void>(getUi().createSurface(output)), std::invalid_argument);
    const std::shared_ptr<Gui> gui = mountOn(*surface, std::string(kTwoButtons));
    const math::Vec2 two = getBounds(*gui, "two").getCenter();
    for (const platform::Event::Type type : {platform::Event::Type::MouseDown, platform::Event::Type::MouseUp}) {
        getEngine().handleEvent({.type = type, .position = two, .output = output->getId()});
        frames();
    }

    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "two:click");

    // The GUIs leave the surface once its output closes.
    getEngine().getOutputs().close(*output);
    frames(2);
    EXPECT_TRUE(surface->isClosed());
    EXPECT_FALSE(getUi().isMounted(*gui));
}

// A surface checks its shape before it makes its target.
TEST_F(SurfaceTest, RefusesAShapeWithoutRoom) {
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = 0, .height = 100})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = Surface::kMaxSide + 1, .height = 100})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = 100, .height = 100, .scale = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = 100, .height = 100, .safeInsets = {.left = 60.0F, .right = 60.0F}})), std::invalid_argument);
}

} // namespace haylen::ui
