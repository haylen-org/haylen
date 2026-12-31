#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/ComponentFixture.hpp"
#include "support/Failure.hpp"
#include "support/TestFiles.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

class ComponentTest : public ::testing::Test, public test::ComponentFixture {
  protected:
    // A sound of a tenth of a second for the views that play one.
    ComponentTest() : ComponentFixture({{"content/audio/tone.wav", test::TestFiles::toText(test::TestFiles::wav(48000, 1, std::vector<float>(4800, 0.25F)))}, {"content/videos/clip.mp4", "not a real video"}, {"content/art/photo.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0x99FF3366))}}) {}
};

TEST_F(ComponentTest, DrawsEveryKind) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "height": 1080, "children": [{"kind": "column", "padding": 16, "children": [
        {"kind": "pageHeader", "title": "Settings", "caption": "Tune the island", "banner": true},
        {"kind": "sectionTitle", "text": "Audio"},
        {"kind": "alert", "tone": "warning", "title": "Careful", "message": "Night is coming"},
        {"kind": "emptyState", "title": "Nothing here", "message": "Chop some trees"},
        {"kind": "label", "text": "A long line of text that wraps across the width of the column when it is narrow enough", "textAlign": "center", "outline": "#FF000000"},
        {"kind": "label", "text": "Single line", "wrap": false, "textAlign": "end"},
        {"kind": "row", "justify": "center", "children": [
            {"kind": "button", "text": "Default"}, {"kind": "button", "text": "Primary", "variant": "primary"}, {"kind": "button", "text": "Delete", "variant": "destructive"},
            {"kind": "button", "text": "Tool", "variant": "toolbar", "checked": true}, {"kind": "button", "variant": "icon"}, {"kind": "button", "text": "Link", "variant": "link"}
        ]},
        {"kind": "grid", "columns": 3, "children": [{"kind": "badge", "text": "New", "tone": "accent", "solid": true}, {"kind": "statusIndicator", "text": "Online"}, {"kind": "busyIndicator"}, {"kind": "avatar", "name": "Ana Souza"}]},
        {"kind": "stack", "height": 80, "children": [{"kind": "panel"}, {"kind": "label", "text": "Over", "align": "center"}]},
        {"kind": "card", "children": [{"kind": "progress", "value": 0.4, "text": "40%"}, {"kind": "divider"}, {"kind": "divider", "vertical": true, "height": 20}]},
        {"kind": "formField", "label": "Name", "required": true, "help": "Shown on the board", "children": [{"kind": "textField", "placeholder": "Your name"}]},
        {"kind": "formField", "label": "Password", "error": "Too short", "children": [{"kind": "secretField", "value": "123"}]},
        {"kind": "textArea", "rows": 3, "value": "line one\nline two"},
        {"kind": "textEditor", "rows": 3, "value": "first\nsecond", "lineNumbers": true},
        {"kind": "filterField", "value": "wood"},
        {"kind": "numberField", "value": 3, "min": 0, "max": 9, "decimals": 1},
        {"kind": "slider", "value": 0.3, "showValue": true},
        {"kind": "colorField", "value": "#FF2E7D32"},
        {"kind": "combo", "items": [{"id": "a", "text": "Alpha"}], "placeholder": "Pick one"},
        {"kind": "radioGroup", "horizontal": true, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B", "enabled": false}], "selected": "a"},
        {"kind": "checkbox", "text": "Check", "checked": true},
        {"kind": "toggle", "text": "Toggle"},
        {"kind": "chip", "text": "Chip", "selected": true},
        {"kind": "menuButton", "text": "Menu", "items": [{"id": "x", "text": "X"}]},
        {"kind": "tabs", "items": [{"id": "one", "text": "One"}, {"id": "two", "text": "Two"}], "children": [{"kind": "label", "text": "First"}, {"kind": "label", "text": "Second"}]},
        {"kind": "list", "items": [{"id": "a", "text": "Alpha", "caption": "First letter"}, {"id": "b", "text": "Beta", "enabled": false}], "selected": "a"},
        {"kind": "tree", "items": [{"id": "root", "text": "Root", "children": [{"id": "leaf", "text": "Leaf"}]}], "expanded": ["root"]},
        {"kind": "table", "columns": [{"text": "Name"}, {"text": "Score", "width": 120, "align": "end"}], "rows": [{"id": "r1", "cells": ["Ana", 12]}]},
        {"kind": "settingsForm", "children": [
            {"kind": "sectionTitle", "text": "Video"},
            {"kind": "settingsRow", "label": "Fullscreen", "caption": "Use the whole screen", "children": [{"kind": "toggle"}]},
            {"kind": "settingsActions", "children": [{"kind": "button", "text": "Cancel"}, {"kind": "button", "text": "Save", "variant": "primary"}]}
        ]},
        {"kind": "splitter", "height": 100, "children": [{"kind": "label", "text": "Left"}, {"kind": "label", "text": "Right"}]},
        {"kind": "safeArea", "children": [{"kind": "spacer", "height": 10}]},
        {"kind": "touchStick", "action": "move", "radius": 60},
        {"kind": "touchButton", "action": "jump", "text": "A", "size": 80},
        {"kind": "dialog", "title": "Quit?", "message": "Progress is saved.", "buttons": [{"id": "no", "text": "Stay"}, {"id": "yes", "text": "Quit", "variant": "destructive"}], "children": [{"kind": "label", "text": "Really"}]}
    ]}]})");
    // clang-format on
    frames(3);
    EXPECT_EQ(getEngine().getError(), nullptr) << getEngine().getError()->what();

    std::set<std::string, std::less<>> drawn;
    for (int offset = 0; offset < 6000; offset += 900) {
        gui->command(getUi().getContext(), "page", "scrollTo", {{"offset", offset}, {"animated", false}});
        frames(2);
        for (const DrawListPlayer::DrawnText& text : test::UiFixture::inspect(getUi()).texts) {
            drawn.emplace(text.content);
        }
    }

    for (const std::string_view text : {"Settings", "Audio", "Careful", "Nothing here", "Single line", "Default", "New", "Online", "Over", "40%", "Shown on the board", "Too short", "first", "wood", "3.0", "Pick one", "Check", "Toggle", "Chip", "Menu", "One", "Alpha", "Root", "Leaf", "Ana", "Fullscreen", "Save", "Left", "Quit?", "Really"}) {
        EXPECT_TRUE(drawn.contains(text)) << text;
    }
}

TEST_F(ComponentTest, WrapsTextTheSameWayAtItsMeasuredWidth) {
    frames();
    const std::string text = "Thrusts push enemies away. Special charges ahead, and every word must stay on its measured line.";
    for (const Theme::Font font : {Theme::Font::Body, Theme::Font::Caption, Theme::Font::Heading}) {
        for (float width = 120.0F; width < 900.0F; width += 7.0F) {
            const math::Vec2 measured = Typography::measureParagraph(getUi().getContext(), font, text, width);
            Context& context = getUi().getContext();
            const auto drawn = Typography::layout(context, font, text, Typography::getStyle(context, font, std::min(measured.x, width)));
            EXPECT_EQ(drawn->lines.size(), Typography::layout(context, font, text, Typography::getStyle(context, font, width))->lines.size()) << width;
            EXPECT_EQ(drawn->size.y, measured.y) << width;
        }
    }
}

TEST_F(ComponentTest, ReportsButtonsAndChoices) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 12, "padding": 20, "children": [
        {"kind": "button", "id": "play", "text": "Play", "variant": "primary"},
        {"kind": "checkbox", "id": "music", "text": "Music"},
        {"kind": "toggle", "id": "sound", "text": "Sound", "checked": true},
        {"kind": "radioGroup", "id": "level", "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}], "selected": "easy"},
        {"kind": "chip", "id": "tag", "text": "Wood", "removable": true}
    ]})");
    // clang-format on

    click(*gui, "play");
    click(*gui, "music");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"checked", true}}));
    click(*gui, "sound");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"checked", false}}));

    const math::Rect2D level = getBounds(*gui, "level");
    click({level.x + 20.0F, level.y + level.height * 0.75F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"selected", "hard"}}));
    click({level.x + 20.0F, level.y + level.height * 0.75F});

    const math::Rect2D tag = getBounds(*gui, "tag");
    click({tag.x + 10.0F, tag.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"selected", true}}));
    click({tag.getRight() - 6.0F, tag.getCenter().y});
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:click", "music:change", "sound:change", "level:change", "tag:change", "tag:remove"}));
}

TEST_F(ComponentTest, DragsSlidersAndTypesText) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "slider", "id": "volume", "width": 400, "min": 0, "max": 1},
        {"kind": "slider", "id": "stepped", "width": 400, "min": 0, "max": 10, "step": 5},
        {"kind": "textField", "id": "name", "maxLength": 4},
        {"kind": "numberField", "id": "count", "value": 2, "min": 0, "max": 3, "step": 2},
        {"kind": "filterField", "id": "search"}
    ]})");
    // clang-format on

    const math::Rect2D volume = getBounds(*gui, "volume");
    pointer(platform::Event::Type::MouseMove, {volume.x + 20.0F, volume.getCenter().y});
    frames();
    pointer(platform::Event::Type::MouseDown, {volume.x + 20.0F, volume.getCenter().y});
    frames();
    pointer(platform::Event::Type::MouseMove, {volume.x + volume.width * 0.75F, volume.getCenter().y});
    frames();
    pointer(platform::Event::Type::MouseUp, {volume.x + volume.width * 0.75F, volume.getCenter().y});
    frames(2);
    ASSERT_FALSE(events.empty());
    const double dragged = getLastEvent().value.at("value").get<double>();
    EXPECT_GT(dragged, 0.6);
    EXPECT_LT(dragged, 0.9);

    const math::Rect2D stepped = getBounds(*gui, "stepped");
    click({stepped.x + stepped.width * 0.6F, stepped.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"value", 5.0}}));

    click(*gui, "name");
    events.clear();
    type(U"abcdef");
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(getLastEvent().name, "submit");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"value", "abcd"}}));

    const math::Rect2D count = getBounds(*gui, "count");
    click({count.getRight() - count.height * 0.5F, count.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"value", 3.0}}));
    click({count.x + count.height * 0.5F, count.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"value", 1.0}}));

    gui->command(getUi().getContext(), "search", "focus", core::Json::object());
    frames(2);
    type(U"oak");
    const math::Rect2D search = getBounds(*gui, "search");
    click({search.getRight() - search.height * 0.3F, search.getCenter().y});
    EXPECT_EQ(getLastEvent().id, "search");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"value", ""}}));
    EXPECT_THROW(gui->command(getUi().getContext(), "count", "shake", core::Json::object()), std::invalid_argument);
}

// A person who only passes through a number field changes nothing, also when the field shows its number rounded.
TEST_F(ComponentTest, KeepsTheNumberOfAFieldThatNobodyTypesIn) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "numberField", "id": "count", "value": 2.5, "max": 9}, {"kind": "textField", "id": "name"}]})");
    click(*gui, "count");
    click(*gui, "name");
    frames(2);
    EXPECT_EQ(gui->getProperties("count")->at("value"), 2.5);
    EXPECT_EQ(std::ranges::count(getEventNames(), "count:change"), 0);
}

TEST_F(ComponentTest, SelectsInContainersAndCollections) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "tabs", "id": "tabs", "items": [{"id": "one", "text": "Same"}, {"id": "two", "text": "Same"}], "children": [{"kind": "label", "text": "1"}, {"kind": "label", "text": "2"}]},
        {"kind": "list", "id": "list", "items": [{"id": "a", "text": "Alpha"}, {"id": "b", "text": "Beta"}]},
        {"kind": "tree", "id": "tree", "items": [{"id": "root", "text": "Root", "children": [{"id": "leaf", "text": "Leaf"}]}]},
        {"kind": "table", "id": "table", "columns": [{"text": "Name"}], "rows": [{"id": "r1", "cells": ["Ana"]}, {"id": "r2", "cells": ["Bia"]}]},
        {"kind": "splitter", "id": "split", "height": 60, "children": [{"kind": "spacer"}, {"kind": "spacer"}]}
    ]})");
    // clang-format on
    const float row = getUi().getTheme().getMetric(Theme::Metric::ListRowHeight);

    const math::Rect2D tabs = getBounds(*gui, "tabs");
    const float tab = Typography::measure(getUi().getContext(), Theme::Font::Button, "Same").x + getUi().getTheme().getMetric(Theme::Metric::TabPaddingX) * 2.0F;
    click({tabs.x + tab * 1.5F, tabs.y + 10.0F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"selected", "two"}}));

    const math::Rect2D list = getBounds(*gui, "list");
    click({list.getCenter().x, list.y + row * 1.5F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"item", "b"}, {"clicks", 1}}));

    math::Rect2D tree = getBounds(*gui, "tree");
    click({tree.x + getUi().getTheme().getMetric(Theme::Metric::IconSize) * 0.5F, tree.y + row * 0.5F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"item", "root"}, {"expanded", true}}));
    tree = getBounds(*gui, "tree");
    click({tree.getCenter().x, tree.y + row * 1.5F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"item", "leaf"}, {"clicks", 1}}));

    const math::Rect2D table = getBounds(*gui, "table");
    click({table.getCenter().x, table.y + row * 0.75F + row * 1.5F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"item", "r2"}, {"clicks", 1}}));

    const math::Rect2D split = getBounds(*gui, "split");
    pointer(platform::Event::Type::MouseMove, split.getCenter());
    frames();
    pointer(platform::Event::Type::MouseDown, split.getCenter());
    frames();
    pointer(platform::Event::Type::MouseMove, {split.x + split.width * 0.25F, split.getCenter().y});
    frames();
    pointer(platform::Event::Type::MouseUp, {split.x + split.width * 0.25F, split.getCenter().y});
    frames(2);
    EXPECT_EQ(getLastEvent().name, "resize");
    EXPECT_LT(getLastEvent().value.at("sizes").at(0).get<double>(), 0.4);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"tabs:change", "list:select", "tree:toggle", "tree:select", "table:select", "split:resize"}));

    for (const double width : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(), 1e300}) {
        core::Json columns = core::Json::array();
        columns.push_back({{"width", width}});
        EXPECT_THROW(gui->set("table", {{"columns", columns}}), std::invalid_argument) << width;
    }
}

TEST_F(ComponentTest, RunsDialogsAndPopups) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "dialog", "id": "quit", "title": "Quit?", "buttons": [{"id": "no", "text": "Stay"}, {"id": "yes", "text": "Quit"}]},
        {"kind": "combo", "id": "size", "width": 300, "items": [{"id": "small", "text": "Small"}, {"id": "large", "text": "Large"}]},
        {"kind": "menuButton", "id": "menu", "text": "Menu", "items": [{"id": "save", "text": "Save"}]}
    ]})");
    // clang-format on
    frames(2);
    key(input::Key::Enter);
    frames(2);
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(getLastEvent().id, "quit");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"button", "yes"}}));

    const float padding = getUi().getTheme().getMetric(Theme::Metric::MenuPadding);
    const Theme& theme = getUi().getTheme();
    const float item = std::max(theme.getMetric(Theme::Metric::ListRowHeight) * 0.75F, theme.getMetric(Theme::Metric::ControlHeight));
    const math::Rect2D size = getBounds(*gui, "size");
    click(size.getCenter());
    click({size.x + padding + 20.0F, size.getBottom() + 4.0F + padding + item * 0.5F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"selected", "small"}}));

    const math::Rect2D menu = getBounds(*gui, "menu");
    click(menu.getCenter());
    click({menu.x + padding + 20.0F, menu.getBottom() + 4.0F + padding + item * 0.5F});
    EXPECT_EQ(getLastEvent().value, (core::Json{{"item", "save"}}));
}

// A menu whose node stops drawing closes, so it no longer keeps the pointer and cancel from the rest of the UI.
TEST_F(ComponentTest, ClosesThePopupsOfNodesThatStopDrawing) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "play", "text": "Play"},
        {"kind": "menuButton", "id": "menu", "text": "Menu", "items": [{"id": "save", "text": "Save"}]}
    ]})");
    // clang-format on
    frames(2);
    click(*gui, "menu");
    ASSERT_TRUE(getEngine().isBackCaptured());
    gui->set("menu", {{"visible", false}});
    frames(2);
    EXPECT_FALSE(getEngine().isBackCaptured());
    click(*gui, "play");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:click"}));

    gui->set("menu", {{"visible", true}});
    frames(2);
    click(*gui, "menu");
    ASSERT_TRUE(getEngine().isBackCaptured());
    gui->setVisible(false);
    frames(2);
    EXPECT_FALSE(getEngine().isBackCaptured());

    gui->setVisible(true);
    frames(2);
    click(*gui, "menu");
    ASSERT_TRUE(getEngine().isBackCaptured());
    getUi().unmount(*gui);
    frames(2);
    EXPECT_FALSE(getEngine().isBackCaptured());
}

// An empty scroll takes no room, so the pointer reaches what lies under it.
TEST_F(ComponentTest, LetsThePointerThroughAnEmptyScroll) {
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "play", "text": "Play", "align": "stretch"}, {"kind": "scroll", "align": "start"}]})");
    click(*gui, "play");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:click"}));
}

TEST_F(ComponentTest, ScrollsAScrollToAnOffsetOrANodeOnCommand) {
    core::Json lines = core::Json::array();
    for (int index = 1; index <= 100; ++index) {
        lines.push_back({{"kind", "label"}, {"id", "line-" + std::to_string(index)}, {"text", "Line " + std::to_string(index)}});
    }

    const core::Json tree = {{"kind", "scroll"}, {"id", "log"}, {"children", {{{"kind", "column"}, {"gap", 0}, {"children", lines}}}}};
    auto gui = mount(tree.dump());
    Context& context = getUi().getContext();
    const auto distance = [&](const std::string& id) { return getBounds(*gui, id).y - getBounds(*gui, "log").y; };

    const float offset = distance("line-11");
    gui->command(context, "log", "scrollTo", {{"offset", offset}, {"animated", false}});
    frames(2);
    EXPECT_NEAR(distance("line-11"), 0.0F, 1.0F);

    // A smooth scroll to a node aligns it with the view over a few frames.
    gui->command(context, "log", "scrollTo", {{"node", "line-30"}, {"align", "start"}});
    frames();
    EXPECT_GT(distance("line-30"), 1.0F);
    frames(120);
    EXPECT_NEAR(distance("line-30"), 0.0F, 1.0F);

    // A node that shows whole stays where it is with the nearest alignment.
    gui->command(context, "log", "scrollTo", {{"node", "line-31"}});
    frames(2);
    EXPECT_NEAR(distance("line-30"), 0.0F, 1.0F);
    gui->command(context, "log", "scrollTo", {{"node", "line-20"}, {"align", "center"}, {"animated", false}});
    frames(2);
    EXPECT_NEAR(distance("line-20"), (getBounds(*gui, "log").height - getBounds(*gui, "line-20").height) * 0.5F, 1.0F);
    gui->command(context, "log", "scrollTo", {{"node", "line-1"}, {"animated", false}});
    frames(2);
    EXPECT_NEAR(distance("line-1"), 0.0F, 1.0F);

    EXPECT_EQ(test::Failure::describe([&] { gui->command(context, "log", "scrollTo", core::Json::object()); }), "The \"scrollTo\" command of a \"scroll\" takes a table with either \"node\" or \"offset\".");
    EXPECT_EQ(test::Failure::describe([&] { gui->command(context, "log", "scrollTo", {{"node", "line-1"}, {"offset", 0}}); }), "The \"scrollTo\" command of a \"scroll\" takes a table with either \"node\" or \"offset\".");
    EXPECT_EQ(test::Failure::describe([&] { gui->command(context, "log", "scrollTo", {{"node", "line-999"}}); }), "The scroll \"log\" holds no node with the id \"line-999\".");
    EXPECT_EQ(test::Failure::describe([&] { gui->command(context, "log", "scrollTo", {{"offset", 10}, {"speed", 2}}); }), "Unknown key \"speed\" in the \"scrollTo\" command of a \"scroll\".");
    EXPECT_EQ(test::Failure::describe([&] { gui->command(context, "log", "scrollTo", {{"node", "line-2"}, {"align", "middle"}}); }), "The property \"align\" of a \"scroll\" must be \"nearest\", \"start\", \"center\" or \"end\".");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentTest, RefusesTableRowsWithMoreCellsThanColumns) {
    auto gui = mount(R"({"kind": "table", "id": "scores", "columns": [{"text": "Name"}, {"text": "Score"}], "rows": [{"id": "ana", "cells": ["Ana", 12]}, {"id": "bia", "cells": ["Bia"]}]})");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("scores", {{"columns", {{{"text", "Name"}}}}}); }), "The property \"columns\" of a \"table\" gives the row \"ana\" 2 cells for 1 columns.");
    EXPECT_EQ(test::Failure::describe([&] { gui->set("scores", {{"rows", {{{"id", "leo"}, {"cells", {"Leo", 3, "extra"}}}}}}); }), "The property \"rows\" of a \"table\" gives the row \"leo\" 3 cells for 2 columns.");

    // A refused change keeps the columns and the rows the table had.
    const core::Json kept = gui->getProperties("scores").value();
    EXPECT_EQ(kept.at("columns").size(), 2U);
    EXPECT_EQ(kept.at("rows").size(), 2U);
    EXPECT_EQ(kept.at("rows").at(0).at("id"), "ana");
}

// Typing reports only numbers inside the range, and the end of the editing brings any other number into it. Text that is not a finite number changes nothing. The value shows centered, so a click on the field lands inside it and End moves the caret past it.
TEST_F(ComponentTest, CommitsTypedNumbersInsideTheRange) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "numberField", "id": "count", "value": 20, "min": 10, "max": 100}]})");
    // clang-format off
    const auto retype = [this, &gui](std::u32string_view text) {
        click(*gui, "count");
        key(input::Key::End);
        key(input::Key::Backspace);
        key(input::Key::Backspace);
        type(text);
    };
    // clang-format on
    retype(U"50");
    key(input::Key::Enter);
    retype(U"5");
    key(input::Key::Enter);
    retype(U"nan");
    key(input::Key::Enter);
    frames(3);
    ASSERT_EQ(getEventNames(), (std::vector<std::string>{"count:change", "count:change"}));
    EXPECT_EQ(events[0].value, (core::Json{{"value", 50.0}}));
    EXPECT_EQ(events[1].value, (core::Json{{"value", 10.0}}));
}

TEST_F(ComponentTest, MeasuresGridsWithTheGapsBetweenTheirColumns) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "grid", "id": "grid", "columns": 3, "gap": 20, "align": "start", "children": [
        {"kind": "spacer", "width": 100, "height": 10}, {"kind": "spacer", "width": 100, "height": 10}, {"kind": "spacer", "width": 100, "height": 10}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "grid").width, 340.0F);
}

// A horizontal scroll offers its child an unbounded width, where kinds that fill the width they get take the width of their content instead.
TEST_F(ComponentTest, GivesKindsThatFillTheirWidthAFiniteWidthInAHorizontalScroll) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "axis": "horizontal", "height": 800, "children": [{"kind": "column", "id": "content", "children": [
        {"kind": "list", "id": "list", "items": [{"id": "a", "text": "Alpha"}]},
        {"kind": "tree", "items": [{"id": "root", "text": "Root", "children": [{"id": "leaf", "text": "Leaf"}]}], "expanded": ["root"]},
        {"kind": "table", "columns": [{"text": "Name"}, {"text": "Score", "width": 120}], "rows": [{"id": "r1", "cells": ["Ana", 12]}]},
        {"kind": "accordion", "items": [{"id": "a", "text": "First"}], "expanded": ["a"], "children": [{"kind": "label", "text": "Answer"}]},
        {"kind": "carousel", "height": 100, "children": [{"kind": "label", "text": "Page"}]},
        {"kind": "grid", "columns": 2, "children": [{"kind": "list", "items": [{"id": "b", "text": "Beta"}]}, {"kind": "label", "text": "Cell"}]},
        {"kind": "splitter", "height": 60, "children": [{"kind": "list", "items": [{"id": "c", "text": "Gamma"}]}, {"kind": "label", "text": "Side"}]}
    ]}]})");
    // clang-format on
    const float width = getBounds(*gui, "content").width;
    EXPECT_GT(width, 0.0F);
    EXPECT_LT(width, 1000.0F);
    EXPECT_EQ(getBounds(*gui, "list").width, width);
}

// A section that closes shows in every frame in which the layout still keeps its room, so nothing flashes under the finger.
TEST_F(ComponentTest, DrawsASectionUntilItsRoomIsGone) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "accordion", "id": "questions", "items": [{"id": "a", "text": "First"}], "expanded": ["a"], "children": [{"kind": "label", "text": "Answer"}]},
        {"kind": "label", "id": "after", "text": "After"}
    ]})");
    // clang-format on
    frames(2);
    const float open = getBounds(*gui, "after").y;
    const math::Rect2D header = getBounds(*gui, "questions");
    pointer(platform::Event::Type::MouseMove, {header.getCenter().x, header.y + 8.0F});
    frames();
    pointer(platform::Event::Type::MouseDown, {header.getCenter().x, header.y + 8.0F});
    frames();
    pointer(platform::Event::Type::MouseUp, {header.getCenter().x, header.y + 8.0F});
    int shown = 0;
    for (int frame = 0; frame < 4; ++frame) {
        frames();
        if (getBounds(*gui, "after").y == open) {
            EXPECT_NO_THROW(static_cast<void>(test::UiFixture::findDrawnText(getUi(), "Answer"))) << frame;
            ++shown;
        }
    }

    EXPECT_LT(shown, 4);
    EXPECT_THROW(static_cast<void>(test::UiFixture::findDrawnText(getUi(), "Answer")), std::logic_error);
}

// On a dense screen, where a unit of the UI is three pixels, a handle follows the finger by pixels and not in steps of a whole unit.
TEST_F(ComponentTest, MovesTheHandleOfASplitterByPixels) {
    constexpr float kFactor = 3.0F;
    getUi().setScaling({.mode = Scaling::Mode::Design, .factor = kFactor});
    auto gui = mount(R"({"kind": "splitter", "width": 200, "height": 60, "children": [{"kind": "column", "id": "left"}, {"kind": "column", "id": "right"}]})");
    frames(2);
    const float before = getBounds(*gui, "left").width;
    const math::Vec2 handle{(getBounds(*gui, "left").getRight() + getBounds(*gui, "right").x) * 0.5F, getBounds(*gui, "left").getCenter().y};
    const math::Vec2 moved = handle + math::Vec2{10.4F, 0.0F};
    pointer(platform::Event::Type::MouseMove, handle * kFactor);
    frames();
    pointer(platform::Event::Type::MouseDown, handle * kFactor);
    frames();
    pointer(platform::Event::Type::MouseMove, moved * kFactor);
    frames(2);
    EXPECT_NEAR(getBounds(*gui, "left").width, before + 10.4F, 0.2F);
    pointer(platform::Event::Type::MouseUp, moved * kFactor);
    frames();
}

// A splitter measures its children at the shares of its width they draw at, and a stacked splitter makes room for both.
TEST_F(ComponentTest, MeasuresSplitterChildrenAtTheirShares) {
    const std::string text = "A long line of text that wraps across the half of the splitter it gets, several times over, before the other half starts.";
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "splitter", "id": "split", "children": [{"kind": "label", "id": "left", "text": ")" + text + R"("}, {"kind": "label", "text": "Short"}]},
        {"kind": "splitter", "axis": "vertical", "children": [{"kind": "label", "id": "top", "text": "Top"}, {"kind": "label", "id": "bottom", "text": "Bottom"}]}
    ]})");
    // clang-format on
    frames();
    Context& context = getUi().getContext();
    const float line = std::floor(Typography::getLineHeight(context, Theme::Font::Body));
    EXPECT_GE(getBounds(*gui, "split").height, Typography::measureParagraph(context, Theme::Font::Body, text, getBounds(*gui, "left").width).y);
    EXPECT_GE(getBounds(*gui, "top").height, line);
    EXPECT_GE(getBounds(*gui, "bottom").height, line);
}

// A number field shows every digit of a huge value, so its text reads back as the same number.
TEST_F(ComponentTest, ShowsEveryDigitOfAHugeNumber) {
    mount(R"({"kind": "column", "children": [{"kind": "numberField", "id": "big", "value": 1e80, "max": 1e81, "width": 900}]})");
    frames();
    const DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const auto found = std::ranges::find_if(drawn.texts, [](const DrawListPlayer::DrawnText& text) { return text.content.starts_with("1000"); });
    ASSERT_NE(found, drawn.texts.end());
    EXPECT_EQ(std::stod(found->content), 1e80);
}

// A text area wraps a line longer than its width between its words, and every line draws inside the field.
TEST_F(ComponentTest, WrapsTheLinesOfATextArea) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textArea", "id": "notes", "width": 400, "rows": 4, "value": "The tide rose over the harbor wall and the boats drifted toward the lighthouse at dusk."}]})");
    frames();
    const math::Rect2D field = getBounds(*gui, "notes");
    const DrawListPlayer::Drawn painted = test::UiFixture::inspect(getUi());
    bool drawn = false;
    for (const DrawListPlayer::DrawnText& text : painted.texts) {
        if (!text.content.starts_with("The tide")) {
            continue;
        }

        drawn = true;
        ASSERT_NE(text.family, nullptr);
        const std::shared_ptr<const text::Layout> laid = text.family->layout(text.content, text.style);
        EXPECT_GT(laid->lines.size(), 2U);

        for (const text::Layout::Line& line : laid->lines) {
            const math::Rect2D box = line.box.translated(text.origin);
            EXPECT_GE(box.x, field.x);
            EXPECT_LE(box.getRight(), field.getRight());
        }
    }

    EXPECT_TRUE(drawn);
}

// The actions of a form center on one line, so a link beside taller buttons stands on their middle line.
TEST_F(ComponentTest, CentersTheActionsOfASettingsFormOnOneLine) {
    // clang-format off
    auto gui = mount(R"({"kind": "settingsForm", "children": [
        {"kind": "settingsRow", "label": "Music", "children": [{"kind": "toggle"}]},
        {"kind": "settingsActions", "children": [{"kind": "button", "id": "defaults", "text": "Defaults", "variant": "link"}, {"kind": "button", "id": "cancel", "text": "Cancel"}, {"kind": "button", "id": "save", "text": "Save", "variant": "primary"}]}
    ]})");
    // clang-format on
    frames();
    const float middle = getBounds(*gui, "save").getCenter().y;
    EXPECT_NEAR(getBounds(*gui, "defaults").getCenter().y, middle, 1.0F);
    EXPECT_NEAR(getBounds(*gui, "cancel").getCenter().y, middle, 1.0F);
    EXPECT_LT(getBounds(*gui, "defaults").height, getBounds(*gui, "save").height);
}

// Actions that do not fit in one row stack across the width of the form, with the main action on top.
TEST_F(ComponentTest, StacksTheActionsOfANarrowSettingsForm) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "settingsForm", "id": "form", "width": 240, "children": [
        {"kind": "settingsActions", "children": [{"kind": "button", "id": "defaults", "text": "Restore the defaults", "variant": "link"}, {"kind": "button", "id": "cancel", "text": "Cancel"}, {"kind": "button", "id": "save", "text": "Save the settings", "variant": "primary"}]}
    ]}]})");
    // clang-format on
    frames();
    const math::Rect2D form = getBounds(*gui, "form");
    const math::Rect2D save = getBounds(*gui, "save");
    const math::Rect2D cancel = getBounds(*gui, "cancel");
    const math::Rect2D defaults = getBounds(*gui, "defaults");
    EXPECT_LT(save.getBottom(), cancel.y);
    EXPECT_LT(cancel.getBottom(), defaults.y);

    for (const math::Rect2D& action : {save, cancel, defaults}) {
        EXPECT_EQ(action.x, save.x);
        EXPECT_EQ(action.width, save.width);
        EXPECT_GE(action.x, form.x);
        EXPECT_LE(action.getRight(), form.getRight());
    }
}

// A theme without pictures of the stick draws its base as a ring around a guide ring, and its knob raised with a rim in the accent color.
TEST_F(ComponentTest, DrawsAFlatStickWithARaisedKnob) {
    mount(R"({"kind": "column", "children": [{"kind": "touchStick", "id": "stick", "action": "move", "radius": 100}]})");
    frames();
    const Theme& theme = getUi().getTheme();
    int rims = 0;
    int rings = 0;
    const DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    for (const graphics2d::Shape2D& shape : drawn.shapes) {
        rims += shape.borderColor == theme.getColor(Theme::Color::Accent) && shape.bounds.width == 90.0F ? 1 : 0;
        rings += shape.borderWidth > 0.0F && shape.bounds.width == 110.0F ? 1 : 0;
    }

    EXPECT_EQ(rims, 1);
    EXPECT_EQ(rings, 1);
}

TEST_F(ComponentTest, TouchControlsIgnoreFingersWhileDisabled) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 400, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120}
    ]})");
    // clang-format on
    const math::Rect2D stick = getBounds(*gui, "stick");
    const math::Rect2D attack = getBounds(*gui, "attack");
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();
    touch(platform::Event::Type::TouchBegan, 1, stick.getCenter() + math::Vec2{50.0F, 0.0F});
    touch(platform::Event::Type::TouchBegan, 2, attack.getCenter());
    frames(2);
    ASSERT_TRUE(controls.isButtonDown("attack"));

    gui->set("stick", {{"enabled", false}});
    gui->set("attack", {{"enabled", false}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));

    // Enabled again under the same fingers, the controls wait for new presses.
    gui->set("stick", {{"enabled", true}});
    gui->set("attack", {{"enabled", true}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release"}));
}

TEST_F(ComponentTest, PressesATouchButtonAgainForAFingerThatLiftsAndLandsWithinAFrame) {
    auto gui = mount(R"({"kind": "touchButton", "id": "attack", "action": "attack", "size": 120})");
    const math::Vec2 attack = getBounds(*gui, "attack").getCenter();
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();
    touch(platform::Event::Type::TouchBegan, 1, attack);
    frames(2);
    events.clear();

    touch(platform::Event::Type::TouchEnded, 1, attack);
    touch(platform::Event::Type::TouchBegan, 2, attack);
    frames(2);
    EXPECT_TRUE(controls.isButtonDown("attack"));
    EXPECT_TRUE(controls.isButtonPressed("attack"));
    EXPECT_TRUE(controls.isButtonReleased("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:release", "attack:press"}));
}

// Held touch controls set the same virtual input every frame without allocating, and let go of it once released.
TEST_F(ComponentTest, HoldsTouchControlsWithoutAllocating) {
    // clang-format off
    const auto measure = [this] {
        frames(5);
        const test::AllocationTracker tracker;
        frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure();

    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 400, "children": [
        {"kind": "touchStick", "id": "stick", "action": "moveTheCharacterAround", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "attack", "action": "attackTheNearestEnemy", "size": 120}
    ]})");
    // clang-format on
    const math::Rect2D stick = getBounds(*gui, "stick");
    const math::Rect2D attack = getBounds(*gui, "attack");
    touch(platform::Event::Type::TouchBegan, 1, stick.getCenter() + math::Vec2{50.0F, 0.0F});
    touch(platform::Event::Type::TouchBegan, 2, attack.getCenter());
    EXPECT_EQ(measure(), empty);

    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();
    EXPECT_TRUE(controls.isButtonDown("attackTheNearestEnemy"));
    EXPECT_GT(controls.getStick("moveTheCharacterAround").x, 0.0F);
    touch(platform::Event::Type::TouchEnded, 1, stick.getCenter() + math::Vec2{50.0F, 0.0F});
    touch(platform::Event::Type::TouchEnded, 2, attack.getCenter());
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("attackTheNearestEnemy"));
    EXPECT_EQ(controls.getStick("moveTheCharacterAround"), math::Vec2());
}

TEST_F(ComponentTest, SlideInButtonsTakeAFingerThatMovesOntoThem) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 40, "children": [
        {"kind": "touchButton", "id": "jump", "action": "jump", "size": 120, "slideIn": true},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120, "slideIn": true},
        {"kind": "touchButton", "id": "defend", "action": "defend", "size": 120}
    ]})");
    // clang-format on
    const math::Rect2D jump = getBounds(*gui, "jump");
    const math::Rect2D attack = getBounds(*gui, "attack");
    const math::Rect2D defend = getBounds(*gui, "defend");
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();

    // A thumb that lands on one button and slides onto the next presses the second and lets go of the first.
    touch(platform::Event::Type::TouchBegan, 1, jump.getCenter());
    frames(2);
    EXPECT_TRUE(controls.isButtonDown("jump"));
    touch(platform::Event::Type::TouchMoved, 1, attack.getCenter());
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("jump"));
    EXPECT_TRUE(controls.isButtonDown("attack"));

    // A button without sliding fingers waits for a finger that lands on it.
    touch(platform::Event::Type::TouchMoved, 1, defend.getCenter());
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_FALSE(controls.isButtonDown("defend"));
    touch(platform::Event::Type::TouchEnded, 1, defend.getCenter());
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"jump:press", "jump:release", "attack:press", "attack:release"}));
}

TEST_F(ComponentTest, DrivesVirtualControlsWithSeveralFingers) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 400, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120}
    ]})");
    // clang-format on
    const math::Rect2D stick = getBounds(*gui, "stick");
    const math::Rect2D attack = getBounds(*gui, "attack");
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();

    touch(platform::Event::Type::TouchBegan, 1, stick.getCenter() + math::Vec2{50.0F, 0.0F});
    touch(platform::Event::Type::TouchBegan, 2, attack.getCenter());
    frames(2);
    EXPECT_NEAR(controls.getStick("move").x, 0.5F, 0.01F);
    EXPECT_TRUE(controls.isButtonDown("attack"));
    EXPECT_TRUE(getUi().isUsingPointer(1));
    EXPECT_TRUE(getUi().isUsingPointer(2));
    EXPECT_FALSE(getUi().isUsingPointer());

    touch(platform::Event::Type::TouchMoved, 1, stick.getCenter() + math::Vec2{0.0F, -300.0F});
    frames(2);
    EXPECT_NEAR(controls.getStick("move").y, -1.0F, 0.01F);

    touch(platform::Event::Type::TouchEnded, 1, stick.getCenter());
    touch(platform::Event::Type::TouchEnded, 2, attack.getCenter());
    frames(2);
    EXPECT_EQ(controls.getStick("move"), math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release"}));
}

TEST_F(ComponentTest, PlacesTheRingOfAStickByItsMode) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 100, "children": [
        {"kind": "touchStick", "id": "fixed", "action": "walk", "radius": 50, "deadZone": 0, "width": 400, "height": 400},
        {"kind": "touchStick", "id": "floating", "action": "aim", "mode": "floating", "radius": 50, "deadZone": 0, "width": 400, "height": 400},
        {"kind": "touchStick", "id": "following", "action": "look", "mode": "following", "radius": 50, "deadZone": 0, "width": 400, "height": 400}
    ]})");
    // clang-format on
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();
    const math::Vec2 start{100.0F, 200.0F};

    // Three fingers land at the same spot of each area and move by the same amount, so each mode shows in the vector it reports.
    for (const auto& [finger, id] : {std::pair{1U, "fixed"}, std::pair{2U, "floating"}, std::pair{3U, "following"}}) {
        touch(platform::Event::Type::TouchBegan, finger, getBounds(*gui, id).getMin() + start);
    }

    frames(2);
    EXPECT_NEAR(controls.getStick("walk").x, -1.0F, 0.01F);
    EXPECT_EQ(controls.getStick("aim"), math::Vec2());
    EXPECT_EQ(controls.getStick("look"), math::Vec2());

    // A finger far past the ring pulls a following ring after it, so moving back reads from the new center.
    for (const auto& [finger, id] : {std::pair{2U, "floating"}, std::pair{3U, "following"}}) {
        touch(platform::Event::Type::TouchMoved, finger, getBounds(*gui, id).getMin() + start + math::Vec2{150.0F, 0.0F});
    }

    frames(2);
    EXPECT_NEAR(controls.getStick("aim").x, 1.0F, 0.01F);
    EXPECT_NEAR(controls.getStick("look").x, 1.0F, 0.01F);

    for (const auto& [finger, id] : {std::pair{2U, "floating"}, std::pair{3U, "following"}}) {
        touch(platform::Event::Type::TouchMoved, finger, getBounds(*gui, id).getMin() + start + math::Vec2{100.0F, 0.0F});
    }

    frames(2);
    EXPECT_NEAR(controls.getStick("aim").x, 1.0F, 0.01F);
    EXPECT_NEAR(controls.getStick("look").x, 0.0F, 0.01F);

    // A following ring stays inside the area of its stick.
    touch(platform::Event::Type::TouchMoved, 3, getBounds(*gui, "following").getMin() + math::Vec2{900.0F, 200.0F});
    frames(2);
    touch(platform::Event::Type::TouchMoved, 3, getBounds(*gui, "following").getMin() + math::Vec2{400.0F, 200.0F});
    frames(2);
    EXPECT_NEAR(controls.getStick("look").x, 0.0F, 0.01F);
    EXPECT_THROW(gui->set("fixed", {{"mode", "drifting"}}), std::invalid_argument);
}

TEST_F(ComponentTest, TouchControlsLetGoWhenTheyStopDrawing) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 400, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120}
    ]})");
    // clang-format on
    const math::Rect2D stick = getBounds(*gui, "stick");
    const math::Rect2D attack = getBounds(*gui, "attack");
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();

    touch(platform::Event::Type::TouchBegan, 1, stick.getCenter() + math::Vec2{50.0F, 0.0F});
    touch(platform::Event::Type::TouchBegan, 2, attack.getCenter());
    frames(2);
    ASSERT_TRUE(controls.isButtonDown("attack"));
    gui->set("stick", {{"visible", false}});
    gui->set("attack", {{"visible", false}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release"}));

    // Shown again under the same fingers, the controls wait for new presses, and moving or lifting the old fingers does nothing.
    gui->set("stick", {{"visible", true}});
    gui->set("attack", {{"visible", true}});
    frames(2);
    touch(platform::Event::Type::TouchMoved, 1, stick.getCenter() + math::Vec2{0.0F, 80.0F});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    touch(platform::Event::Type::TouchEnded, 1, stick.getCenter());
    touch(platform::Event::Type::TouchEnded, 2, attack.getCenter());
    frames(2);
    EXPECT_EQ(getEventNames().size(), 2U);

    touch(platform::Event::Type::TouchBegan, 3, attack.getCenter());
    frames(2);
    gui->setVisible(false);
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release", "attack:press", "attack:release"}));
}

TEST_F(ComponentTest, TouchControlsLetGoWhenTheUiStops) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 400, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120}
    ]})");
    // clang-format on
    input::VirtualInput& controls = getEngine().getService<input::VirtualInput>();
    touch(platform::Event::Type::TouchBegan, 1, getBounds(*gui, "stick").getCenter() + math::Vec2{50.0F, 0.0F});
    touch(platform::Event::Type::TouchBegan, 2, getBounds(*gui, "attack").getCenter());
    frames(2);
    ASSERT_TRUE(controls.isButtonDown("attack"));

    getUi().stop(getEngine());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(controls.getStick("move"), math::Vec2());
}

TEST_F(ComponentTest, KeepsMouseClicksOnTheInterfaceFromActions) {
    getEngine().getService<input::ActionMaps>().getDefault()->load(core::Json::parse(R"({"actions": [{"name": "attack", "type": "button", "bindings": ["mouse:left", "virtual:attack"]}]})"));
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "pause", "text": "Pause", "align": "start"}]})");
    const math::Vec2 button = getBounds(*gui, "pause").getCenter();

    pointer(platform::Event::Type::MouseMove, button);
    frames(2);
    pointer(platform::Event::Type::MouseDown, button);
    frames();
    EXPECT_TRUE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_FALSE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("attack"));
    pointer(platform::Event::Type::MouseUp, button);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"pause:click"}));

    pointer(platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    pointer(platform::Event::Type::MouseDown, {1500.0F, 900.0F});
    frames();
    EXPECT_FALSE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_TRUE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("attack"));
    pointer(platform::Event::Type::MouseUp, {1500.0F, 900.0F});
    frames();

    // Virtual buttons keep driving actions while the interface owns the pointer.
    pointer(platform::Event::Type::MouseMove, button);
    frames(2);
    getEngine().getService<input::VirtualInput>().setButton("attack", true);
    frames();
    EXPECT_TRUE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_TRUE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("attack"));
}

TEST_F(ComponentTest, KeepsAMousePressWithTheSideThatTookItUntilItIsReleased) {
    getEngine().getService<input::ActionMaps>().getDefault()->load(core::Json::parse(R"({"actions": [{"name": "attack", "type": "button", "bindings": ["mouse:left"]}]})"));
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200, "align": "start"}]})");
    const math::Vec2 card = getBounds(*gui, "card").getCenter();

    // A drag that starts in the game keeps its action down while it crosses the interface.
    pointer(platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    pointer(platform::Event::Type::MouseDown, {1500.0F, 900.0F});
    frames();
    ASSERT_TRUE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("attack"));
    pointer(platform::Event::Type::MouseMove, card);
    frames(2);
    EXPECT_TRUE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_TRUE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("attack"));
    EXPECT_FALSE(getEngine().getService<input::ActionMaps>().getDefault()->isPressed("attack"));
    pointer(platform::Event::Type::MouseUp, card);
    frames(2);

    // A press on the interface stays with it when the pointer leaves.
    pointer(platform::Event::Type::MouseDown, card);
    frames();
    pointer(platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    EXPECT_FALSE(getEngine().getService<input::Input>().isPointerCaptured());
    EXPECT_FALSE(getEngine().getService<input::ActionMaps>().getDefault()->isDown("attack"));
}

TEST_F(ComponentTest, FocusesChipsAndRadioGroups) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "chip", "id": "tag", "text": "Wood"},
        {"kind": "radioGroup", "id": "level", "items": [{"id": "easy", "text": "Easy", "enabled": false}, {"id": "hard", "text": "Hard"}]}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "tag", "focus", core::Json::object());
    frames(2);
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(getLastEvent().id, "tag");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"selected", true}}));

    gui->command(getUi().getContext(), "level", "focus", core::Json::object());
    frames(2);
    key(input::Key::Enter);
    frames();
    EXPECT_EQ(getLastEvent().id, "level");
    EXPECT_EQ(getLastEvent().value, (core::Json{{"selected", "hard"}}));
}

TEST_F(ComponentTest, ShowsTheTextAreaPlaceholderWhileEmpty) {
    auto gui = mount(R"({"kind": "textArea", "id": "notes", "rows": 3, "placeholder": "Write here"})");
    const int shown = countDrawn();
    gui->set("notes", {{"placeholder", ""}});
    const int none = countDrawn();
    EXPECT_GT(shown, none);

    // Typed text replaces the placeholder.
    gui->set("notes", {{"placeholder", "Write here"}, {"value", "Day one"}});
    const int typed = countDrawn();
    gui->set("notes", {{"placeholder", ""}});
    EXPECT_EQ(countDrawn(), typed);
}

TEST_F(ComponentTest, KeepsASliderValueOffItsStepUntilThePlayerMovesIt) {
    auto gui = mount(R"({"kind": "slider", "id": "volume", "width": 400, "value": 0.3499999940395355, "step": 0.05})");
    frames(3);
    EXPECT_TRUE(events.empty());

    // A value the player moves lands on the step.
    const math::Rect2D volume = getBounds(*gui, "volume");
    click({volume.x + volume.width * 0.8F, volume.getCenter().y});
    ASSERT_EQ(getEventNames(), (std::vector<std::string>{"volume:change"}));
    const double value = getLastEvent().value.at("value").get<double>();
    EXPECT_NEAR(value / 0.05, std::round(value / 0.05), 1e-9);
}

// A slider without a step keeps the digits that its decimals show, however small its range.
TEST_F(ComponentTest, DragsASliderOverASmallRangeToEveryDigit) {
    auto gui = mount(R"({"kind": "slider", "id": "volume", "width": 400, "min": 0, "max": 0.001, "decimals": 6})");
    const math::Rect2D volume = getBounds(*gui, "volume");
    click({volume.x + volume.width * 0.37F, volume.getCenter().y});
    ASSERT_EQ(getEventNames(), (std::vector<std::string>{"volume:change"}));
    const double value = getLastEvent().value.at("value").get<double>();
    EXPECT_GT(value, 0.0);
    EXPECT_LT(value, 0.001);
    EXPECT_GT(std::fabs(value * 1e4 - std::round(value * 1e4)), 1e-6);
}

// Left and right land on the step as well, the shown value takes the room of the wider end of the track, and the ends stay finite numbers a drag moves between.
TEST_F(ComponentTest, StepsSlidersWithTheKeyboardAndBoundsTheirEnds) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "slider", "id": "volume", "width": 400, "value": 0.33, "step": 0.05},
        {"kind": "slider", "id": "depth", "width": 400, "min": -1000, "max": 0, "value": -1000, "showValue": true, "decimals": 0}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "volume", "focus", core::Json::object());
    frames(2);
    key(input::Key::Right);
    key(input::Key::Right);
    ASSERT_FALSE(events.empty());
    const double value = getLastEvent().value.at("value").get<double>();
    EXPECT_NEAR(value / 0.05, std::round(value / 0.05), 1e-9);

    events.clear();
    const float label = Typography::measure(getUi().getContext(), Theme::Font::Body, "-1000").x + getUi().getTheme().getMetric(Theme::Metric::ItemSpacing);
    const math::Rect2D depth = getBounds(*gui, "depth");
    click({depth.getRight() - label * 0.5F, depth.getCenter().y});
    EXPECT_TRUE(events.empty());

    EXPECT_THROW(gui->set("volume", {{"min", -1e300}}), std::invalid_argument);
    EXPECT_THROW(gui->set("depth", {{"max", 1e16}}), std::invalid_argument);
}

// A growing child of a row measures at the width it draws at, so its wrapped text reports every line and the node below starts after the row, also through a column and a nested row.
TEST_F(ComponentTest, MeasuresGrowingChildrenOfRowsAtTheirShare) {
    const std::string text = "A long line of text that wraps across the narrow middle of the row, several times over, before the row ends and the next node starts.";
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "card", "children": [
        {"kind": "row", "id": "row", "children": [
            {"kind": "button", "text": "Back"},
            {"kind": "column", "grow": 1, "children": [{"kind": "label", "id": "long", "text": ")" + text + R"("}]},
            {"kind": "button", "text": "Wide", "width": 1400}
        ]},
        {"kind": "label", "id": "below", "text": "Below"},
        {"kind": "row", "children": [
            {"kind": "button", "text": "Left", "width": 700},
            {"kind": "row", "grow": 1, "children": [{"kind": "column", "grow": 1, "children": [{"kind": "label", "id": "nested", "text": ")" + text + R"("}]}]}
        ]},
        {"kind": "label", "id": "last", "text": "Last"}
    ]}]})");
    // clang-format on
    frames();
    const float line = Typography::getLineHeight(getUi().getContext(), Theme::Font::Body);
    EXPECT_GE(getBounds(*gui, "long").height, line * 3.0F);
    EXPECT_GE(getBounds(*gui, "below").y, getBounds(*gui, "long").getBottom());
    EXPECT_GE(getBounds(*gui, "nested").height, line * 2.0F);
    EXPECT_GE(getBounds(*gui, "last").y, getBounds(*gui, "nested").getBottom());
}

// A growing child starts from nothing and takes the room its parent leaves, so a growing scroll stays inside a panel that fills the screen, while a container of its own size still fits the content of its growing children.
TEST_F(ComponentTest, GrowsChildrenIntoTheRoomTheirParentLeaves) {
    std::string rows;
    for (int index = 0; index < 60; ++index) {
        rows += std::string(index == 0 ? "" : ", ") + R"({"kind": "label", "text": "Row )" + std::to_string(index) + R"("})";
    }

    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "panel", "id": "panel", "grow": 1, "children": [
        {"kind": "label", "text": "Title"},
        {"kind": "scroll", "id": "list", "grow": 1, "children": [{"kind": "column", "children": [)" + rows + R"(]}]}
    ]}]})");
    // clang-format on
    frames();
    EXPECT_EQ(getBounds(*gui, "panel").getBottom(), 1080.0F);
    EXPECT_LE(getBounds(*gui, "list").getBottom(), getBounds(*gui, "panel").getBottom());
    EXPECT_GT(getBounds(*gui, "list").height, 600.0F);

    getUi().unmount(*gui);
    gui = mount(R"({"kind": "column", "children": [{"kind": "card", "id": "card", "children": [{"kind": "label", "id": "first", "grow": 1, "text": "One"}, {"kind": "label", "id": "second", "grow": 3, "text": "Two\nlines"}]}]})");
    frames();
    const float line = Typography::getLineHeight(getUi().getContext(), Theme::Font::Body);
    EXPECT_GE(getBounds(*gui, "first").height, line);
    EXPECT_GE(getBounds(*gui, "second").height, line * 2.0F);
    EXPECT_LE(getBounds(*gui, "second").getBottom(), getBounds(*gui, "card").getBottom());
}

TEST_F(ComponentTest, AcceptsEmptyObjectsAsEmptyLists) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "list", "id": "list", "items": {}},
        {"kind": "tree", "items": [{"id": "root", "text": "Root", "children": {}}], "expanded": {}},
        {"kind": "table", "columns": {}, "rows": [{"id": "r1", "cells": {}}]},
        {"kind": "dialog", "buttons": {}}
    ]})");
    // clang-format on
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_THROW(gui->set("list", core::Json::parse(R"({"items": {"id": "a"}})")), std::invalid_argument);

    try {
        gui->set("list", core::Json::parse(R"({"items": [{"id": "a"}, {"id": "a"}]})"));
        FAIL() << "A repeated item id was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The property \"items\" of a \"list\" uses the item id \"a\" more than once.");
    }
}

TEST_F(ComponentTest, LetsThePointerThroughEmptySpace) {
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200, "align": "start"}]})");
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "card").getCenter());
    frames(2);
    EXPECT_TRUE(getUi().isUsingPointer());
    pointer(platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    EXPECT_FALSE(getUi().isUsingPointer());
    EXPECT_FALSE(getUi().isUsingKeyboard());

    EXPECT_TRUE(getUi().unmount(*gui));
    EXPECT_FALSE(getUi().unmount(*gui));
    EXPECT_FALSE(getUi().isMounted(*gui));
}

} // namespace haylen::ui
