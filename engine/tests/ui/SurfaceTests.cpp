#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/Outputs.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/ui/FocusNavigator.hpp"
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
        getUi().mount(gui, {.surface = &surface});
        frames(2);
        return gui;
    }

    void press(Surface& surface, math::Vec2 point) {
        surface.pointer({.kind = PointerEvent::Kind::Down, .position = point});
        frames();
        surface.pointer({.kind = PointerEvent::Kind::Up, .position = point});
        frames(2);
    }

    [[nodiscard]] static bool hasFocus(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getInteraction().has(InteractionState::State::Focused);
    }

    // The button of the tree of screen readers with the label, as the platform received it.
    [[nodiscard]] std::optional<platform::AccessibilityElement> findButton(std::string_view label) {
        for (const platform::AccessibilityElement& element : getEngine().getAccessibility().getElements()) {
            if (element.role == platform::AccessibilityElement::Role::Button && element.label == label) {
                return element;
            }
        }

        return std::nullopt;
    }

    // The button with the label in the last tree of the window of an output that the platform received.
    [[nodiscard]] std::optional<platform::AccessibilityElement> findOutputButton(std::uint32_t output, std::string_view label) {
        const auto& trees = getFixture().device().getAccessibilityTrees();
        const auto last = std::ranges::find(trees.rbegin(), trees.rend(), output, [](const auto& tree) { return tree.output; });
        if (last == trees.rend()) {
            return std::nullopt;
        }

        for (const platform::AccessibilityElement& element : last->elements) {
            if (element.role == platform::AccessibilityElement::Role::Button && element.label == label) {
                return element;
            }
        }

        return std::nullopt;
    }

    // Where a rectangle in design coordinates of the screen lands in framebuffer pixels of the window.
    [[nodiscard]] math::Rect2D toScreen(const math::Rect2D& rect) {
        const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
        return math::Rect2D::fromMinMax(viewport.toFramebuffer(rect.getMin()), viewport.toFramebuffer(rect.getMax()));
    }

    static constexpr std::string_view kTwoButtons = R"({"kind": "column", "children": [{"kind": "button", "id": "one", "text": "One", "autofocus": true}, {"kind": "button", "id": "two", "text": "Two"}]})";
};

// A surface of 400 by 200 pixels at two pixels a unit is 200 by 100 units, and a GUI of the safe placement starts inside its insets.
TEST_F(SurfaceTest, LaysOutTheGuisOfASurfaceInItsArea) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 400, .height = 200, .pixelDensity = 2.0F, .safeInsets = {.left = 10.0F, .top = 20.0F}});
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
    EXPECT_THROW(getUi().mount(getUi().createGui(core::Json::parse(R"({"kind": "label", "text": "Late"})")), {.surface = surface.get()}), std::invalid_argument);
}

// A pointer that the app hands a surface presses its button, while the same place on the screen presses nothing of the surface.
TEST_F(SurfaceTest, TakesThePointersThatTheAppHandsIt) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> gui = mountOn(*surface, std::string(kTwoButtons));
    const math::Vec2 two = getBounds(*gui, "two").getCenter();

    // The event of the autofocus of the first button reaches the listeners in the update after the frame that drew it.
    frames();
    clearEvents();
    click(two);
    EXPECT_TRUE(getEventNames().empty());

    press(*surface, two);
    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "two:click");
    EXPECT_FALSE(getUi().isUsingPointer());
}

// A surface that holds the keys takes them from the game of a play area that has the focus of the screen, and the game hears them again once the surface gives them back.
TEST_F(SurfaceTest, TakesTheKeysFromAPlayAreaOfTheScreen) {
    input::ActionMap& actions = *getEngine().getService<input::ActionMaps>().getDefault();
    actions.load(core::Json::parse(R"({"actions": [{"name": "jump", "type": "button", "bindings": ["key:down"]}]})"));
    const std::shared_ptr<Gui> screen = mount(R"({"kind": "playArea", "id": "game", "width": 400, "height": 300, "autofocus": true})");
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> panel = mountOn(*surface, std::string(kTwoButtons));
    ASSERT_EQ(getUi().getFocusOwner(), FocusNavigator::Owner::PlayArea);

    getUi().setFocusedSurface(surface.get());
    frames();
    EXPECT_EQ(getUi().getFocusOwner(), FocusNavigator::Owner::Control);

    // The first press shows the ring of the focus, and the next one moves it.
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(hasFocus(*panel, "two"));

    // clang-format off
    const auto hold = [this, &actions](bool down) {
        getEngine().handleEvent({.type = down ? platform::Event::Type::KeyDown : platform::Event::Type::KeyUp, .key = input::Key::Down});
        frames();
        return actions.isDown("jump");
    };
    // clang-format on
    EXPECT_FALSE(hold(true));
    static_cast<void>(hold(false));

    getUi().setFocusedSurface(nullptr);
    frames();
    EXPECT_TRUE(hold(true));
    static_cast<void>(hold(false));
}

// The keys go to the surface that holds them and leave the focus of the screen alone, and the screen takes them back once no surface holds them.
TEST_F(SurfaceTest, KeepsAFocusOfItsOwn) {
    const std::shared_ptr<Gui> screen = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "first", "text": "First", "autofocus": true}, {"kind": "button", "id": "second", "text": "Second"}]})");
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> panel = mountOn(*surface, std::string(kTwoButtons));
    ASSERT_TRUE(isFocused(*screen, "first"));
    ASSERT_TRUE(hasFocus(*panel, "one"));

    // The first press shows the ring of the focus of each, and the next one moves it.
    getUi().setFocusedSurface(surface.get());
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(hasFocus(*panel, "two"));
    EXPECT_TRUE(isFocused(*screen, "first"));

    getUi().setFocusedSurface(nullptr);
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*screen, "second"));
    EXPECT_TRUE(hasFocus(*panel, "two"));
}

// The surface of an output takes the size and the scale of the output, and the pointer over the window of the output in its points.
TEST_F(SurfaceTest, ShowsAGuiOnAnOutputWithTheInputOfItsWindow) {
    getFixture().device().setDisplays({
        {.id = "main-id", .name = "main", .bounds = {0.0F, 0.0F, 1920.0F, 1080.0F}, .workArea = {0.0F, 0.0F, 1920.0F, 1080.0F}, .pixelDensity = 1.0F, .refreshRate = 60.0F, .primary = true},
        {.id = "side-id", .name = "side", .bounds = {1920.0F, 0.0F, 1600.0F, 900.0F}, .workArea = {1920.0F, 0.0F, 1600.0F, 900.0F}, .pixelDensity = 2.0F, .refreshRate = 60.0F},
    });
    getEngine().handleEvent({.type = platform::Event::Type::DisplaysChanged});
    const std::shared_ptr<platform::Output> output = getEngine().getOutputs().open("side-id", {.fullscreen = false, .size = {800.0F, 450.0F}});
    getFixture().device().setOutputReport(output->getId(), {.surface = gpu::Surface{.size = {.width = 1600, .height = 900, .windowWidth = 1600, .windowHeight = 900}}, .pixelDensity = 2.0F});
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
        frames(2);
    }

    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "two:click");

    // The window of the output holds the elements of its GUIs in the pixels of its target, two for each point of the output.
    getFixture().device().setAccessibilityTreeWanted(true);
    frames(2);
    const std::optional<platform::AccessibilityElement> button = findOutputButton(output->getId(), "Two");
    ASSERT_TRUE(button.has_value());
    const math::Rect2D bounds = getBounds(*gui, "two");
    EXPECT_EQ(button->box, (math::Rect2D{bounds.x * 2.0F, bounds.y * 2.0F, bounds.width * 2.0F, bounds.height * 2.0F}));

    // The GUIs leave the surface once its output closes, and the window of the output holds no elements.
    getEngine().getOutputs().close(*output);
    frames(2);
    EXPECT_TRUE(surface->isClosed());
    EXPECT_FALSE(getUi().isMounted(*gui));
    EXPECT_FALSE(findOutputButton(output->getId(), "Two").has_value());
}

// A pointer handed to the UI tells at once whether the GUIs of the surface take it, so the caller hands the ones they leave to what lies behind the surface.
TEST_F(SurfaceTest, TellsWhetherTheGuisTakeAPointer) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200});
    const std::shared_ptr<Gui> gui = mountOn(*surface, std::string(kTwoButtons));
    const math::Vec2 two = getBounds(*gui, "two").getCenter();
    const math::Vec2 empty{290.0F, 190.0F};
    EXPECT_FALSE(getUi().pointer(*surface, {.kind = PointerEvent::Kind::Down, .position = empty}));
    EXPECT_FALSE(getUi().pointer(*surface, {.kind = PointerEvent::Kind::Up, .position = empty}));

    EXPECT_TRUE(getUi().pointer(*surface, {.kind = PointerEvent::Kind::Down, .position = two}));
    frames();
    EXPECT_TRUE(getUi().pointer(*surface, {.kind = PointerEvent::Kind::Up, .position = two}));
    frames(2);
    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "two:click");

    surface->close();
    frames();
    EXPECT_THROW(static_cast<void>(getUi().pointer(*surface, {.position = two})), std::invalid_argument);
}

// A surface that nobody sees draws nothing and keeps its GUIs, and one that draws into a target of the caller waits while that target is missing.
TEST_F(SurfaceTest, DrawsOnlyWhereSomeoneSeesIt) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 300, .height = 200, .mipmaps = true});
    const std::shared_ptr<Gui> gui = mountOn(*surface, std::string(kTwoButtons));
    const auto getMipmaps = [this] { return getFixture().device().getGpu().getLastFrame().mipmapGenerations; };
    frames();
    EXPECT_EQ(getMipmaps(), 1);

    surface->setVisible(false);
    frames();
    EXPECT_EQ(getMipmaps(), 0);
    EXPECT_TRUE(getUi().isMounted(*gui));

    surface->setVisible(true);
    surface->setSharedTarget(graphics::RenderTarget{});
    frames();
    EXPECT_EQ(getMipmaps(), 0);

    surface->setSharedTarget(std::nullopt);
    frames();
    EXPECT_EQ(getMipmaps(), 1);
    EXPECT_THROW(surface->setSharedTarget(getEngine().getGraphics().createRenderTarget(64, 64)), std::invalid_argument);
}

// Screen readers find the elements of a surface of a render target where the app shows its target on the screen, act on them through the focus of the surface, and leave out a surface that shows nowhere or only decorates.
TEST_F(SurfaceTest, GivesScreenReadersTheElementsOfASurfaceWhereItShowsOnTheScreen) {
    static_cast<void>(mount(R"({"kind": "label", "text": "Screen"})"));
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 400, .height = 400, .pixelDensity = 2.0F});
    const std::shared_ptr<Gui> panel = mountOn(*surface, std::string(kTwoButtons));
    getEngine().getAccessibility().setTreeEnabled(true);
    frames(2);
    EXPECT_FALSE(findButton("Two").has_value());

    // The surface of 200 by 200 units shows on the screen at twice its size, from the design point 100, 50.
    surface->setScreenCorners(std::array<math::Vec2, 4>{math::Vec2{100.0F, 50.0F}, math::Vec2{500.0F, 50.0F}, math::Vec2{500.0F, 450.0F}, math::Vec2{100.0F, 450.0F}});
    frames(2);
    const std::optional<platform::AccessibilityElement> two = findButton("Two");
    ASSERT_TRUE(two.has_value());
    const math::Rect2D bounds = getBounds(*panel, "two");
    const math::Rect2D expected = toScreen({100.0F + bounds.x * 2.0F, 50.0F + bounds.y * 2.0F, bounds.width * 2.0F, bounds.height * 2.0F});
    EXPECT_NEAR(two->box.x, expected.x, 0.01F);
    EXPECT_NEAR(two->box.y, expected.y, 0.01F);
    EXPECT_NEAR(two->box.width, expected.width, 0.01F);
    EXPECT_NEAR(two->box.height, expected.height, 0.01F);

    getEngine().getAccessibility().perform({.element = two->id});
    frames(2);
    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "two:click");

    // The keys of the surface put the focus of the screen reader on the element that holds the focus of the surface.
    getUi().setFocusedSurface(surface.get());
    frames(2);
    const std::optional<platform::AccessibilityElement> focused = findButton(hasFocus(*panel, "one") ? "One" : "Two");
    ASSERT_TRUE(focused.has_value());
    EXPECT_EQ(getEngine().getAccessibility().getFocused(), focused->id);

    // Corners that cross each other make no shape on the screen, and a decoration gives no elements.
    surface->setScreenCorners(std::array<math::Vec2, 4>{math::Vec2{100.0F, 50.0F}, math::Vec2{500.0F, 250.0F}, math::Vec2{500.0F, 50.0F}, math::Vec2{100.0F, 250.0F}});
    frames(2);
    EXPECT_FALSE(findButton("Two").has_value());

    surface->setScreenCorners(std::array<math::Vec2, 4>{math::Vec2{100.0F, 50.0F}, math::Vec2{500.0F, 50.0F}, math::Vec2{500.0F, 450.0F}, math::Vec2{100.0F, 450.0F}});
    surface->setDecorative(true);
    frames(2);
    EXPECT_FALSE(findButton("Two").has_value());

    // The map of a target that shows on a curved panel places the elements in place of the corners, and a point that it shows nowhere hides the element there.
    surface->setDecorative(false);
    surface->setScreenMap([](math::Vec2 point) { return std::optional(point + math::Vec2{10.0F, 20.0F}); });
    frames(2);
    const std::optional<platform::AccessibilityElement> mapped = findButton("Two");
    ASSERT_TRUE(mapped.has_value());
    EXPECT_NEAR(mapped->box.x, toScreen({bounds.x + 10.0F, bounds.y + 20.0F, bounds.width, bounds.height}).x, 0.01F);
    surface->setScreenMap([](math::Vec2) { return std::optional<math::Vec2>(); });
    frames(2);
    EXPECT_FALSE(findButton("Two").has_value());

    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(surface->setScreenCorners(std::array<math::Vec2, 4>{math::Vec2{nan, 0.0F}, math::Vec2{}, math::Vec2{}, math::Vec2{}}), std::invalid_argument);
}

// The GUIs of a surface, such as those of a panel in a 3D world, draw their text at the text size of the system as the GUIs of the screen do.
TEST_F(SurfaceTest, FollowsTheTextSizeOfTheSystem) {
    const std::shared_ptr<Surface> surface = getUi().createSurface({.width = 400, .height = 200});
    const std::shared_ptr<Gui> gui = mountOn(*surface, R"({"kind": "column", "align": "start", "children": [{"kind": "label", "id": "title", "text": "Panel"}]})");
    const math::Vec2 size = getBounds(*gui, "title").getSize();

    getFixture().device().setAccessibilitySettings({.textScale = 1.5F, .textCurve = platform::TextCurve::uniform(1.5F)});
    frames(2);
    EXPECT_GT(getBounds(*gui, "title").getSize().y, size.y * 1.3F);
}

// A surface checks its shape before it makes its target.
TEST_F(SurfaceTest, RefusesAShapeWithoutRoom) {
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = 0, .height = 100})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = Surface::kMaxSide + 1, .height = 100})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = 100, .height = 100, .pixelDensity = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().createSurface({.width = 100, .height = 100, .safeInsets = {.left = 60.0F, .right = 60.0F}})), std::invalid_argument);
}

} // namespace haylen::ui
