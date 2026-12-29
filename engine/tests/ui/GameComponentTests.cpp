#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"
#include "ui/Typography.hpp"
#include "ui/components/inputs/KeyCapture.hpp"

namespace haylen::ui {

class GameComponentTest : public ::testing::Test, public test::UiFixture {
  protected:
    void focus(Gui& gui, const std::string& id) {
        gui.command(getUi().getContext(), id, "focus", core::Json::object());
        frames(2);
    }

    void walkDown(int steps) {
        for (int step = 0; step < steps; ++step) {
            key(input::Key::Down);
        }
    }

    [[nodiscard]] std::size_t count(const std::string& name) const {
        const std::vector<std::string> names = getEventNames();
        return static_cast<std::size_t>(std::ranges::count_if(names, [&](const std::string& entry) { return entry.ends_with(":" + name); }));
    }
};

// The count of a slot grows with the text scale only as far as it leaves the picture of the slot in view, and a count too long for the slot draws smaller.
TEST_F(GameComponentTest, KeepsTheCountOfASlotInsideItsCorner) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "slotGrid", "id": "bag", "align": "start", "columns": 2, "slots": [{"id": "a", "count": 40}, {"id": "b", "count": 123456789}]}]})");
    // clang-format off
    const auto getSize = [&](std::string_view content) {
        const DrawListPlayer::DrawnText drawn = findDrawnText(getUi(), content);
        return drawn.family->layout(drawn.content, drawn.style)->size;
    };
    // clang-format on
    frames(2);
    const float slot = getMetric(Theme::Metric::SlotSize);
    const float still = getSize("40").y;
    EXPECT_LE(getSize("123456789").x, slot);

    getUi().setTextScale(3.0F);
    frames(3);
    EXPECT_GT(getSize("40").y, still);
    EXPECT_LE(getSize("40").y, slot * 0.4F);
    getUi().setTextScale(1.0F);
}

TEST_F(GameComponentTest, DrawsRingsAndCooldowns) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "children": [
        {"kind": "circularProgress", "id": "ring", "value": 0.25, "text": "25%", "tone": "success"},
        {"kind": "circularProgress", "id": "cooldown", "value": 0.6, "variant": "cooldown", "size": 96, "text": "3"}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_EQ(getBounds(*gui, "ring").getSize(), math::Vec2(72.0F, 72.0F));
    EXPECT_EQ(getBounds(*gui, "cooldown").getSize(), math::Vec2(96.0F, 96.0F));
    EXPECT_THROW(gui->set("ring", {{"value", 2}}), std::invalid_argument);

    // A variant that the kind does not draw takes the default ring.
    gui->set("ring", {{"variant", "bar"}});
    frames(1);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_EQ(getBounds(*gui, "ring").getSize(), math::Vec2(72.0F, 72.0F));
}

// A ring grows past its size to hold its text at a large text size of the system, so the text in its middle is never cut, and keeps its size while the text fits.
TEST_F(GameComponentTest, GrowsARingToHoldItsTextAtALargeTextSize) {
    auto gui = mount(R"({"kind": "row", "children": [{"kind": "circularProgress", "id": "level", "value": 0.5, "thickness": 6, "text": "Lv 4"}]})");
    frames(2);
    EXPECT_EQ(getBounds(*gui, "level").getSize(), math::Vec2(72.0F, 72.0F));

    getUi().setTextScale(3.0F);
    frames(2);
    const math::Vec2 grown = getBounds(*gui, "level").getSize();
    EXPECT_GT(grown.x, 72.0F);
    EXPECT_EQ(grown.x, grown.y);
}

// The heights that hold a line of text grow with it, so neither a control nor a row cuts its text at a large text size, and a node that bounds its text keeps its height.
TEST_F(GameComponentTest, GrowsControlsAndRowsWithTheirText) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "button", "id": "play", "text": "Play"},
        {"kind": "textField", "id": "name", "value": "Ana"},
        {"kind": "chip", "id": "wood", "text": "Wood"},
        {"kind": "list", "id": "list", "items": [{"id": "one", "text": "One"}]},
        {"kind": "label", "id": "line", "text": "Line"},
        {"kind": "button", "id": "bounded", "text": "Bounded", "maxTextScale": 1}
    ]})");
    // clang-format on
    frames(2);
    const float line = getBounds(*gui, "line").height;
    std::map<std::string, float> heights;
    for (const std::string id : {"play", "name", "list", "bounded"}) {
        heights[id] = getBounds(*gui, id).height;
    }

    getUi().setTextScale(3.0F);
    frames(2);
    const float grown = getBounds(*gui, "line").height - line;
    for (const std::string id : {"play", "name", "list"}) {
        EXPECT_GE(getBounds(*gui, id).height, heights[id] + grown - 1.0F) << id;
    }

    EXPECT_GT(getBounds(*gui, "wood").height, getMetric(Theme::Metric::ChipHeight));
    EXPECT_EQ(getBounds(*gui, "bounded").height, heights["bounded"]);
}

TEST_F(GameComponentTest, StepsNumbersAndOptions) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "stepper", "id": "players", "value": 2, "min": 1, "max": 4},
        {"kind": "stepper", "id": "difficulty", "items": [{"id": "easy", "text": "Easy"}, {"id": "normal", "text": "Normal"}, {"id": "hard", "text": "Hard", "enabled": false}], "selected": "normal"}
    ]})");
    // clang-format on
    const math::Rect2D players = getBounds(*gui, "players");
    click({players.getRight() - players.height * 0.5F, players.getCenter().y});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", 3.0}}));

    for (int press = 0; press < 3; ++press) {
        click({players.x + players.height * 0.5F, players.getCenter().y});
    }

    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", 1.0}}));
    EXPECT_EQ(count("change"), 3U);

    focus(*gui, "difficulty");
    key(input::Key::Left);
    key(input::Key::Left);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "easy"}}));
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "normal"}}));

    // A disabled option is skipped, and the end stops the stepper unless it wraps.
    key(input::Key::Right);
    EXPECT_EQ(count("change"), 5U);
    const math::Rect2D difficulty = getBounds(*gui, "difficulty");
    click(difficulty.getCenter());
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "easy"}}));
    EXPECT_THROW(gui->set("players", {{"step", 0}}), std::invalid_argument);
}

TEST_F(GameComponentTest, PicksSegments) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "segmentedControl", "id": "view", "width": 600, "items": [
        {"id": "list", "text": "List"}, {"id": "grid", "text": "Grid"}, {"id": "map", "text": "Map", "enabled": false}, {"id": "stats", "text": "Stats"}
    ], "selected": "list"}]})");
    // clang-format on
    const math::Rect2D view = getBounds(*gui, "view");
    click({view.x + view.width * 0.375F, view.getCenter().y});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "grid"}}));
    click({view.x + view.width * 0.625F, view.getCenter().y});
    EXPECT_EQ(count("change"), 1U);

    focus(*gui, "view");
    key(input::Key::Right);
    key(input::Key::Right);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "stats"}}));
    key(input::Key::Right);
    EXPECT_EQ(count("change"), 2U);
    button(input::GamepadButton::South);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "list"}}));

    // Without a selection, accept reaches the last segment too.
    gui->set("view", {{"items", core::Json::parse(R"([{"id": "list", "text": "List", "enabled": false}, {"id": "grid", "text": "Grid"}])")}, {"selected", ""}});
    frames();
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "grid"}}));
}

TEST_F(GameComponentTest, DragsAndStepsBothEndsOfARange) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "rangeSlider", "id": "price", "width": 420, "min": 0, "max": 100, "low": 20, "high": 80, "step": 10}]})");
    const math::Rect2D price = getBounds(*gui, "price");
    const float knob = getMetric(Theme::Metric::SliderKnobSize);
    const auto at = [&](float amount) { return math::Vec2{price.x + knob * 0.5F + (price.width - knob) * amount, price.getCenter().y}; };
    drag(at(0.8F), at(0.5F));
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"low", 20.0}, {"high", 50.0}}));

    // The knob the pointer moved stays active for the keyboard, and accept switches to the other one.
    focus(*gui, "price");
    key(input::Key::Right);
    key(input::Key::Right);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"low", 20.0}, {"high", 60.0}}));
    key(input::Key::Enter);
    key(input::Key::Left);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"low", 10.0}, {"high", 60.0}}));
    EXPECT_THROW(gui->set("price", {{"low", 90}, {"high", 80}}), std::invalid_argument);
    EXPECT_THROW(gui->set("price", {{"max", 1e300}}), std::invalid_argument);

    // An end set past the other end where the player left it takes that end along.
    gui->set("price", {{"low", 70}});
    key(input::Key::Enter);
    key(input::Key::Right);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"low", 70.0}, {"high", 80.0}}));
}

// The arrows of a stepper draw as chevrons of two strokes with round ends, whose arms lean apart from their tip.
TEST_F(GameComponentTest, DrawsTheArrowsOfAStepperAsChevrons) {
    mount(R"({"kind": "column", "children": [{"kind": "stepper", "value": 2, "min": 1, "max": 4}]})");
    frames(2);
    const math::Color muted = getUi().getTheme().getColor(Theme::Color::TextMuted);
    std::vector<graphics2d::Shape2D> arms;
    const DrawListPlayer::Drawn painted = inspect(getUi());
    for (const graphics2d::Shape2D& shape : painted.shapes) {
        if (shape.color == muted) {
            arms.push_back(shape);
        }
    }

    ASSERT_EQ(arms.size(), 4U);

    for (const graphics2d::Shape2D& arm : arms) {
        EXPECT_FLOAT_EQ(arm.radii[0], arm.bounds.height * 0.5F);
        EXPECT_GT(arm.bounds.width, arm.bounds.height * 2.0F);
    }

    EXPECT_NEAR(arms[0].rotation + arms[1].rotation, 0.0F, 1e-4F);
    EXPECT_NEAR(arms[2].rotation + arms[3].rotation, 0.0F, 1e-4F);
}

// A range that shows its ends leaves at least the value width of the theme for them, so its track lines up with the track of a slider above it.
TEST_F(GameComponentTest, LinesUpTheTrackOfARangeWithTheTrackOfASlider) {
    // clang-format off
    mount(R"({"kind": "column", "style": {"metrics": {"sliderValueWidth": 240}}, "children": [
        {"kind": "slider", "width": 400, "min": 0, "max": 10, "value": 5, "showValue": true},
        {"kind": "rangeSlider", "width": 400, "min": 0, "max": 10, "low": 2, "high": 8, "showValue": true}
    ]})");
    // clang-format on
    frames(2);
    const math::Color groove = getUi().getTheme().getColor(Theme::Color::BorderStrong);
    std::vector<math::Rect2D> tracks;
    const DrawListPlayer::Drawn painted = inspect(getUi());
    for (const graphics2d::Shape2D& shape : painted.shapes) {
        if (shape.color == groove && shape.bounds.height == getMetric(Theme::Metric::SliderTrackHeight)) {
            tracks.push_back(shape.bounds);
        }
    }

    ASSERT_EQ(tracks.size(), 2U);
    EXPECT_FLOAT_EQ(tracks[0].x, tracks[1].x);
    EXPECT_FLOAT_EQ(tracks[0].width, tracks[1].width);
}

TEST_F(GameComponentTest, MovesClosesAndCancelsWindows) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "label", "id": "title", "text": "Game"},
        {"kind": "button", "id": "menu", "text": "Menu"},
        {"kind": "window", "id": "bag", "title": "Bag", "x": 200, "y": 100, "width": 500, "closable": true, "children": [{"kind": "button", "id": "use", "text": "Use"}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "title").getMin(), math::Vec2(0.0F, 0.0F));
    const math::Rect2D use = getBounds(*gui, "use");
    EXPECT_GE(use.x, 200.0F);
    EXPECT_GE(use.y, 100.0F + getMetric(Theme::Metric::WindowTitleHeight));
    click(use.getCenter());
    EXPECT_EQ(getLastEvent().id + ":" + getLastEvent().name, "use:click");
    EXPECT_TRUE(getUi().isUsingPointer());

    drag({300.0F, 120.0F}, {500.0F, 320.0F});
    EXPECT_EQ(findLastEvent("reposition").value, (core::Json{{"x", 400.0F}, {"y", 300.0F}}));
    frames();
    EXPECT_EQ(getBounds(*gui, "use").getMin(), use.getMin() + math::Vec2(200.0F, 200.0F));

    // Moves reach the window from the rest of the GUI, and closing the window gives the focus back.
    focus(*gui, "menu");
    key(input::Key::Down);
    key(input::Key::Down);
    EXPECT_TRUE(isFocused(*gui, "use"));
    key(input::Key::Escape);
    frames();
    EXPECT_EQ(findLastEvent("close").id, "bag");
    EXPECT_TRUE(isFocused(*gui, "menu"));
    gui->set("bag", {{"open", true}});
    frames(2);
    const float header = getMetric(Theme::Metric::WindowTitleHeight);
    click({400.0F + 500.0F - header * 0.5F, 300.0F + header * 0.5F});
    EXPECT_EQ(count("close"), 2U);
}

TEST_F(GameComponentTest, MovesAWindowAlongOneAxis) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "window", "id": "map", "title": "Map", "width": 400, "height": 300}]})");
    frames();
    const math::Rect2D centered = getBounds(*gui, "map");
    gui->set("map", {{"x", 40}});
    frames();
    EXPECT_EQ(getBounds(*gui, "map").getMin(), math::Vec2(40.0F, centered.y));
    gui->set("map", {{"y", 60}});
    frames();
    EXPECT_EQ(getBounds(*gui, "map").getMin(), math::Vec2(40.0F, 60.0F));
}

// A window that nobody placed opens in the middle of the screen, grows down from there and goes back to the middle once the screen changes, while a window that a small screen pushed in goes back to its place.
TEST_F(GameComponentTest, KeepsWindowsInTheirPlacesWhileTheScreenChanges) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "window", "id": "map", "title": "Map", "width": 400, "height": 300}, {"kind": "window", "id": "bag", "title": "Bag", "x": 1500, "y": 100, "width": 400, "height": 300}]})");
    frames();
    const math::Rect2D map = getBounds(*gui, "map");
    const math::Rect2D bag = getBounds(*gui, "bag");
    gui->set("map", {{"height", 500}});
    frames();
    EXPECT_EQ(getBounds(*gui, "map").getMin(), map.getMin());

    const math::Vec2 before = getUi().getBackend().getDisplayRect().getSize();
    getUi().setScaling({.mode = Scaling::Mode::Design, .factor = 1.5F});
    frames(2);
    const math::Rect2D display = getUi().getBackend().getDisplayRect();
    ASSERT_LT(display.width, before.x);
    EXPECT_NEAR(getBounds(*gui, "map").getCenter().x, display.getCenter().x, 1.0F);
    EXPECT_NEAR(getBounds(*gui, "map").getCenter().y, display.getCenter().y, 1.0F);
    EXPECT_LE(getBounds(*gui, "bag").getRight(), display.getRight());

    getUi().setScaling({});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "bag"), bag);
}

TEST_F(GameComponentTest, OpensContextMenusWithEveryDevice) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "contextMenu", "id": "menu", "items": [{"id": "rename", "text": "Rename"}, {"id": "delete", "text": "Delete"}], "children": [{"kind": "button", "id": "file", "text": "Save file", "width": 400}]}
    ]})");
    // clang-format on
    const math::Vec2 file = getBounds(*gui, "file").getCenter();
    const float padding = getMetric(Theme::Metric::PanelPadding);
    const float row = getMetric(Theme::Metric::ListRowHeight) * 0.75F;
    pointer(platform::Event::Type::MouseMove, file);
    frames();
    pointer(platform::Event::Type::MouseDown, file, input::MouseButton::Right);
    frames();
    pointer(platform::Event::Type::MouseUp, file, input::MouseButton::Right);
    frames(2);
    click({file.x + padding + 20.0F, file.y + padding + row * 0.5F});
    EXPECT_EQ(findLastEvent("select").value.at("item"), "rename");

    focus(*gui, "file");
    key(input::Key::Menu);
    frames();
    key(input::Key::Down);
    key(input::Key::Down);
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(findLastEvent("select").value.at("item"), "delete");

    // A long press opens the menu, and the button under the finger does not take it as a tap.
    clearEvents();
    touch(platform::Event::Type::TouchBegan, 1, file);
    frames(40);
    EXPECT_TRUE(getEngine().isBackCaptured());
    touch(platform::Event::Type::TouchEnded, 1, file);
    frames(2);
    EXPECT_EQ(count("click"), 0U);
}

// A right click opens only the innermost menu around the pointer, and one beside it opens the menu around both.
TEST_F(GameComponentTest, OpensTheInnermostOfContextMenusInsideEachOther) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "contextMenu", "id": "board", "items": [{"id": "paste", "text": "Paste"}], "children": [{"kind": "column", "children": [
            {"kind": "contextMenu", "id": "menu", "items": [{"id": "rename", "text": "Rename"}], "children": [{"kind": "button", "id": "file", "text": "Save file", "width": 400}]},
            {"kind": "label", "id": "empty", "text": "Empty", "width": 400, "height": 80}
        ]}]}
    ]})");
    // clang-format on
    const math::Vec2 corner{getMetric(Theme::Metric::PanelPadding) + 20.0F, getMetric(Theme::Metric::PanelPadding) + getMetric(Theme::Metric::ListRowHeight) * 0.375F};
    for (const auto& [id, item] : {std::pair{"file", "rename"}, std::pair{"empty", "paste"}}) {
        const math::Vec2 place = getBounds(*gui, id).getCenter();
        pointer(platform::Event::Type::MouseMove, place);
        frames();
        pointer(platform::Event::Type::MouseDown, place, input::MouseButton::Right);
        frames();
        pointer(platform::Event::Type::MouseUp, place, input::MouseButton::Right);
        frames(2);
        EXPECT_EQ(getUi().getContext().getFocus().getOverlays().getEntries().size(), 1U);
        click(place + corner);
        EXPECT_EQ(findLastEvent("select").value.at("item"), item);
        frames(getTransitionFrames());
    }
}

// The menu that a long press opens hangs past the bottom of the area that scrolls around its control, and its rows there still take a tap, since the clip of the area cuts only the window of the GUI.
TEST_F(GameComponentTest, TapsTheRowsOfAMenuThatHangPastItsScrollArea) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "scroll", "id": "area", "width": 500, "height": 200, "children": [{"kind": "column", "children": [
        {"kind": "spacer", "height": 140},
        {"kind": "contextMenu", "id": "menu", "items": [{"id": "rename", "text": "Rename"}, {"id": "delete", "text": "Delete"}], "children": [{"kind": "button", "id": "file", "text": "Save file", "width": 400}]}
    ]}]}]})");
    // clang-format on
    const math::Vec2 file = getBounds(*gui, "file").getCenter();
    const float padding = getMetric(Theme::Metric::PanelPadding);
    const float row = getMetric(Theme::Metric::ListRowHeight) * 0.75F;
    const math::Vec2 deleteRow{file.x + padding + 20.0F, file.y + padding + row * 1.5F};
    ASSERT_GT(deleteRow.y, getBounds(*gui, "area").getBottom());

    touch(platform::Event::Type::TouchBegan, 1, file);
    frames(40);
    touch(platform::Event::Type::TouchEnded, 1, file);
    frames(2);
    touch(platform::Event::Type::TouchBegan, 1, deleteRow);
    touch(platform::Event::Type::TouchEnded, 1, deleteRow);
    frames(2);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "delete");
}

TEST_F(GameComponentTest, OpensAccordionSections) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "accordion", "id": "faq", "width": 600, "items": [{"id": "a", "text": "First"}, {"id": "b", "text": "Second"}], "children": [{"kind": "label", "id": "one", "text": "Answer one"}, {"kind": "label", "id": "two", "text": "Answer two"}]}]})");
    const float header = getMetric(Theme::Metric::ControlHeight);
    const math::Rect2D faq = getBounds(*gui, "faq");
    EXPECT_EQ(faq.height, header * 2.0F);
    click({faq.x + 100.0F, faq.y + header * 0.5F});
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "a"}, {"expanded", true}}));
    frames();
    const math::Rect2D one = getBounds(*gui, "one");
    EXPECT_GT(one.y, faq.y + header);

    click({faq.x + 100.0F, one.getBottom() + getMetric(Theme::Metric::ItemSpacing) + header * 0.5F});
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "b"}, {"expanded", true}}));
    frames();
    EXPECT_EQ(getBounds(*gui, "faq").height, header * 2.0F + getBounds(*gui, "two").height + getMetric(Theme::Metric::ItemSpacing) * 2.0F);

    focus(*gui, "faq");
    key(input::Key::Down);
    key(input::Key::Down);
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "b"}, {"expanded", false}}));

    // Opening the second section closed the first one, which reported it.
    EXPECT_EQ(count("toggle"), 4U);
}

// The keyboard focus of an accordion goes to the first item that can open, so a disabled first item never swallows the keys.
TEST_F(GameComponentTest, FocusesTheFirstAccordionItemThatCanOpen) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "accordion", "id": "faq", "width": 600, "items": [{"id": "a", "text": "First", "enabled": false}, {"id": "b", "text": "Second"}], "children": [{"kind": "label", "text": "Answer one"}, {"kind": "label", "text": "Answer two"}]}]})");
    focus(*gui, "faq");
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("toggle").value, (core::Json{{"item", "b"}, {"expanded", true}}));
}

TEST_F(GameComponentTest, TurnsCarouselPages) {
    auto gui = mount(R"({"kind": "carousel", "id": "pages", "width": 800, "height": 400, "children": [{"kind": "label", "id": "p1", "text": "One"}, {"kind": "label", "id": "p2", "text": "Two"}, {"kind": "label", "id": "p3", "text": "Three"}]})");
    const math::Rect2D pages = getBounds(*gui, "pages");
    const float indicators = getMetric(Theme::Metric::PageIndicatorSize) * 3.0F;
    const float radius = getMetric(Theme::Metric::ControlHeight) * 0.4F;
    const float middle = pages.y + (pages.height - indicators) * 0.5F;
    click({pages.getRight() - getMetric(Theme::Metric::ItemSpacing) - radius, middle});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"page", 2}}));
    frames(60);
    EXPECT_NEAR(getBounds(*gui, "p2").x, pages.x, 1.0F);

    drag({pages.x + 600.0F, middle + 100.0F}, {pages.x + 200.0F, middle + 100.0F});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"page", 3}}));

    focus(*gui, "pages");
    key(input::Key::Left);
    key(input::Key::Left);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"page", 2}}));

    gui->set("pages", {{"interval", 0.25}, {"loop", true}, {"page", 3}});
    frames(20);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"page", 1}}));
}

// A quick flick turns a page that it barely moved, and one back the way it came leaves the page.
TEST_F(GameComponentTest, TurnsACarouselWithAFlick) {
    auto gui = mount(R"({"kind": "carousel", "id": "pages", "width": 800, "height": 400, "children": [{"kind": "label", "text": "One"}, {"kind": "label", "text": "Two"}, {"kind": "label", "text": "Three"}]})");
    const math::Vec2 start = getBounds(*gui, "pages").getCenter();
    // clang-format off
    const auto flick = [&](std::initializer_list<float> places) {
        using Type = platform::Event::Type;
        touch(Type::TouchBegan, 1, start);
        frames();
        float last = 0.0F;
        for (const float place : places) {
            last = place;
            touch(Type::TouchMoved, 1, start + math::Vec2{place, 0.0F});
            frames();
        }

        touch(Type::TouchEnded, 1, start + math::Vec2{last, 0.0F});
        frames(60);
    };
    // clang-format on
    flick({-25.0F, -50.0F, -75.0F, -100.0F});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"page", 2}}));

    clearEvents();
    flick({-60.0F, -120.0F, -180.0F, -240.0F, -210.0F, -170.0F, -130.0F, -90.0F});
    EXPECT_EQ(countEvents("pages:change"), 0U);
}

// The first page of a carousel that loops slides in after the last one, as the app that turns the page by a timer sets it.
TEST_F(GameComponentTest, SlidesACarouselAroundItsEnd) {
    auto gui = mount(R"({"kind": "carousel", "id": "pages", "width": 800, "height": 400, "page": 4, "loop": true, "children": [{"kind": "label", "id": "p1", "text": "One"}, {"kind": "label", "id": "p2", "text": "Two"}, {"kind": "label", "id": "p3", "text": "Three"}, {"kind": "label", "id": "p4", "text": "Four"}]})");
    frames(60);
    const float rest = getBounds(*gui, "p4").x;
    gui->set("pages", {{"page", 1}});
    frames(4);
    EXPECT_LT(getBounds(*gui, "p4").x, rest);
    EXPECT_GT(getBounds(*gui, "p1").x, rest);
    EXPECT_FALSE(getComponent(*gui, "p2").getDrawnFrame() == getUi().getContext().getFrame());
    frames(60);
    EXPECT_NEAR(getBounds(*gui, "p1").x, rest, 1.0F);
}

// The dot of the page that shows lights up, the first one on the first page.
TEST_F(GameComponentTest, LightsTheDotOfTheShownPage) {
    auto gui = mount(R"({"kind": "carousel", "id": "pages", "width": 800, "height": 400, "children": [{"kind": "label", "text": "One"}, {"kind": "label", "text": "Two"}, {"kind": "label", "text": "Three"}]})");
    const float size = getMetric(Theme::Metric::PageIndicatorSize);
    const math::Color accent = getUi().getTheme().getColor(Theme::Color::Accent);
    // clang-format off
    const auto litDot = [&]() -> std::optional<std::size_t> {
        std::vector<std::pair<float, bool>> dots;
        const DrawListPlayer::Drawn painted = inspect(getUi());
        for (const graphics2d::Shape2D& shape : painted.shapes) {
            if (shape.bounds.width == size && shape.bounds.height == size) {
                dots.emplace_back(shape.bounds.x, shape.color == accent);
            }
        }

        std::ranges::sort(dots);
        const auto lit = std::ranges::find_if(dots, [](const auto& dot) { return dot.second; });
        if (dots.size() != 3 || lit == dots.end()) {
            return std::nullopt;
        }

        return static_cast<std::size_t>(lit - dots.begin());
    };
    // clang-format on
    frames(2);
    EXPECT_EQ(litDot(), 0U);
    gui->set("pages", {{"page", 3}});
    frames(2);
    EXPECT_EQ(litDot(), 2U);
}

TEST_F(GameComponentTest, DragsAndCarriesItemsBetweenSlotsAndLists) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "slotGrid", "id": "bag", "align": "start", "columns": 3, "slots": [{"id": "s1", "count": 3}, {"id": "s2"}, {"id": "s3", "enabled": false}]},
        {"kind": "list", "id": "chest", "draggable": true, "items": [{"id": "gold", "text": "Gold"}]}
    ]})");
    // clang-format on
    const float size = getMetric(Theme::Metric::SlotSize);
    const float gap = getMetric(Theme::Metric::ItemSpacing) * 0.5F;
    const math::Rect2D bag = getBounds(*gui, "bag");
    const math::Vec2 first{bag.x + size * 0.5F, bag.y + size * 0.5F};
    const math::Vec2 second = first + math::Vec2{size + gap, 0.0F};
    EXPECT_EQ(bag.getSize(), math::Vec2(size * 3.0F + gap * 2.0F, size));

    click(first);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "s1");
    drag(first, second);
    EXPECT_EQ(findLastEvent("dragStart").value, (core::Json{{"item", "s1"}}));
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"item", "s2"}, {"source", "bag"}, {"sourceItem", "s1"}}));
    drag(getBounds(*gui, "chest").getCenter(), second);
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"item", "s2"}, {"source", "chest"}, {"sourceItem", "gold"}}));

    // The keyboard carries the selected slot to the next one, and cancel puts a carried item back without reaching the GUI.
    focus(*gui, "bag");
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());
    key(input::Key::Right);
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"item", "s2"}, {"source", "bag"}, {"sourceItem", "s1"}}));
    EXPECT_FALSE(getUi().getDrag().isCarried());
    key(input::Key::Enter);
    key(input::Key::Escape);
    frames();
    EXPECT_FALSE(getUi().getDrag().isCarried());
    EXPECT_EQ(count("cancel"), 0U);

    // An item that the app takes out of the grid while the keyboard carries it drops nowhere.
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());
    gui->set("bag", {{"slots", {{{"id", "s1"}}, {{"id", "s4"}}}}});
    frames(2);
    EXPECT_FALSE(getUi().getDrag().isCarried());

    // An item carried from a node that stops drawing goes back.
    focus(*gui, "bag");
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());
    gui->set("bag", {{"visible", false}});
    frames(2);
    EXPECT_FALSE(getUi().getDrag().isCarried());
}

// A draggable list takes a drop everywhere inside its bounds, and a drop beside its rows names none, which is the end of the list.
TEST_F(GameComponentTest, DropsAtTheEndOfAList) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "gap": 20, "children": [
        {"kind": "slotGrid", "id": "bag", "align": "start", "columns": 2, "slots": [{"id": "s1", "count": 3}, {"id": "s2"}]},
        {"kind": "list", "id": "empty", "draggable": true},
        {"kind": "list", "id": "chest", "height": 200, "draggable": true, "items": [{"id": "gold", "text": "Gold"}]}
    ]})");
    // clang-format on
    const float size = getMetric(Theme::Metric::SlotSize);
    const float row = getMetric(Theme::Metric::ListRowHeight);
    const math::Rect2D bag = getBounds(*gui, "bag");
    const math::Vec2 slot{bag.x + size * 0.5F, bag.y + size * 0.5F};
    const math::Rect2D empty = getBounds(*gui, "empty");
    ASSERT_EQ(empty.height, row);

    drag(slot, empty.getCenter());
    ASSERT_EQ(count("drop"), 1U);
    EXPECT_EQ(findLastEvent("drop").id, "empty");
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"source", "bag"}, {"sourceItem", "s1"}}));

    const math::Rect2D chest = getBounds(*gui, "chest");
    drag(slot, {chest.getCenter().x, chest.getBottom() - row * 0.5F});
    ASSERT_EQ(count("drop"), 2U);
    EXPECT_EQ(findLastEvent("drop").id, "chest");
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"source", "bag"}, {"sourceItem", "s1"}}));
}

// The focus reaches the free room under the last row of a list only while it carries an item that the list takes, and goes to the new row once the drop there brought it. A list as tall as its rows has no room to stop on.
TEST_F(GameComponentTest, CarriesAnItemToTheEndOfAList) {
    struct Case {
        std::string_view name;
        std::string_view properties;
        int rows = 0;
        bool stops = true;
    };

    const std::array<Case, 3> cases{{
        {.name = "without rows", .properties = "{}"},
        {.name = "with room under its row", .properties = R"({"height": 200, "items": [{"id": "gold", "text": "Gold"}]})", .rows = 1},
        {.name = "as tall as its row", .properties = R"({"items": [{"id": "gold", "text": "Gold"}]})", .rows = 1, .stops = false},
    }};

    for (const Case& each : cases) {
        SCOPED_TRACE(each.name);
        // clang-format off
        auto gui = mount(R"({"kind": "column", "padding": 20, "gap": 20, "children": [
            {"kind": "slotGrid", "id": "bag", "align": "start", "columns": 1, "slots": [{"id": "s1", "count": 3}]},
            {"kind": "list", "id": "chest", "draggable": true},
            {"kind": "button", "id": "done", "text": "Done"}
        ]})");
        const core::Json properties = core::Json::parse(each.properties);
        gui->set("chest", properties);
        frames(2);
        clearEvents();

        // The app gives the list the row while it hears the drop.
        const core::Connection filled = getUi().events.connect([&gui, &properties](Gui&, const NodeEvent& event) {
            if (event.getName() == "drop") {
                core::Json items = properties.value("items", core::Json::array());
                items.push_back(core::Json{{"id", "gem"}, {"text", "Gem"}});
                gui->set("chest", {{"items", items}});
            }
        });
        // clang-format on

        // The first press of a player who could not see the ring only shows it, so a direction that leads nowhere shows it before the walk.
        focus(*gui, "bag");
        key(input::Key::Up);
        walkDown(each.rows + 1);
        EXPECT_TRUE(isFocused(*gui, "done"));

        focus(*gui, "bag");
        key(input::Key::Enter);
        ASSERT_TRUE(getUi().getDrag().isCarried());
        walkDown(each.rows + 1);
        if (!each.stops) {
            EXPECT_TRUE(isFocused(*gui, "done"));
            getUi().getDrag().cancel();
            getUi().unmount(*gui);
            continue;
        }

        key(input::Key::Enter);
        ASSERT_EQ(count("drop"), 1U);
        EXPECT_EQ(findLastEvent("drop").id, "chest");
        EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"source", "bag"}, {"sourceItem", "s1"}}));
        EXPECT_FALSE(getUi().getDrag().isCarried());
        key(input::Key::Enter);
        EXPECT_EQ(findLastEvent("select").value.at("item"), "gem");
        getUi().unmount(*gui);
    }
}

// The pointer and the keyboard move a node onto a node that accepts its type, while a payload of another type drops nowhere and stays carried until cancel puts it back.
TEST_F(GameComponentTest, DropsNodesOnTargetsThatAcceptTheirType) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "gap": 20, "children": [
        {"kind": "column", "id": "apple", "width": 80, "height": 80, "draggable": true, "dragType": "fruit"},
        {"kind": "column", "id": "stone", "width": 80, "height": 80, "draggable": true, "dragType": "rock"},
        {"kind": "column", "id": "basket", "width": 200, "height": 120, "accepts": ["fruit"]}
    ]})");
    // clang-format on
    for (const Component::Notice notice : {Component::Notice::DragEnter, Component::Notice::DragLeave, Component::Notice::Drop}) {
        gui->listen("basket", notice, true);
    }

    const math::Vec2 basket = getBounds(*gui, "basket").getCenter();
    drag(getBounds(*gui, "apple").getCenter(), basket);
    EXPECT_EQ(findLastEvent("dragEnter").value, (core::Json{{"type", "fruit"}, {"source", "apple"}, {"sourceItem", "apple"}}));
    ASSERT_EQ(count("drop"), 1U);
    EXPECT_EQ(findLastEvent("drop").value.at("sourceItem"), "apple");
    EXPECT_EQ(count("dragLeave"), 0U);
    EXPECT_FALSE(getUi().getDrag().isActive());

    // A rock never drops in the basket of fruit.
    drag(getBounds(*gui, "stone").getCenter(), basket);
    EXPECT_EQ(count("drop"), 1U);
    EXPECT_FALSE(getUi().getDrag().isActive());

    // Accept picks the focused node up and drops it on the target that the focus moves to.
    focus(*gui, "apple");
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());
    focus(*gui, "basket");
    key(input::Key::Enter);
    EXPECT_EQ(count("drop"), 2U);
    EXPECT_FALSE(getUi().getDrag().isActive());

    // A carried rock stays carried on the basket, and cancel puts it back without reaching the GUI.
    focus(*gui, "stone");
    key(input::Key::Enter);
    focus(*gui, "basket");
    key(input::Key::Enter);
    EXPECT_EQ(count("drop"), 2U);
    EXPECT_TRUE(getUi().getDrag().isCarried());
    key(input::Key::Escape);
    EXPECT_FALSE(getUi().getDrag().isActive());
    EXPECT_EQ(count("cancel"), 0U);
}

// A drag that the pointer holds still draws its frames without allocating.
TEST_F(GameComponentTest, HoldsADragWithoutAllocating) {
    // clang-format off
    const auto measure = [this] {
        frames(5);
        const test::AllocationTracker tracker;
        frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "slotGrid", "id": "bag-of-the-player-with-a-long-name", "align": "start", "columns": 3, "slots": [{"id": "slot-with-a-long-name", "count": 3}, {"id": "s2"}]}]})");
    const std::size_t idle = measure();
    const float size = getMetric(Theme::Metric::SlotSize);
    const math::Rect2D bag = getBounds(*gui, "bag-of-the-player-with-a-long-name");
    const math::Vec2 first{bag.x + size * 0.5F, bag.y + size * 0.5F};
    pointer(platform::Event::Type::MouseMove, first);
    frames();
    pointer(platform::Event::Type::MouseDown, first);
    frames();
    for (int step = 1; step <= 4; ++step) {
        pointer(platform::Event::Type::MouseMove, first + math::Vec2{size * 0.25F, size * 0.5F} * static_cast<float>(step));
        frames();
    }

    ASSERT_EQ(findLastEvent("dragStart").value, (core::Json{{"item", "slot-with-a-long-name"}}));
    EXPECT_EQ(measure(), idle);
}

TEST_F(GameComponentTest, ChoosesTheRowsOfADraggableListBeforeCarryingThem) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "list", "id": "queue", "draggable": true, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}, {"id": "c", "text": "C"}]}]})");
    focus(*gui, "queue");
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "a");
    EXPECT_FALSE(getUi().getDrag().isCarried());

    // Accept on the chosen row picks it up, and accept on another row drops it there.
    key(input::Key::Enter);
    ASSERT_TRUE(getUi().getDrag().isCarried());
    EXPECT_EQ(findLastEvent("dragStart").value, (core::Json{{"item", "a"}}));
    key(input::Key::Down);
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("drop").value, (core::Json{{"item", "b"}, {"source", "queue"}, {"sourceItem", "a"}}));
    EXPECT_EQ(count("select"), 1U);
}

TEST_F(GameComponentTest, DrawsAndRegistersOnlyTheRowsOfAListInView) {
    // clang-format off
    const auto countRows = [this](int rows) {
        core::Json items = core::Json::array();
        for (int index = 0; index < rows; ++index) {
            items.push_back({{"id", "i" + std::to_string(index)}, {"text", "Row " + std::to_string(index)}});
        }

        auto gui = mount(core::Json{{"kind", "scroll"}, {"id", "box"}, {"height", 300}, {"align", "start"}, {"children", {{{"kind", "list"}, {"id", "list"}, {"draggable", true}, {"items", items}}}}}.dump());
        frames(2);
        const std::pair<std::size_t, std::size_t> counts{getUi().getFocus().getTargetCount(), inspect(getUi()).texts.size()};
        getUi().unmount(*gui);
        return counts;
    };
    // clang-format on
    const auto [targets, texts] = countRows(20);
    EXPECT_GT(targets, 0U);
    EXPECT_GT(texts, 0U);
    EXPECT_LT(texts, 20U);
    EXPECT_EQ(countRows(2000), (std::pair{targets, texts}));

    // The focus walks past the rows in view, which come into view as it reaches them.
    core::Json items = core::Json::array();
    for (int index = 0; index < 2000; ++index) {
        items.push_back({{"id", "i" + std::to_string(index)}, {"text", "Row " + std::to_string(index)}});
    }

    auto gui = mount(core::Json{{"kind", "scroll"}, {"height", 300}, {"align", "start"}, {"children", {{{"kind", "list"}, {"id", "list"}, {"items", items}}}}}.dump());
    focus(*gui, "list");
    key(input::Key::Down);
    key(input::Key::Enter);
    const int start = std::stoi(findLastEvent("select").value.at("item").get<std::string>().substr(1));

    for (int step = 0; step < 30; ++step) {
        key(input::Key::Down);
    }

    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "i" + std::to_string(start + 30));
}

// A click that a listening capture takes as its binding presses nothing under it, and the capture starts listening again only at the next click.
TEST_F(GameComponentTest, HoldsThePointerWhileItListens) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "gap": 20, "children": [{"kind": "keyCapture", "id": "fire", "value": "key:space"}, {"kind": "button", "id": "other", "text": "Other"}]})");
    click(getBounds(*gui, "fire").getCenter());
    clearEvents();

    click(getBounds(*gui, "other").getCenter());
    frames();
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"fire:change"}));
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "mouse:left"}}));

    clearEvents();
    key(input::Key::W);
    EXPECT_TRUE(getEventNames().empty());
}

TEST_F(GameComponentTest, CapturesBindingsForRemapping) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "keyCapture", "id": "jump", "value": "key:space"}]})");
    click(getBounds(*gui, "jump").getCenter());
    key(input::Key::W);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "key:w"}}));

    focus(*gui, "jump");
    key(input::Key::Enter);
    button(input::GamepadButton::South);
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "button:south"}}));

    click(getBounds(*gui, "jump").getCenter());
    key(input::Key::Escape);
    frames();
    EXPECT_EQ(getLastEvent().name, "cancel");

    gui->set("jump", {{"sources", core::Json::array({"button", "axis"})}});
    click(getBounds(*gui, "jump").getCenter());
    key(input::Key::A);
    stick({0.9F, 0.0F});
    stick({});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "axis:leftX+"}}));
    EXPECT_THROW(gui->set("jump", {{"value", "key:nothing"}}), std::invalid_argument);
    EXPECT_EQ(KeyCapture::describeBinding("key:leftShift", platform::GamepadLabels::Unknown), "Left shift");
    EXPECT_EQ(KeyCapture::describeBinding("axis:leftX+", platform::GamepadLabels::Unknown), "Left X +");
    EXPECT_EQ(KeyCapture::describeBinding("key:keypad0", platform::GamepadLabels::Unknown), "Keypad 0");
    EXPECT_EQ(KeyCapture::describeBinding("key:digit1", platform::GamepadLabels::Unknown), "1");
    EXPECT_EQ(KeyCapture::describeBinding("key:f12", platform::GamepadLabels::Unknown), "F12");
    EXPECT_EQ(KeyCapture::describeBinding("mouse:right", platform::GamepadLabels::Unknown), "Mouse right");
    EXPECT_EQ(KeyCapture::describeBinding("button:south", platform::GamepadLabels::Unknown), "Button south");
    EXPECT_EQ(KeyCapture::describeBinding("button:dpadUp", platform::GamepadLabels::Unknown), "D-pad up");
    EXPECT_EQ(KeyCapture::describeBinding("button:south", platform::GamepadLabels::Letters), "Button A");
    EXPECT_EQ(KeyCapture::describeBinding("button:west", platform::GamepadLabels::SwappedLetters), "Button Y");
    EXPECT_EQ(KeyCapture::describeBinding("button:east", platform::GamepadLabels::Shapes), "Button circle");
    EXPECT_EQ(KeyCapture::describeBinding("button:start", platform::GamepadLabels::Letters), "Button start");
}

// A scroll that brings a node into view moves the page around it only as far as the node needs once both rest, at once or with a motion, so a row that shows inside its list never moves a page that shows the list.
TEST_F(GameComponentTest, KeepsThePageStillWhileAListInsideItScrollsToARow) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "height": 800, "children": [{"kind": "column", "id": "content", "gap": 0, "children": [
        {"kind": "spacer", "height": 300},
        {"kind": "scroll", "id": "list", "height": 400, "children": [{"kind": "column", "gap": 0, "children": [{"kind": "spacer", "id": "first", "height": 50}, {"kind": "spacer", "height": 1900}, {"kind": "spacer", "id": "last", "height": 50}]}]},
        {"kind": "spacer", "height": 900}
    ]}]})");
    // clang-format on
    frames(2);
    const float rest = getBounds(*gui, "content").y;
    for (const bool animated : {true, false}) {
        for (const std::string row : {"last", "first"}) {
            gui->command(getUi().getContext(), "list", "scrollTo", {{"node", row}, {"animated", animated}});
            frames(120);
            EXPECT_NEAR(getBounds(*gui, "content").y, rest, 1.0F) << row;
            EXPECT_GE(getBounds(*gui, row).y, getBounds(*gui, "list").y - 1.0F) << row;
            EXPECT_LE(getBounds(*gui, row).getBottom(), getBounds(*gui, "list").getBottom() + 1.0F) << row;
        }
    }
}

// The content of a scroll lands on the start of an item, with an item in the center or on a whole view, as its snapping asks, once a finger that rested lets go.
TEST_F(GameComponentTest, SnapsScrolledContentIntoPlace) {
    std::string buttons;
    for (int index = 0; index < 6; ++index) {
        buttons += (index > 0 ? ", " : "") + std::string(R"({"kind": "button", "id": "b)") + std::to_string(index) + R"(", "text": "Card", "width": 150})";
    }

    struct Landing {
        std::string snap;
        float offset;
    };

    for (const Landing& landing : {Landing{"item", 160.0F}, Landing{"center", 195.0F}, Landing{"page", 400.0F}}) {
        SCOPED_TRACE(landing.snap);
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "shelf", "axis": "horizontal", "snap": ")" + landing.snap + R"(", "width": 400, "height": 120, "align": "start", "children": [{"kind": "row", "gap": 10, "children": [)" + buttons + R"(]}]}]})");
        const math::Rect2D shelf = getBounds(*gui, "shelf");
        touch(platform::Event::Type::TouchBegan, 1, {shelf.x + 350.0F, shelf.y + 60.0F});
        frames();

        for (int step = 1; step <= 5; ++step) {
            touch(platform::Event::Type::TouchMoved, 1, {shelf.x + 350.0F - 44.0F * static_cast<float>(step), shelf.y + 60.0F});
            frames();
        }

        frames(20);
        touch(platform::Event::Type::TouchEnded, 1, {shelf.x + 130.0F, shelf.y + 60.0F});
        frames(60);
        EXPECT_NEAR(shelf.x - getBounds(*gui, "b0").x, landing.offset, 1.0F);
        EXPECT_EQ(count("click"), 0U);
        EXPECT_TRUE(getUi().unmount(*gui));
    }
}

TEST_F(GameComponentTest, FocusesTheFirstTreeRowWhenTheSelectedOneIsHidden) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "tree", "id": "files", "selected": "leaf", "items": [{"id": "first", "text": "First"}, {"id": "root", "text": "Root", "children": [{"id": "leaf", "text": "Leaf"}]}]}]})");
    focus(*gui, "files");
    EXPECT_TRUE(isFocused(*gui, "files"));
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("select").value.at("item"), "first");
}

TEST_F(GameComponentTest, PicksComboItemsWithTheKeyboard) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "combo", "id": "size", "width": 300, "items": [{"id": "small", "text": "Small"}, {"id": "large", "text": "Large"}], "selected": "small"}]})");
    focus(*gui, "size");
    key(input::Key::Enter);
    frames();
    key(input::Key::Down);
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "large"}}));
    EXPECT_TRUE(isFocused(*gui, "size"));
}

// The options of a horizontal radio group that have no room in its line go on in the next one, so none leaves the group, whatever the size of its text.
TEST_F(GameComponentTest, WrapsTheOptionsOfAHorizontalRadioGroup) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "align": "start", "width": 200, "children": [
        {"kind": "radioGroup", "id": "speed", "horizontal": true, "items": [{"id": "slow", "text": "Slowest"}, {"id": "fast", "text": "Fastest"}, {"id": "free", "text": "Freely"}], "selected": "slow"}
    ]})");
    // clang-format on
    frames(2);
    const math::Rect2D group = getBounds(*gui, "speed");
    EXPECT_LE(group.width, 160.0F);
    click({group.x + 10.0F, group.getBottom() - 10.0F});
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "free"}}));
}

// A control that the app disables while its popup shows or while it listens for a key lets both go, so the rest of the UI hears the next press and the control changes nothing.
TEST_F(GameComponentTest, LetsGoOfThePopupAndOfTheKeysOfADisabledControl) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "combo", "id": "size", "items": [{"id": "small", "text": "Small"}, {"id": "large", "text": "Large"}], "selected": "small"},
        {"kind": "datePicker", "id": "day", "value": "2026-12-24"},
        {"kind": "colorField", "id": "color", "value": "#FF0000"},
        {"kind": "keyCapture", "id": "jump", "value": "key:space"},
        {"kind": "spacer", "height": 600},
        {"kind": "button", "id": "back", "text": "Back"}
    ]})");
    // clang-format on
    for (const std::string id : {"size", "day", "color", "jump"}) {
        click(*gui, id);
        gui->set(id, {{"enabled", false}});
        frames(30);
        const std::size_t before = getEventNames().size();
        click(*gui, "back");
        key(input::Key::Q);
        frames(2);
        const std::vector<std::string> names = getEventNames();
        EXPECT_EQ(std::count(names.begin() + static_cast<std::ptrdiff_t>(before), names.end(), "back:click"), 1) << id;
        EXPECT_EQ(std::count(names.begin(), names.end(), id + ":change"), 0) << id;
    }
}

// A press goes on with the node that takes the place of the one it landed on, so a screen that builds its controls again for every change, as a screen with a clock does, still hears the click, the drag and the finger that holds a touch button.
TEST_F(GameComponentTest, KeepsAPressWhileItsControlIsBuiltAgain) {
    // clang-format off
    const core::Json controls = core::Json::parse(R"([
        {"kind": "button", "id": "play", "text": "Play"},
        {"kind": "slider", "id": "volume", "value": 0.5, "width": 400},
        {"kind": "touchButton", "id": "jump", "action": "jump"}
    ])");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "id": "page", "padding": 20})");
    gui->replaceChildren("page", controls);
    frames(2);
    const math::Vec2 play = getBounds(*gui, "play").getCenter();
    pointer(platform::Event::Type::MouseMove, play);
    frames(2);
    pointer(platform::Event::Type::MouseDown, play);
    frames(2);
    gui->replaceChildren("page", controls);
    frames(2);
    pointer(platform::Event::Type::MouseUp, play);
    frames(2);
    EXPECT_EQ(findLastEvent("click").id, "play");

    const math::Rect2D volume = getBounds(*gui, "volume");
    pointer(platform::Event::Type::MouseMove, volume.getCenter());
    frames(2);
    pointer(platform::Event::Type::MouseDown, volume.getCenter());
    frames(2);
    gui->replaceChildren("page", controls);
    pointer(platform::Event::Type::MouseMove, {volume.x + volume.width * 0.8F, volume.getCenter().y});
    frames(2);
    EXPECT_NEAR(findLastEvent("change").value.at("value").get<double>(), 0.8, 0.05);
    pointer(platform::Event::Type::MouseUp, volume.getCenter());
    frames(2);

    touch(platform::Event::Type::TouchBegan, 1, getBounds(*gui, "jump").getCenter());
    frames(2);
    gui->replaceChildren("page", controls);
    frames(2);
    const std::vector<std::string> held = getEventNames();
    EXPECT_EQ(std::ranges::count(held, "jump:press"), 1);
    EXPECT_EQ(std::ranges::count(held, "jump:release"), 0);

    touch(platform::Event::Type::TouchEnded, 1, getBounds(*gui, "jump").getCenter());
    frames(2);
    EXPECT_EQ(std::ranges::count(getEventNames(), "jump:release"), 1);

    // A touch button that leaves for good under the finger tells its release, so nothing of the app stays held.
    touch(platform::Event::Type::TouchBegan, 1, getBounds(*gui, "jump").getCenter());
    frames(2);
    gui->replaceChildren("page", core::Json::array());
    frames(2);
    EXPECT_EQ(std::ranges::count(getEventNames(), "jump:release"), 2);
}

// A press belongs to the control that it landed on. The control that comes to lie under the pointer, one without a name that takes the place, one that comes back disabled or hidden and a page that lost the control all leave the release without a click, and the pointer presses again as ever.
TEST_F(GameComponentTest, EndsAPressWhoseControlDoesNotComeBack) {
    // clang-format off
    const std::vector<std::string> pages{
        R"([{"kind": "button", "id": "next", "text": "Next"}])",
        R"([{"kind": "button", "id": "next", "text": "Next"}, {"kind": "button", "id": "play", "text": "Play"}])",
        R"([{"kind": "button", "id": "play", "text": "Play", "enabled": false}])",
        R"([{"kind": "column", "enabled": false, "children": [{"kind": "button", "id": "play", "text": "Play"}]}])",
        R"([{"kind": "button", "id": "play", "text": "Play", "visible": false}])",
        R"([{"kind": "label", "id": "play", "text": "Play"}])",
        R"([])"
    };
    // clang-format on
    auto gui = mount(R"({"kind": "column", "id": "page", "padding": 20})");
    for (const std::string& page : pages) {
        gui->replaceChildren("page", core::Json::parse(R"([{"kind": "button", "id": "play", "text": "Play"}])"));
        frames(2);
        const math::Vec2 play = getBounds(*gui, "play").getCenter();
        const std::size_t clicks = count("click");
        pointer(platform::Event::Type::MouseMove, play);
        frames(2);
        pointer(platform::Event::Type::MouseDown, play);
        frames(2);
        gui->replaceChildren("page", core::Json::parse(page));
        frames(2);
        pointer(platform::Event::Type::MouseUp, play);
        frames(2);
        EXPECT_EQ(count("click"), clicks) << page;

        gui->replaceChildren("page", core::Json::parse(R"([{"kind": "button", "id": "play", "text": "Play"}])"));
        frames(2);
        EXPECT_EQ(count("click"), clicks) << page;
        click(play);
        EXPECT_EQ(count("click"), clicks + 1) << page;
    }

    // The button of the second row takes the place of the button of the first one, which had no name either.
    const core::Json rows = core::Json::parse(R"([{"kind": "checkbox", "text": "Delete"}, {"kind": "checkbox", "text": "Delete"}])");
    gui->replaceChildren("page", rows);
    frames(2);
    const math::Rect2D first = gui->getRoot().getChildren().front()->getBounds();
    pointer(platform::Event::Type::MouseMove, first.getCenter());
    frames(2);
    pointer(platform::Event::Type::MouseDown, first.getCenter());
    frames(2);
    gui->replaceChildren("page", core::Json::array({rows[1]}));
    frames(2);
    pointer(platform::Event::Type::MouseUp, first.getCenter());
    frames(2);
    EXPECT_EQ(count("change"), 0U);
}

// A radio group whose selected option is disabled gives the focus to the first option that can be picked.
TEST_F(GameComponentTest, FocusesARadioOptionThatCanBePicked) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "radioGroup", "id": "speed", "items": [{"id": "slow", "text": "Slow", "enabled": false}, {"id": "fast", "text": "Fast"}], "selected": "slow"}]})");
    focus(*gui, "speed");
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"selected", "fast"}}));
}

// A finger that lands on a touch stick stays with it wherever it slides until it lifts, so neither a button that takes sliding fingers nor the app sees it, as a touch, a gesture or the mouse that fingers drive, while a second finger that lands beside the stick stays the app's, and the UI answers that it uses the first finger and neither the second nor the mouse that the second drives.
TEST_F(GameComponentTest, ATouchControlKeepsItsFingerWhereverItSlides) {
    getEngine().getService<input::PointerEmulation>().setTouchAsMouse(true);
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 100, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "jump", "action": "jump", "size": 120, "slideIn": true}
    ]})");
    // clang-format on
    frames(2);
    const math::Vec2 center = getBounds(*gui, "stick").getCenter();
    const math::Vec2 jump = getBounds(*gui, "jump").getCenter();
    const input::Input& devices = getEngine().getService<input::Input>();

    touch(platform::Event::Type::TouchBegan, 1, center);
    frames();
    for (const math::Vec2 point : {jump, jump + math::Vec2{200.0F, 30.0F}, jump + math::Vec2{400.0F, 30.0F}, center + math::Vec2{720.0F, 30.0F}}) {
        touch(platform::Event::Type::TouchMoved, 1, point);
        frames();
        EXPECT_TRUE(devices.getTouches().empty());
        EXPECT_TRUE(getEngine().getService<input::GestureRecognizer>().getGestures().empty());
        EXPECT_FALSE(devices.isMouseDown(input::MouseButton::Left));
        EXPECT_FALSE(getEngine().getService<input::VirtualInput>().isButtonDown("jump"));
    }

    ASSERT_EQ(devices.getControlTouches().size(), 1U);
    EXPECT_GT(getEngine().getService<input::VirtualInput>().getStick("move").x, 0.9F);

    touch(platform::Event::Type::TouchBegan, 2, center + math::Vec2{900.0F, 300.0F});
    frames();
    ASSERT_EQ(devices.getTouches().size(), 1U);
    EXPECT_EQ(devices.getTouches()[0].id, 2U);
    EXPECT_TRUE(devices.isMouseDown(input::MouseButton::Left));
    EXPECT_GT(getEngine().getService<input::VirtualInput>().getStick("move").x, 0.9F);
    EXPECT_TRUE(getUi().isUsingPointer(1));
    EXPECT_FALSE(getUi().isUsingPointer(2));
    EXPECT_FALSE(getUi().isUsingPointer());
    EXPECT_FALSE(devices.isPointerCaptured());

    touch(platform::Event::Type::TouchEnded, 1, center + math::Vec2{720.0F, 30.0F});
    frames();
    EXPECT_TRUE(getEngine().getService<input::GestureRecognizer>().getGestures().empty());
    EXPECT_TRUE(devices.getControlTouches().empty());
    EXPECT_EQ(getEngine().getService<input::VirtualInput>().getStick("move"), math::Vec2());
    touch(platform::Event::Type::TouchEnded, 2, center + math::Vec2{900.0F, 300.0F});
    frames();
}

// A finger on a play area stays the app's while the thumb holds a touch stick, even though the play area takes the presses so it can take the focus, and a finger on a button is the UI's.
TEST_F(GameComponentTest, AFingerOnAPlayAreaStaysTheApps) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 100, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100},
        {"kind": "playArea", "id": "play", "width": 600, "height": 400},
        {"kind": "button", "id": "ok", "text": "OK", "width": 200, "height": 100}
    ]})");
    // clang-format on
    frames(2);
    const math::Vec2 stick = getBounds(*gui, "stick").getCenter();
    const math::Vec2 play = getBounds(*gui, "play").getCenter();
    const math::Vec2 button = getBounds(*gui, "ok").getCenter();

    touch(platform::Event::Type::TouchBegan, 1, stick);
    frames();
    touch(platform::Event::Type::TouchBegan, 2, play);
    frames();
    touch(platform::Event::Type::TouchBegan, 3, button);
    frames();
    EXPECT_TRUE(getUi().isUsingPointer(1));
    EXPECT_FALSE(getUi().isUsingPointer(2));
    EXPECT_TRUE(getUi().isUsingPointer(3));

    touch(platform::Event::Type::TouchEnded, 3, button);
    touch(platform::Event::Type::TouchEnded, 2, play);
    touch(platform::Event::Type::TouchEnded, 1, stick);
    frames();
    EXPECT_FALSE(getUi().isUsingPointer(2));
    EXPECT_TRUE(getUi().isUsingPointer(3));
}

// A touch button draws its label inside its ring with a margin, smaller than its font when the label is wider than the room, and a short label at its full size.
TEST_F(GameComponentTest, FitsTheLabelOfATouchButtonInsideItsRing) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "children": [
        {"kind": "touchButton", "id": "attack", "action": "attack", "text": "Attack", "size": 100},
        {"kind": "touchButton", "id": "go", "action": "go", "text": "Go", "size": 100}
    ]})");
    // clang-format on
    frames(2);
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const float spacing = getUi().getTheme().getMetric(Theme::Metric::ContentSpacing);
    ASSERT_EQ(painted.texts.size(), 2U);
    EXPECT_LT(findDrawnText(getUi(), "Attack").style.size, findDrawnText(getUi(), "Go").style.size);
    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        const std::string_view content = text.content;
        const math::Rect2D button = getBounds(*gui, content == "Go" ? "go" : "attack");
        const std::shared_ptr<const text::Layout> laid = text.family->layout(content, text.style);
        ASSERT_EQ(laid->lines.size(), 1U) << content;
        const math::Rect2D box = laid->lines.front().box.translated(text.origin);
        EXPECT_GE(box.x, button.x + spacing - 1.0F) << content;
        EXPECT_LE(box.getRight(), button.getRight() - spacing + 1.0F) << content;
    }
}

// The segments of a cramped control take the widths of their labels, so every label keeps a padding from the edges of its segment, while a roomy control shares its width equally.
TEST_F(GameComponentTest, KeepsAPaddingAroundTheLabelsOfSegments) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "segmentedControl", "id": "mode", "width": 440, "selected": "floating", "items": [{"id": "fixed", "text": "Fixed"}, {"id": "floating", "text": "Floating"}, {"id": "following", "text": "Following"}]}]})");
    frames(2);
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const float spacing = getUi().getTheme().getMetric(Theme::Metric::ContentSpacing);
    const math::Rect2D control = getBounds(*gui, "mode");
    std::vector<math::Rect2D> boxes;
    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        const std::shared_ptr<const text::Layout> laid = text.family->layout(text.content, text.style);
        ASSERT_FALSE(laid->lines.empty()) << text.content;
        boxes.push_back(laid->lines.front().box.translated(text.origin));
        EXPECT_EQ(text.content.find("\xE2\x80\xA6"), std::string_view::npos);
    }

    ASSERT_EQ(boxes.size(), 3U);
    EXPECT_GE(boxes[0].x, control.x + spacing);
    EXPECT_GE(boxes[1].x - boxes[0].getRight(), spacing * 2.0F - 1.0F);
    EXPECT_GE(boxes[2].x - boxes[1].getRight(), spacing * 2.0F - 1.0F);
    EXPECT_LE(boxes[2].getRight(), control.getRight() - spacing);

    // The picked segment of a flat control stays inside its border.
    const Theme& theme = getUi().getTheme();
    const float border = theme.getMetric(Theme::Metric::BorderWidth);
    bool picked = false;
    for (const graphics2d::Shape2D& shape : painted.shapes) {
        if (shape.color == theme.getColor(Theme::Color::Accent)) {
            picked = true;
            EXPECT_GE(shape.bounds.y, control.y + border);
            EXPECT_LE(shape.bounds.getBottom(), control.getBottom() - border);
        }
    }

    EXPECT_TRUE(picked);
}

// The labels of a control too narrow for them draw smaller, whole and inside their segments, instead of ending with an ellipsis, and a label of one word never breaks.
TEST_F(GameComponentTest, ShrinksTheLabelsOfACrampedSegmentedControl) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "segmentedControl", "id": "tint", "width": 300, "selected": "gold", "items": [{"id": "off", "text": "Off"}, {"id": "red", "text": "Red"}, {"id": "gold", "text": "Gold"}, {"id": "ghost", "text": "Ghost"}, {"id": "blue", "text": "Blue"}]}]})");
    frames(2);
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const math::Rect2D control = getBounds(*gui, "tint");
    EXPECT_EQ(control.height, getMetric(Theme::Metric::ControlHeight));
    ASSERT_EQ(painted.texts.size(), 5U);
    float right = control.x;
    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        const std::string_view content = text.content;
        EXPECT_EQ(content.find("\xE2\x80\xA6"), std::string_view::npos) << content;
        const std::shared_ptr<const text::Layout> laid = text.family->layout(content, text.style);
        ASSERT_EQ(laid->lines.size(), 1U) << content;
        const math::Rect2D box = laid->lines.front().box.translated(text.origin);
        EXPECT_GE(box.x, right) << content;
        EXPECT_LE(box.getRight(), control.getRight()) << content;
        EXPECT_LT(text.style.size, getUi().getContext().getFontSize(Theme::Font::Button)) << content;
        right = box.getRight();
    }
}

// Labels that do not fit even at the least scale wrap between their words, and the control grows taller to hold their lines.
TEST_F(GameComponentTest, WrapsTheLabelsOfAVeryNarrowSegmentedControl) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "segmentedControl", "id": "light", "width": 260, "items": [{"id": "dawn", "text": "Early dawn"}, {"id": "noon", "text": "High noon"}, {"id": "dusk", "text": "Late dusk"}]}]})");
    frames(2);
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const math::Rect2D control = getBounds(*gui, "light");
    EXPECT_GT(control.height, getMetric(Theme::Metric::ControlHeight));
    ASSERT_EQ(painted.texts.size(), 3U);

    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        const std::string_view content = text.content;
        EXPECT_EQ(content.find("\xE2\x80\xA6"), std::string_view::npos) << content;
        const std::shared_ptr<const text::Layout> laid = text.family->layout(content, text.style);
        ASSERT_EQ(laid->lines.size(), 2U) << content;
        EXPECT_GE(text.origin.y, control.y) << content;
        EXPECT_LE(text.origin.y + laid->size.y, control.getBottom()) << content;
    }
}

// A label of one word keeps its word on one line next to labels that wrap, so a short label between longer ones never breaks.
TEST_F(GameComponentTest, KeepsTheOneWordLabelsOfAWrappingSegmentedControlWhole) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "segmentedControl", "id": "look", "width": 220, "items": [{"id": "dark", "text": "Dark"}, {"id": "light", "text": "Light"}, {"id": "contrast", "text": "High contrast"}, {"id": "forced", "text": "Forced colors"}]}]})");
    frames(2);
    const DrawListPlayer::Drawn painted = inspect(getUi());
    ASSERT_EQ(painted.texts.size(), 4U);

    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        const std::string_view content = text.content;
        const std::shared_ptr<const text::Layout> laid = text.family->layout(content, text.style);
        const std::size_t words = content.find(' ') == std::string_view::npos ? 1U : 2U;
        EXPECT_EQ(laid->lines.size(), words) << content;
    }
}

// Chips round into pills by default, and a theme or a style rounds them less with its chip radius.
TEST_F(GameComponentTest, RoundsChipsWithTheChipRadius) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "children": [
        {"kind": "chip", "id": "pill", "text": "Wood"},
        {"kind": "chip", "id": "tag", "text": "Stone", "style": {"metrics": {"chipRadius": 8}}}
    ]})");
    // clang-format on
    frames(2);
    const math::Rect2D pill = getBounds(*gui, "pill");
    const math::Rect2D tag = getBounds(*gui, "tag");
    std::vector<float> radii;
    const DrawListPlayer::Drawn painted = inspect(getUi());
    for (const graphics2d::Shape2D& shape : painted.shapes) {
        if (shape.bounds == pill || shape.bounds == tag) {
            radii.push_back(shape.radii[0]);
        }
    }

    ASSERT_EQ(radii.size(), 2U);
    EXPECT_FLOAT_EQ(radii[0], pill.height * 0.5F);
    EXPECT_FLOAT_EQ(radii[1], 8.0F);
}

// A chip that the pointer hovers shows it with the hover color of the theme, as every other control does.
TEST_F(GameComponentTest, ShowsTheHoverOfAChip) {
    auto gui = mount(R"({"kind": "row", "children": [{"kind": "chip", "id": "pill", "text": "Wood"}]})");
    frames(2);
    const math::Rect2D pill = getBounds(*gui, "pill");
    // clang-format off
    const auto fillOf = [this, pill]() -> std::optional<math::Color> {
        const DrawListPlayer::Drawn painted = inspect(getUi());
        for (const graphics2d::Shape2D& shape : painted.shapes) {
            if (shape.bounds == pill) {
                return shape.color;
            }
        }

        return std::nullopt;
    };
    // clang-format on
    const std::optional<math::Color> resting = fillOf();
    ASSERT_TRUE(resting.has_value());

    pointer(platform::Event::Type::MouseMove, pill.getCenter());
    frames(2);
    const std::optional<math::Color> hovered = fillOf();
    ASSERT_TRUE(hovered.has_value());
    EXPECT_NE(*hovered, *resting);
    EXPECT_GE(hovered->a, resting->a) << "The hover never lets the chip fade.";
}

// Segments whose labels fit with less than the tab padding start on whole units, and the unit a segment may lose to that comes out of the padding, so no label loses a letter wherever the control lands.
TEST_F(GameComponentTest, KeepsTheLabelsOfSnugSegmentsWhole) {
    frames();
    const Theme& theme = getUi().getTheme();
    float labels = 0.0F;
    for (const std::string_view text : {"Fixed", "Floating", "Following"}) {
        labels += Typography::measure(getUi().getContext(), Theme::Font::Button, text).x;
    }

    const float padding = (theme.getMetric(Theme::Metric::ContentSpacing) + theme.getMetric(Theme::Metric::TabPaddingX)) * 3.0F;
    const float border = (theme.getMetric(Theme::Metric::BorderWidth) + theme.getMetric(Theme::Metric::ToggleKnobInset)) * 2.0F;
    for (float offset = 0.0F; offset < 1.0F; offset += 0.125F) {
        const float width = labels + padding + border + offset * 3.0F;
        auto gui = mount(std::format(R"({{"kind": "column", "padding": {}, "children": [{{"kind": "segmentedControl", "width": {}, "selected": "floating", "items": [{{"id": "fixed", "text": "Fixed"}}, {{"id": "floating", "text": "Floating"}}, {{"id": "following", "text": "Following"}}]}}]}})", 20.0F + offset, width));
        frames(2);

        const DrawListPlayer::Drawn painted = inspect(getUi());
        ASSERT_GE(painted.texts.size(), 3U) << width;
        for (const DrawListPlayer::DrawnText& text : painted.texts) {
            EXPECT_EQ(text.content.find("\xE2\x80\xA6"), std::string_view::npos) << width;
        }
    }
}

// The arrows of a carousel are round buttons of the theme over its pages, raised and bordered like its other buttons.
TEST_F(GameComponentTest, DrawsTheArrowsOfACarouselAsButtonsOfTheTheme) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "carousel", "id": "pages", "width": 800, "loop": true, "children": [{"kind": "spacer", "height": 300}, {"kind": "spacer", "height": 300}]}]})");
    frames(2);
    const Theme& theme = getUi().getTheme();
    const math::Rect2D pages = getBounds(*gui, "pages");
    const float side = theme.getMetric(Theme::Metric::ControlHeight) * 0.8F;
    std::size_t arrows = 0;
    const DrawListPlayer::Drawn painted = inspect(getUi());
    for (const graphics2d::Shape2D& shape : painted.shapes) {
        const bool button = std::fabs(shape.bounds.width - side) < 0.01F && std::fabs(shape.bounds.height - side) < 0.01F && pages.contains(shape.bounds);
        if (button && shape.color == theme.getColor(Theme::Color::Raised) && shape.borderColor == theme.getColor(Theme::Color::Border)) {
            ++arrows;
        }
    }

    EXPECT_EQ(arrows, 2U);
}

// A number field shows its value in the middle between its buttons, however wide it is.
TEST_F(GameComponentTest, CentersTheValueOfANumberField) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "numberField", "id": "count", "width": 600, "value": 42}]})");
    frames(2);
    const math::Rect2D field = getBounds(*gui, "count");
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const std::vector<DrawListPlayer::DrawnText>& texts = painted.texts;
    const auto value = std::ranges::find_if(texts, [](const DrawListPlayer::DrawnText& text) { return text.content == "42"; });
    ASSERT_NE(value, texts.end());
    const float width = Typography::measure(getUi().getContext(), Theme::Font::Body, "42").x;
    EXPECT_NEAR(value->origin.x + width * 0.5F, field.getCenter().x, 1.0F);
}

// The keypads of many regions write decimals after a comma, and an app that sets the number it hears changes nothing under the caret of the person who types it.
TEST_F(GameComponentTest, TypesDecimalsAfterACommaWhileTheAppSetsTheNumberItHears) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "numberField", "id": "count", "width": 600, "value": 7, "decimals": 2}]})");
    frames(2);
    click(getBounds(*gui, "count").getCenter());
    key(input::Key::End);
    for (int count = 0; count < 4; ++count) {
        key(input::Key::Backspace);
    }

    for (const std::u32string_view letter : {U"1", U",", U"5"}) {
        type(letter);
        frames();
        if (const std::vector<std::string> names = getEventNames(); !names.empty()) {
            gui->set("count", {{"value", findLastEvent("change").value.at("value")}});
        }
    }

    frames();
    EXPECT_EQ(gui->getProperties("count")->at("value").get<double>(), 1.5);
}

// The buttons of a value take their width from the theme and never from a stretched height, and give up width on a narrow control, so the value always keeps room to show.
TEST_F(GameComponentTest, KeepsRoomForAValueBetweenItsButtonsAtAnySize) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "align": "start", "children": [
        {"kind": "numberField", "id": "tall-field", "value": 2, "width": 300, "height": 200},
        {"kind": "numberField", "id": "narrow-field", "value": 3, "width": 120},
        {"kind": "stepper", "id": "tall-stepper", "value": 4, "width": 300, "height": 200},
        {"kind": "stepper", "id": "narrow-stepper", "value": 5, "width": 120}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);
    const DrawListPlayer::Drawn painted = inspect(getUi());
    for (const auto& [id, content] : {std::pair{"tall-field", "2"}, std::pair{"narrow-field", "3"}, std::pair{"tall-stepper", "4"}, std::pair{"narrow-stepper", "5"}}) {
        const auto value = std::ranges::find_if(painted.texts, [content](const DrawListPlayer::DrawnText& text) { return text.content == content; });
        ASSERT_NE(value, painted.texts.end()) << id;
        const float width = Typography::measure(getUi().getContext(), Theme::Font::Body, content).x;
        EXPECT_NEAR(value->origin.x + width * 0.5F, getBounds(*gui, id).getCenter().x, 1.0F) << id;
    }
}

// A label that fits once the padding of its button shrinks to the content spacing stays on one line, so the button keeps the height of a control beside the buttons around it.
TEST_F(GameComponentTest, KeepsTheHeightOfAButtonWhoseLabelFitsInsideTheContentSpacing) {
    frames();
    const Theme& theme = getUi().getTheme();
    const float spacing = theme.getMetric(Theme::Metric::ContentSpacing);
    const float label = Typography::measure(getUi().getContext(), Theme::Font::Button, "Remove 1,000").x;
    auto gui = mount(std::format(R"({{"kind": "column", "children": [{{"kind": "button", "id": "remove", "text": "Remove 1,000", "width": {}}}]}})", std::ceil(label + spacing * 2.0F) + 2.0F));
    frames(2);
    const math::Rect2D button = getBounds(*gui, "remove");
    EXPECT_EQ(button.height, theme.getMetric(Theme::Metric::ControlHeight));
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const std::vector<DrawListPlayer::DrawnText>& texts = painted.texts;
    const auto drawn = std::ranges::find_if(texts, [](const DrawListPlayer::DrawnText& text) { return text.content == "Remove 1,000"; });
    ASSERT_NE(drawn, texts.end());
    EXPECT_GE(drawn->origin.x, button.x + spacing);
}

// A color field writes its color with the opacity only when the player can change it, so a field without opacity shows six digits.
TEST_F(GameComponentTest, WritesTheOpacityOfAColorOnlyWhenTheFieldHasOne) {
    mount(R"({"kind": "column", "children": [{"kind": "colorField", "value": "#802E7D32"}, {"kind": "colorField", "value": "#FF2E7D32", "alpha": false}]})");
    frames(2);
    std::vector<std::string> texts;
    const DrawListPlayer::Drawn painted = inspect(getUi());
    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        texts.emplace_back(text.content);
    }

    EXPECT_NE(std::ranges::find(texts, "#802E7D32"), texts.end());
    EXPECT_NE(std::ranges::find(texts, "#2E7D32"), texts.end());
    EXPECT_EQ(std::ranges::find(texts, "#FF2E7D32"), texts.end());
}

// The square of the picker follows the pointer that pressed it wherever it goes, clamped to the square, and keeps the hue while the color passes through black.
TEST_F(GameComponentTest, PicksAColorWithThePointerThatHoldsTheSquareOfThePicker) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "colorField", "id": "tint", "value": "#FFFF0000"}]})");
    frames(2);
    click(*gui, "tint");
    frames(getTransitionFrames());

    // The ring of the picker marks the color, which a full red puts on the top right corner of the square.
    const DrawListPlayer::Drawn painted = inspect(getUi());
    const auto ring = std::ranges::find_if(painted.shapes, [](const graphics2d::Shape2D& shape) { return shape.kind == graphics2d::Shape2D::Kind::Ellipse && shape.borderColor == math::Color::white(); });
    ASSERT_NE(ring, painted.shapes.end());
    const math::Vec2 corner = ring->bounds.getCenter();

    drag(corner + math::Vec2{-4.0F, 4.0F}, corner + math::Vec2{-2000.0F, 2000.0F});
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FF000000"}}));

    drag(corner + math::Vec2{-8.0F, 8.0F}, corner + math::Vec2{2000.0F, -2000.0F});
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FFFF0000"}}));
}

// The picker that Enter opens takes the focus on its first channel, the saturation, whose left and right step it. The ring of the channel paints in the picker, since the layers of the field lie under its popup.
TEST_F(GameComponentTest, MovesTheFocusIntoThePickerThatTheKeyboardOpens) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "colorField", "id": "tint", "value": "#FFFF0000"}]})");
    frames(2);
    const math::Rect2D field = getBounds(*gui, "tint");
    focus(*gui, "tint");
    key(input::Key::Enter);
    frames(getTransitionFrames());

    const math::Color focus = getUi().getTheme().getColor(Theme::Color::Focus);
    const DrawListPlayer::Drawn opened = inspect(getUi());
    EXPECT_TRUE(std::ranges::any_of(opened.shapes, [&](const graphics2d::Shape2D& shape) { return shape.borderColor == focus && shape.color == math::Color::transparent() && shape.bounds.y > field.getBottom(); }));
    EXPECT_TRUE(getComponent(*gui, "tint").getLayer(PaintLayer::Focus).empty());

    key(input::Key::Left);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FFFF0D0D"}}));
    key(input::Key::Right);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FFFF0000"}}));

    // Down walks the brightness, the hue and the opacity beside the square to the text field under it, and up goes back.
    button(input::GamepadButton::DpadDown);
    button(input::GamepadButton::DpadLeft);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FFF20000"}}));
    button(input::GamepadButton::DpadRight);
    button(input::GamepadButton::DpadDown);
    button(input::GamepadButton::DpadRight);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FFFF1500"}}));
    button(input::GamepadButton::DpadDown);
    button(input::GamepadButton::DpadDown);
    button(input::GamepadButton::DpadUp);
    button(input::GamepadButton::DpadLeft);
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#F2FF1500"}}));
}

// The text field of the picker changes the color once its text reads as a color, keeps the color and shows as invalid while it does not, and shows the color again once the editing ends.
TEST_F(GameComponentTest, TypesTheColorIntoTheTextFieldOfThePicker) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "colorField", "id": "tint", "value": "#FFFF0000"}]})");
    frames(2);
    click(*gui, "tint");
    frames(3);

    // The swatch and the text field of the picker both write the color, and the text field lies below the swatch.
    const DrawListPlayer::Drawn opened = inspect(getUi());
    std::optional<math::Vec2> written;
    for (const DrawListPlayer::DrawnText& drawn : opened.texts) {
        if (drawn.content == "#FFFF0000" && (!written || drawn.origin.y > written->y)) {
            written = drawn.origin;
        }
    }

    ASSERT_TRUE(written.has_value());
    click(*written + math::Vec2{4.0F, 4.0F});

    // A letter in front keeps every text on the way to an empty field from reading as a color.
    key(input::Key::Home);
    type(U"x");
    for (int index = 0; index < 9; ++index) {
        key(input::Key::Delete);
    }

    key(input::Key::Backspace);
    type(U"#3366");
    frames();
    const math::Color danger = getUi().getContext().getColor(Theme::Color::DangerText);
    const DrawListPlayer::Drawn partial = inspect(getUi());
    EXPECT_TRUE(std::ranges::any_of(partial.texts, [&danger](const DrawListPlayer::DrawnText& drawn) { return drawn.content == "#3366" && drawn.style.color == danger; }));
    EXPECT_TRUE(std::ranges::any_of(partial.texts, [](const DrawListPlayer::DrawnText& drawn) { return drawn.content == "#FFFF0000"; }));
    EXPECT_EQ(countEvents("tint:change"), 0U);

    type(U"99");
    frames();
    EXPECT_EQ(findLastEvent("change").value, (core::Json{{"value", "#FF336699"}}));

    type(U"x");
    key(input::Key::Enter);
    frames(2);
    const DrawListPlayer::Drawn ended = inspect(getUi());
    EXPECT_FALSE(std::ranges::any_of(ended.texts, [](const DrawListPlayer::DrawnText& drawn) { return drawn.content == "#336699x"; }));
    EXPECT_EQ(std::ranges::count(ended.texts, std::string("#FF336699"), &DrawListPlayer::DrawnText::content), 2);
    EXPECT_EQ(countEvents("tint:change"), 1U);
}

} // namespace haylen::ui
