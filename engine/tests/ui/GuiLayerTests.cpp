#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/InputContext.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "support/AllocationTracker.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class GuiLayerTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A node that takes the pointer and writes down every pointer that enters and leaves it, with at most one child that fills it.
    class HoverProbe final : public Component {
      public:
        static void describe(KindBuilder<HoverProbe>& builder) {
            builder.name("HoverProbe");
        }

        [[nodiscard]] std::size_t getChildLimit() const noexcept override {
            return 1;
        }
        [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
            return PointerCoverage::Take;
        }
        void handlePointer(InputContext&, const PointerEvent& event) override {
            if (event.kind == PointerEvent::Kind::Enter) {
                heard += 'e';
            } else if (event.kind == PointerEvent::Kind::Leave) {
                heard += 'l';
            }
        }

        std::string heard;

      protected:
        [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override {
            auto visible = getLayoutChildren();
            return visible.empty() ? math::Vec2{} : visible.front()->measure(layout, constraints);
        }
        void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override {
            auto visible = getLayoutChildren();
            if (!visible.empty()) {
                visible.front()->arrange(layout, bounds);
            }
        }
        void render(Context& context, const math::Rect2D&) override {
            drawChildren(context);
        }
    };

    // Returns the last decision the layer kept for a pointer, or nothing.
    [[nodiscard]] std::optional<GuiLayer::Decision> findDecision(std::uint64_t pointer) {
        std::optional<GuiLayer::Decision> found;
        for (const GuiLayer::Decision& decision : getUi().getGuiLayer().getDecisions()) {
            if (decision.arena.pointer == pointer) {
                found = decision;
            }
        }

        return found;
    }

    // The id of the node that won a decision, or an empty id when none won.
    [[nodiscard]] static std::string getWinnerId(const GuiLayer::Decision& decision) {
        const std::shared_ptr<Gui> gui = decision.gui.lock();
        const Component* node = gui ? gui->findNode(decision.node) : nullptr;
        return node != nullptr ? node->getId() : std::string();
    }

    [[nodiscard]] bool hasEvent(const std::string& name) const {
        return countEvents(name) > 0;
    }

    [[nodiscard]] HoverProbe& getProbe(const Gui& gui, std::string_view id) {
        auto* probe = dynamic_cast<HoverProbe*>(gui.find(id));
        if (probe == nullptr) {
            throw std::logic_error("The GUI has no hover probe with the id.");
        }

        return *probe;
    }

    // A list taller than its area whose rows are buttons.
    std::shared_ptr<Gui> mountList() {
        // clang-format off
        return mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "width": 400, "height": 300, "children": [{"kind": "column", "gap": 0, "children": [
            {"kind": "button", "id": "first", "text": "First", "height": 200},
            {"kind": "button", "id": "second", "text": "Second", "height": 200},
            {"kind": "button", "id": "third", "text": "Third", "height": 200},
            {"kind": "button", "id": "fourth", "text": "Fourth", "height": 200},
            {"kind": "button", "id": "fifth", "text": "Fifth", "height": 200}
        ]}]}]})");
        // clang-format on
    }
};

// The finger of a touch stick belongs to the stick until it lifts, so a second finger taps a button as if it were alone on the screen.
TEST_F(GuiLayerTest, AStickClaimsItsFingerWhileASecondFingerTapsAButton) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 100, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "button", "id": "save", "text": "Save", "width": 200, "height": 80}
    ]})");
    // clang-format on
    frames(2);
    const math::Vec2 center = getBounds(*gui, "stick").getCenter();
    const math::Vec2 save = getBounds(*gui, "save").getCenter();

    touch(platform::Event::Type::TouchBegan, 1, center);
    frames();
    const std::optional<GuiLayer::Decision> claimed = findDecision(1);
    ASSERT_TRUE(claimed.has_value());
    EXPECT_EQ(claimed->arena.gesture, GestureArena::Gesture::Claim);
    EXPECT_EQ(claimed->arena.reason, GestureArena::Reason::Claimed);
    EXPECT_EQ(getWinnerId(*claimed), "stick");

    touch(platform::Event::Type::TouchMoved, 1, center + math::Vec2{600.0F, 0.0F});
    frames();
    EXPECT_GT(getEngine().getService<input::VirtualInput>().getStick("move").x, 0.9F);

    // A tap clicks in the second frame after it lifts and the app hears the click in the third.
    touch(platform::Event::Type::TouchBegan, 2, save);
    frames();
    touch(platform::Event::Type::TouchEnded, 2, save);
    frames(3);
    EXPECT_TRUE(hasEvent("save:click"));
    const std::optional<GuiLayer::Decision> tapped = findDecision(2);
    ASSERT_TRUE(tapped.has_value());
    EXPECT_EQ(tapped->arena.gesture, GestureArena::Gesture::Tap);
    EXPECT_EQ(getWinnerId(*tapped), "save");
    EXPECT_GT(getEngine().getService<input::VirtualInput>().getStick("move").x, 0.9F);

    touch(platform::Event::Type::TouchEnded, 1, center + math::Vec2{600.0F, 0.0F});
    frames();
    EXPECT_EQ(getEngine().getService<input::VirtualInput>().getStick("move"), math::Vec2());
}

TEST_F(GuiLayerTest, ADragThatStartsOnAButtonScrollsTheListAndPressesNothing) {
    auto gui = mountList();
    frames(2);
    const math::Rect2D first = getBounds(*gui, "first");
    swipe(first.getCenter(), first.getCenter() - math::Vec2{0.0F, 200.0F});
    EXPECT_LT(getBounds(*gui, "first").y, first.y);
    EXPECT_FALSE(hasEvent("first:click"));

    const std::optional<GuiLayer::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->arena.gesture, GestureArena::Gesture::ScrollVertical);
    EXPECT_EQ(decision->arena.reason, GestureArena::Reason::Slop);
    EXPECT_EQ(getWinnerId(*decision), "area");
}

TEST_F(GuiLayerTest, AFingerThatLandsOnAFlingCatchesItAndPressesNothing) {
    auto gui = mountList();
    frames(2);
    const math::Rect2D area = getBounds(*gui, "area");
    const math::Vec2 start{getBounds(*gui, "second").getCenter().x, area.getBottom() - 40.0F};
    touch(platform::Event::Type::TouchBegan, 1, start);
    frames();
    for (int step = 1; step <= 3; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, start - math::Vec2{0.0F, static_cast<float>(step) * 60.0F});
        frames();
    }

    touch(platform::Event::Type::TouchEnded, 1, start - math::Vec2{0.0F, 180.0F});
    frames();
    touch(platform::Event::Type::TouchBegan, 2, start);
    frames();
    touch(platform::Event::Type::TouchEnded, 2, start);
    frames(2);

    const std::optional<GuiLayer::Decision> decision = findDecision(2);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->arena.reason, GestureArena::Reason::Caught);
    EXPECT_EQ(getWinnerId(*decision), "area");
    for (const char* name : {"first:click", "second:click", "third:click", "fourth:click", "fifth:click"}) {
        EXPECT_FALSE(hasEvent(name)) << name;
    }
}

// A button holds the press of the mouse in its node while the mouse is down, and the mouse keeps the press wherever it goes, so a release back over the button clicks it and a release away from it clicks nothing.
TEST_F(GuiLayerTest, AButtonHoldsThePressOfTheMouseInItsNode) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "save", "text": "Save", "width": 200, "height": 80}]})");
    frames(2);
    const math::Vec2 save = getBounds(*gui, "save").getCenter();
    const math::Vec2 away = save + math::Vec2{400.0F, 300.0F};
    const PointerState& state = getComponent(*gui, "save").getPointerState();

    pointer(platform::Event::Type::MouseMove, save);
    pointer(platform::Event::Type::MouseDown, save);
    frames(2);
    EXPECT_TRUE(state.isPressed());
    pointer(platform::Event::Type::MouseMove, away);
    frames();
    EXPECT_TRUE(state.isPressed()) << "The mouse keeps its press past the slop.";
    pointer(platform::Event::Type::MouseMove, save);
    pointer(platform::Event::Type::MouseUp, save);
    frames(3);
    EXPECT_FALSE(state.isPressed());
    EXPECT_TRUE(hasEvent("save:click"));

    clearEvents();
    pointer(platform::Event::Type::MouseDown, save);
    frames();
    pointer(platform::Event::Type::MouseMove, away);
    pointer(platform::Event::Type::MouseUp, away);
    frames(3);
    EXPECT_FALSE(hasEvent("save:click"));
}

// A control inside an area that scrolls looks pressed only once a finger rested on it, since a finger that starts to scroll presses nothing, while a tap shorter than that clicks at once and shows its press for a moment. The mouse and a control outside such an area look pressed at once.
TEST_F(GuiLayerTest, LooksPressedOnceAFingerRestsInsideAnAreaThatScrolls) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "outside", "text": "Outside", "height": 60},
        {"kind": "scroll", "id": "area", "width": 400, "height": 300, "children": [{"kind": "column", "children": [{"kind": "button", "id": "row", "text": "Row", "height": 60}, {"kind": "spacer", "height": 900}]}]}
    ]})");
    const auto looksPressed = [&](std::string_view id) {
        return getComponent(*gui, id).getInteraction().has(InteractionState::State::Pressed);
    };
    // clang-format on
    frames(2);
    const math::Vec2 row = getBounds(*gui, "row").getCenter();

    touch(platform::Event::Type::TouchBegan, 1, row);
    frames(3);
    EXPECT_TRUE(getComponent(*gui, "row").getPointerState().isPressed());
    EXPECT_FALSE(looksPressed("row"));
    frames(5);
    EXPECT_TRUE(looksPressed("row"));
    touch(platform::Event::Type::TouchMoved, 1, row - math::Vec2{0.0F, 60.0F});
    frames();
    EXPECT_FALSE(looksPressed("row")) << "The area took the finger.";
    touch(platform::Event::Type::TouchEnded, 1, row - math::Vec2{0.0F, 60.0F});
    frames(120);

    clearEvents();
    gui->command(getUi().getContext(), "area", "scrollTo", {{"offset", 0}, {"animated", false}});
    frames(2);
    touch(platform::Event::Type::TouchBegan, 1, row);
    frames();
    touch(platform::Event::Type::TouchEnded, 1, row);
    frames(2);
    EXPECT_TRUE(hasEvent("row:click")) << "The click never waits.";
    EXPECT_TRUE(looksPressed("row"));
    frames(6);
    EXPECT_FALSE(looksPressed("row"));

    pointer(platform::Event::Type::MouseMove, row);
    pointer(platform::Event::Type::MouseDown, row);
    frames();
    EXPECT_TRUE(looksPressed("row"));
    pointer(platform::Event::Type::MouseUp, row);
    touch(platform::Event::Type::TouchBegan, 1, getBounds(*gui, "outside").getCenter());
    frames();
    EXPECT_TRUE(looksPressed("outside"));
}

// A second finger on the screen cancels the press of a finger that nobody won yet, so a pinch that starts on a button never clicks it.
TEST_F(GuiLayerTest, ASecondFingerCancelsThePressOfAButton) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 100, "children": [
        {"kind": "button", "id": "save", "text": "Save", "width": 200, "height": 80},
        {"kind": "button", "id": "load", "text": "Load", "width": 200, "height": 80}
    ]})");
    // clang-format on
    frames(2);
    const math::Vec2 save = getBounds(*gui, "save").getCenter();
    const math::Vec2 load = getBounds(*gui, "load").getCenter();
    touch(platform::Event::Type::TouchBegan, 1, save);
    frames();
    EXPECT_TRUE(getComponent(*gui, "save").getPointerState().isPressed());

    touch(platform::Event::Type::TouchBegan, 2, load);
    frames();
    EXPECT_FALSE(getComponent(*gui, "save").getPointerState().isPressed());
    touch(platform::Event::Type::TouchEnded, 1, save);
    touch(platform::Event::Type::TouchEnded, 2, load);
    frames(3);
    EXPECT_FALSE(hasEvent("save:click"));
}

// A press on a window of the UI brings it to the front, so the next press where it overlaps another window reaches the window that came to the front.
TEST_F(GuiLayerTest, AWindowComesToTheFrontWhenPressed) {
    // clang-format off
    auto gui = mount(R"({"kind": "stack", "children": [
        {"kind": "window", "id": "back", "title": "Back", "x": 100, "y": 100, "width": 500, "height": 400, "children": [{"kind": "button", "id": "first", "text": "First", "width": 480, "height": 300}]},
        {"kind": "window", "id": "front", "title": "Front", "x": 300, "y": 250, "width": 500, "height": 400, "children": [{"kind": "button", "id": "second", "text": "Second", "width": 480, "height": 300}]}
    ]})");
    // clang-format on
    frames(2);
    const math::Rect2D first = getBounds(*gui, "first");
    const math::Rect2D second = getBounds(*gui, "second");
    const math::Rect2D overlap = math::Rect2D::fromMinMax(math::Vec2::max(first.getMin(), second.getMin()), math::Vec2::min(first.getMax(), second.getMax()));
    ASSERT_FALSE(overlap.isEmpty());
    click(overlap.getCenter());
    EXPECT_TRUE(hasEvent("second:click"));
    EXPECT_FALSE(hasEvent("first:click"));

    clearEvents();
    click({first.x + 20.0F, first.y + 20.0F});
    click(overlap.getCenter());
    EXPECT_EQ(countEvents("first:click"), 2U);
    EXPECT_FALSE(hasEvent("second:click"));

    // A window that opens again comes to the front too.
    clearEvents();
    gui->set("front", {{"open", false}});
    frames(2);
    gui->set("front", {{"open", true}});
    frames(2);
    click(overlap.getCenter());
    EXPECT_TRUE(hasEvent("second:click"));
    EXPECT_FALSE(hasEvent("first:click"));
}

// A press and a release that reach the UI in the same frame press the button, as a quick click does or a system that delivers both at once.
TEST_F(GuiLayerTest, PressesAButtonWithAPressAndAReleaseInTheSameFrame) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "save", "text": "Save"}]})");
    frames(2);
    const math::Vec2 center = getBounds(*gui, "save").getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    frames();

    clearEvents();
    pointer(platform::Event::Type::MouseDown, center);
    pointer(platform::Event::Type::MouseUp, center);
    frames(2);
    EXPECT_TRUE(hasEvent("save:click"));

    clearEvents();
    touch(platform::Event::Type::TouchBegan, 3, center);
    touch(platform::Event::Type::TouchEnded, 3, center);
    frames(2);
    EXPECT_TRUE(hasEvent("save:click"));
}

// A menu takes the pointer between its rows too, so a press there never reaches the game or what lies under the menu.
TEST_F(GuiLayerTest, AMenuTakesThePointerBetweenItsRows) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "combo", "id": "mode", "width": 300, "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}], "selected": "easy"}]})");
    frames(2);
    const math::Rect2D mode = getBounds(*gui, "mode");
    click(mode.getCenter());
    frames(2);

    // The padding of the menu lies between its top edge, a gap under the combo box, and its first row.
    const math::Vec2 padding{mode.getCenter().x, mode.getBottom() + getMetric(Theme::Metric::MenuPadding) * 0.5F + 4.0F};
    pointer(platform::Event::Type::MouseMove, padding);
    frames(2);
    EXPECT_TRUE(getUi().isUsingPointer());
    click(padding);
    frames(2);
    EXPECT_FALSE(hasEvent("mode:change"));
}

// A slider claims the finger that lands on it, so a drag along a slider inside a scroll area moves the slider and never the area.
TEST_F(GuiLayerTest, ASliderClaimsItsFingerInsideAScrollArea) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "width": 500, "height": 300, "children": [{"kind": "column", "gap": 0, "children": [
        {"kind": "slider", "id": "volume", "width": 400, "min": 0, "max": 100, "value": 0},
        {"kind": "button", "id": "first", "text": "First", "height": 400},
        {"kind": "button", "id": "second", "text": "Second", "height": 400}
    ]}]}]})");
    // clang-format on
    frames(2);
    const math::Rect2D volume = getBounds(*gui, "volume");
    const math::Rect2D first = getBounds(*gui, "first");
    swipe({volume.x + 20.0F, volume.getCenter().y}, {volume.getRight() - 20.0F, volume.getCenter().y - 120.0F});
    EXPECT_EQ(getBounds(*gui, "first").y, first.y) << "The area did not scroll.";
    EXPECT_GT(findLastEvent("change").value.at("value").get<double>(), 80.0);

    const std::optional<GuiLayer::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->arena.gesture, GestureArena::Gesture::Claim);
    EXPECT_EQ(getWinnerId(*decision), "volume");
}

// Another button of the mouse that goes down and up off a slider while the first one drags it leaves the drag to the first button, and the slider lets go with it.
TEST_F(GuiLayerTest, ASliderKeepsTheDragOfTheMouseWhileAnotherButtonPresses) {
    auto gui = mount(R"({"kind": "column", "height": 400, "children": [{"kind": "slider", "id": "volume", "width": 400, "min": 0, "max": 100, "value": 0}]})");
    frames(2);
    const math::Rect2D volume = getBounds(*gui, "volume");
    const math::Vec2 off{volume.getCenter().x, volume.getBottom() + 200.0F};
    pointer(platform::Event::Type::MouseDown, volume.getCenter());
    frames();
    pointer(platform::Event::Type::MouseMove, off);
    frames();
    pointer(platform::Event::Type::MouseDown, off, input::MouseButton::Right);
    frames();
    pointer(platform::Event::Type::MouseUp, off, input::MouseButton::Right);
    frames();
    pointer(platform::Event::Type::MouseMove, {volume.getRight() + 100.0F, off.y});
    frames(2);
    EXPECT_EQ(findLastEvent("change").value.at("value").get<double>(), 100.0);

    pointer(platform::Event::Type::MouseUp, off);
    frames();
    gui->set("volume", {{"value", 25}});
    frames();
    EXPECT_EQ(gui->getProperties("volume")->at("value").get<double>(), 25.0);
}

// A screen in the area of a node inside a scroll shows and takes the pointer only where the scroll shows that area, so what lies past the scroll gets its own presses.
TEST_F(GuiLayerTest, CutsAScreenToWhatAScrollShowsOfItsArea) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [
        {"kind": "scroll", "id": "page", "height": 200, "children": [{"kind": "column", "gap": 0, "children": [{"kind": "stack", "id": "area", "height": 400}, {"kind": "spacer", "height": 400}]}]},
        {"kind": "button", "id": "after", "text": "After", "height": 100, "align": "stretch"}
    ]})");
    // clang-format on
    std::vector<std::string> log;
    const auto screen = std::make_shared<test::RecordingScreen>(getUi(), "inside", log, R"({"kind": "button", "id": "inside", "text": "Inside", "height": 400, "align": "stretch"})");
    const std::shared_ptr<NavigationStack> stack = getUi().getNavigation().createStack({.region = {.gui = gui, .node = "area"}, .root = screen});
    frames(3);

    const math::Rect2D page = getBounds(*gui, "page");
    click({page.getCenter().x, page.y + 20.0F});
    EXPECT_EQ(findLastEvent("click").id, "inside");

    click(getBounds(*gui, "after").getCenter());
    EXPECT_EQ(findLastEvent("click").id, "after");
}

// The mouse tells the nodes it reaches that it entered them and the nodes it left that it left, from the node that holds both, which hears nothing.
TEST_F(GuiLayerTest, TheMouseEntersAndLeavesNodesFromTheirCommonAncestor) {
    getUi().getComponents().add<HoverProbe>("hoverProbe");
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "hoverProbe", "id": "outer", "children": [{"kind": "row", "gap": 40, "padding": 40, "children": [
        {"kind": "hoverProbe", "id": "left", "width": 120, "height": 80},
        {"kind": "hoverProbe", "id": "right", "width": 120, "height": 80}
    ]}]}]})");
    // clang-format on
    frames(2);
    const math::Rect2D outer = getBounds(*gui, "outer");

    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "left").getCenter());
    frames();
    EXPECT_EQ(getProbe(*gui, "outer").heard, "e");
    EXPECT_EQ(getProbe(*gui, "left").heard, "e");

    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "right").getCenter());
    frames();
    EXPECT_EQ(getProbe(*gui, "outer").heard, "e");
    EXPECT_EQ(getProbe(*gui, "left").heard, "el");
    EXPECT_EQ(getProbe(*gui, "right").heard, "e");

    pointer(platform::Event::Type::MouseMove, {outer.getRight() + 200.0F, outer.getBottom() + 200.0F});
    frames();
    EXPECT_EQ(getProbe(*gui, "outer").heard, "el");
    EXPECT_EQ(getProbe(*gui, "right").heard, "el");
}

// The mouse at rest hovers what the content brings under it once it rests there, as after a scroll or a change of the GUI, and lets go of what left it at once. What passes under it hears nothing, a person who went on with the keys starts no hover, and a press keeps the hover as it is.
TEST_F(GuiLayerTest, AMouseAtRestHoversWhatComesToLieUnderIt) {
    struct Case {
        std::string name;
        std::function<void(Gui&)> act;
        std::string left;
        std::string passed;
        std::string reached;
    };
    getUi().getComponents().add<HoverProbe>("hoverProbe");
    // clang-format off
    const auto scroll = [this](Gui& gui, int offset) {
        gui.command(getUi().getContext(), "area", "scrollTo", {{"offset", offset}, {"animated", false}});
        frames();
    };
    const std::vector<Case> cases{
        {"A scroll", [&](Gui& gui) { scroll(gui, 200); }, "el", "", "e"},
        {"A scroll that passes a row", [&](Gui& gui) { scroll(gui, 100); scroll(gui, 200); }, "el", "", "e"},
        {"A change of the GUI", [&](Gui& gui) { gui.replaceChildren("rows", core::Json::parse(R"([{"kind": "hoverProbe", "id": "third", "width": 300, "height": 100}])")); }, "", "", "e"},
        {"A scroll with the keys", [&](Gui& gui) { key(input::Key::LeftShift); scroll(gui, 200); }, "el", "", ""},
        {"A scroll during a press", [&](Gui& gui) { pointer(platform::Event::Type::MouseDown, getBounds(gui, "first").getCenter()); scroll(gui, 200); }, "e", "", ""}
    };
    for (const Case& entry : cases) {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "width": 300, "height": 300, "children": [{"kind": "column", "id": "rows", "gap": 0, "children": [
            {"kind": "hoverProbe", "id": "first", "width": 300, "height": 100}, {"kind": "hoverProbe", "id": "second", "width": 300, "height": 100},
            {"kind": "hoverProbe", "id": "third", "width": 300, "height": 100}, {"kind": "spacer", "height": 900}
        ]}]}]})");
        // clang-format on
        const math::Vec2 place = getBounds(*gui, "first").getCenter();
        pointer(platform::Event::Type::MouseMove, place);
        frames(2);
        ASSERT_EQ(getProbe(*gui, "first").heard, "e") << entry.name;

        entry.act(*gui);
        frames(2);
        EXPECT_EQ(getProbe(*gui, "third").heard, "") << entry.name;
        frames(9);
        for (const auto& [id, heard] : {std::pair{"first", entry.left}, std::pair{"second", entry.passed}, std::pair{"third", entry.reached}}) {
            if (gui->find(id) != nullptr) {
                EXPECT_EQ(getProbe(*gui, id).heard, heard) << entry.name << " at " << id;
            }
        }

        const test::AllocationTracker tracker;
        frames(5);
        EXPECT_EQ(tracker.getTotal(), 0U) << entry.name;
        pointer(platform::Event::Type::MouseUp, place);
        frames(2);
        getUi().unmount(*gui);
        frames();
    }
}

} // namespace haylen::ui
