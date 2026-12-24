#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionSource.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaComponentFixture.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"
#include "ui/Typography.hpp"

namespace haylen::lua::ui {

class ComponentTest : public ::testing::Test, public test::LuaComponentFixture {
  protected:
    // A sound of a tenth of a second for the views that play one.
    ComponentTest() : LuaComponentFixture({{"content/audio/tone.wav", test::TestFiles::toText(test::TestFiles::wav(48000, 1, std::vector<float>(4800, 0.25F)))}, {"content/videos/clip.mp4", "not a real video"}, {"content/art/photo.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0xFF336699))}}) {}

    // Mounts a node of a kind of a script that paints, runs a frame and returns the error that its paint stopped the app with, which it clears.
    std::string paintError(std::string_view kind) {
        getLuaFixture().runLua(std::format("failing = ui.mount(ui.{}{{}}, {{placement = 'screen'}})", kind));
        frames(1);
        const haylen::core::AppError* error = getEngine().getError();
        const std::string message = error != nullptr ? error->what() : "no error";
        EXPECT_TRUE(getEngine().clearError());
        getLuaFixture().runLua("failing:close()");
        return message;
    }

    // The bounds of the shape that the GUIs drew last in a color, as `0xRRGGBBAA`.
    std::optional<haylen::math::Rect2D> findShape(std::uint32_t color) {
        const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
        const auto shape = std::ranges::find_if(drawn.shapes, [color](const haylen::graphics2d::Shape2D& candidate) { return candidate.color == haylen::math::Color::fromHex(color); });
        return shape != drawn.shapes.end() ? std::optional(shape->bounds) : std::nullopt;
    }
};

TEST_F(ComponentTest, DrawsEveryKind) {
    // clang-format off
    mount(R"({"kind": "scroll", "height": 1080, "children": [{"kind": "column", "padding": 16, "children": [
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
    EXPECT_GT(getEngine().getService<haylen::graphics2d::Renderer2D>().getStats().instances, 0U);
}

// The constructors of Lua make the nodes of the layout, form and status kinds, which the GUI builds and lays out like the nodes of a file.
TEST_F(ComponentTest, LaysOutTheNodesThatTheConstructorsOfLuaMake) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        made = ui.mount(ui.scroll{height = 1080, ui.column{padding = 16,
            ui.sectionTitle{id = 'title', text = 'Audio'},
            ui.emptyState{id = 'empty', title = 'Nothing here', message = 'Chop some trees'},
            ui.grid{id = 'grid', columns = 3, ui.badge{id = 'badge', text = 'New', tone = 'accent', solid = true}, ui.statusIndicator{id = 'status', text = 'Online'}, ui.avatar{id = 'avatar', name = 'Ana Souza'}},
            ui.stack{id = 'stack', height = 80, ui.panel{}, ui.label{text = 'Over', align = 'center'}},
            ui.divider{id = 'divider'},
            ui.filterField{id = 'filter', value = 'wood'},
            ui.chip{id = 'chip', text = 'Chip', selected = true},
            ui.tabs{id = 'tabs', items = {{id = 'one', text = 'One'}, {id = 'two', text = 'Two'}}, ui.label{text = 'First'}, ui.label{text = 'Second'}},
            ui.settingsForm{id = 'form', ui.settingsRow{id = 'row', label = 'Fullscreen', ui.toggle{}}, ui.settingsActions{id = 'actions', ui.button{text = 'Save', variant = 'primary'}}},
            ui.safeArea{id = 'safe', ui.spacer{height = 10}},
            ui.touchButton{id = 'touch', action = 'jump', text = 'A', size = 80},
        }}, {placement = 'screen'})
    )");
    // clang-format on
    frames(3);

    ASSERT_EQ(getEngine().getError(), nullptr) << getEngine().getError()->what();
    // clang-format off
    EXPECT_EQ(script.lua(R"(
        local laid = {}
        for _, node in ipairs(made:inspect()) do
            if node.id and (node.measured.width > 0 or node.measured.height > 0) then laid[node.id] = node.kind end
        end
        local kinds = {}
        for _, id in ipairs({'title', 'empty', 'grid', 'badge', 'status', 'avatar', 'stack', 'divider', 'filter', 'chip', 'tabs', 'form', 'row', 'actions', 'safe', 'touch'}) do
            kinds[#kinds + 1] = tostring(laid[id])
        end
        return table.concat(kinds, ',')
    )"), "sectionTitle,emptyState,grid,badge,statusIndicator,avatar,stack,divider,filterField,chip,tabs,settingsForm,settingsRow,settingsActions,safeArea,touchButton");
    // clang-format on
}

TEST_F(ComponentTest, WrapsTextTheSameWayAtItsMeasuredWidth) {
    frames();
    const std::string text = "Thrusts push enemies away. Special charges ahead, and every word must stay on its measured line.";
    for (const haylen::ui::Theme::Font font : {haylen::ui::Theme::Font::Body, haylen::ui::Theme::Font::Caption, haylen::ui::Theme::Font::Heading}) {
        for (float width = 120.0F; width < 900.0F; width += 7.0F) {
            const haylen::math::Vec2 measured = haylen::ui::Typography::measureParagraph(getUi().getContext(), font, text, width);
            haylen::ui::Context& context = getUi().getContext();
            const float wrapped = std::max(width, haylen::ui::Typography::layout(context, font, text, haylen::ui::Typography::getStyle(context, font, width))->minimumWidth);
            const auto drawn = haylen::ui::Typography::layout(context, font, text, haylen::ui::Typography::getStyle(context, font, measured.x));
            EXPECT_EQ(drawn->lines.size(), haylen::ui::Typography::layout(context, font, text, haylen::ui::Typography::getStyle(context, font, wrapped))->lines.size()) << width;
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
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"checked", true}}));
    click(*gui, "sound");
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"checked", false}}));

    const haylen::math::Rect2D level = getBounds(*gui, "level");
    click({level.x + 20.0F, level.y + level.height * 0.75F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", "hard"}}));
    click({level.x + 20.0F, level.y + level.height * 0.75F});

    const haylen::math::Rect2D tag = getBounds(*gui, "tag");
    click({tag.x + 10.0F, tag.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"selected", true}}));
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

    const haylen::math::Rect2D volume = getBounds(*gui, "volume");
    pointer(haylen::platform::Event::Type::MouseMove, {volume.x + 20.0F, volume.getCenter().y});
    frames();
    pointer(haylen::platform::Event::Type::MouseDown, {volume.x + 20.0F, volume.getCenter().y});
    frames();
    pointer(haylen::platform::Event::Type::MouseMove, {volume.x + volume.width * 0.75F, volume.getCenter().y});
    frames();
    pointer(haylen::platform::Event::Type::MouseUp, {volume.x + volume.width * 0.75F, volume.getCenter().y});
    frames(2);
    ASSERT_FALSE(events.empty());
    const double dragged = getLastEvent().value.at("value").get<double>();
    EXPECT_GT(dragged, 0.6);
    EXPECT_LT(dragged, 0.9);

    const haylen::math::Rect2D stepped = getBounds(*gui, "stepped");
    click({stepped.x + stepped.width * 0.6F, stepped.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", 5.0}}));

    click(*gui, "name");
    events.clear();
    type(U"abcdef");
    key(haylen::input::Key::Enter);
    frames();
    EXPECT_EQ(getLastEvent().name, "submit");
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", "abcd"}}));

    const haylen::math::Rect2D count = getBounds(*gui, "count");
    click({count.getRight() - count.height * 0.5F, count.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", 3.0}}));
    click({count.x + count.height * 0.5F, count.getCenter().y});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", 1.0}}));

    gui->command(getUi().getContext(), "search", "focus", haylen::core::Json::object());
    frames(2);
    type(U"oak");
    const haylen::math::Rect2D search = getBounds(*gui, "search");
    click({search.getRight() - search.height * 0.3F, search.getCenter().y});
    EXPECT_EQ(getLastEvent().id, "search");
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", ""}}));
    EXPECT_THROW(gui->command(getUi().getContext(), "count", "shake", haylen::core::Json::object()), std::invalid_argument);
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
    const float row = getUi().getTheme().getMetric(haylen::ui::Theme::Metric::ListRowHeight);

    const haylen::math::Rect2D tabs = getBounds(*gui, "tabs");
    const float tab = haylen::ui::Typography::measure(getUi().getContext(), haylen::ui::Theme::Font::Button, "Same").x + getUi().getTheme().getMetric(haylen::ui::Theme::Metric::TabPaddingX) * 2.0F;
    click({tabs.x + tab * 1.5F, tabs.y + 10.0F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"item", "two"}}));

    const haylen::math::Rect2D list = getBounds(*gui, "list");
    click({list.getCenter().x, list.y + row * 1.5F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"item", "b"}}));

    haylen::math::Rect2D tree = getBounds(*gui, "tree");
    click({tree.x + getUi().getTheme().getMetric(haylen::ui::Theme::Metric::IconSize) * 0.5F, tree.y + row * 0.5F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"item", "root"}, {"expanded", true}}));
    tree = getBounds(*gui, "tree");
    click({tree.getCenter().x, tree.y + row * 1.5F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"item", "leaf"}}));

    const haylen::math::Rect2D table = getBounds(*gui, "table");
    click({table.getCenter().x, table.y + row * 0.75F + row * 1.5F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"item", "r2"}}));

    const haylen::math::Rect2D split = getBounds(*gui, "split");
    pointer(haylen::platform::Event::Type::MouseMove, split.getCenter());
    frames();
    pointer(haylen::platform::Event::Type::MouseDown, split.getCenter());
    frames();
    pointer(haylen::platform::Event::Type::MouseMove, {split.x + split.width * 0.25F, split.getCenter().y});
    frames();
    pointer(haylen::platform::Event::Type::MouseUp, {split.x + split.width * 0.25F, split.getCenter().y});
    frames(2);
    EXPECT_EQ(getLastEvent().name, "resize");
    EXPECT_LT(getLastEvent().value.at("sizes").at(0).get<double>(), 0.4);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"tabs:select", "list:select", "tree:toggle", "tree:select", "table:select", "split:resize"}));

    for (const double width : {std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(), 1e300}) {
        haylen::core::Json columns = haylen::core::Json::array();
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
    key(haylen::input::Key::Enter);
    frames(2);
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(getLastEvent().id, "quit");
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"button", "yes"}}));

    const float padding = getUi().getTheme().getMetric(haylen::ui::Theme::Metric::MenuPadding);
    const haylen::ui::Theme& theme = getUi().getTheme();
    const float item = std::max(theme.getMetric(haylen::ui::Theme::Metric::ListRowHeight) * 0.75F, theme.getMetric(haylen::ui::Theme::Metric::ControlHeight));
    const haylen::math::Rect2D size = getBounds(*gui, "size");
    click(size.getCenter());
    click({size.x + padding + 20.0F, size.getBottom() + 4.0F + padding + item * 0.5F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", "small"}}));

    const haylen::math::Rect2D menu = getBounds(*gui, "menu");
    click(menu.getCenter());
    click({menu.x + padding + 20.0F, menu.getBottom() + 4.0F + padding + item * 0.5F});
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"item", "save"}}));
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

TEST_F(ComponentTest, ScrollsTheContentOfDialogsTallerThanTheScreen) {
    std::string buttons;
    for (int index = 0; index < 30; ++index) {
        buttons += std::string(index == 0 ? "" : ", ") + R"({"kind": "button", "id": "b)" + std::to_string(index) + R"(", "text": "Rule"})";
    }

    auto gui = mount(R"({"kind": "column", "children": [{"kind": "dialog", "id": "rules", "title": "Rules", "buttons": [{"id": "ok", "text": "OK"}], "children": [)" + buttons + "]}]}");
    frames(2);
    const haylen::math::Rect2D dialog = getBounds(*gui, "rules");
    EXPECT_LE(dialog.getBottom(), 1080.0F);
    EXPECT_GT(getBounds(*gui, "b29").getBottom(), dialog.getBottom());

    gui->command(getUi().getContext(), "b29", "focus", haylen::core::Json::object());
    frames(3);
    EXPECT_LE(getBounds(*gui, "b29").getBottom(), dialog.getBottom());
}

// An empty scroll takes no room, so the pointer reaches what lies under it.
TEST_F(ComponentTest, LetsThePointerThroughAnEmptyScroll) {
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "play", "text": "Play", "align": "stretch"}, {"kind": "scroll", "align": "start"}]})");
    click(*gui, "play");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:click"}));
}

TEST_F(ComponentTest, ScrollsAScrollToAnOffsetOrANodeOnCommand) {
    haylen::core::Json lines = haylen::core::Json::array();
    for (int index = 1; index <= 100; ++index) {
        lines.push_back({{"kind", "label"}, {"id", "line-" + std::to_string(index)}, {"text", "Line " + std::to_string(index)}});
    }

    const haylen::core::Json tree = {{"kind", "scroll"}, {"id", "log"}, {"children", {{{"kind", "column"}, {"gap", 0}, {"children", lines}}}}};
    auto gui = mount(tree.dump());
    haylen::ui::Context& context = getUi().getContext();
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

    EXPECT_THROW(gui->command(context, "log", "scrollTo", haylen::core::Json::object()), std::invalid_argument);
    EXPECT_THROW(gui->command(context, "log", "scrollTo", {{"node", "line-1"}, {"offset", 0}}), std::invalid_argument);
    EXPECT_THROW(gui->command(context, "log", "scrollTo", {{"node", "line-999"}}), std::invalid_argument);
    EXPECT_THROW(gui->command(context, "log", "scrollTo", {{"offset", 10}, {"speed", 2}}), std::invalid_argument);
    EXPECT_THROW(gui->command(context, "log", "scrollTo", {{"node", "line-2"}, {"align", "middle"}}), std::invalid_argument);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentTest, RefusesTableRowsWithMoreCellsThanColumns) {
    auto gui = mount(R"({"kind": "table", "id": "scores", "columns": [{"text": "Name"}, {"text": "Score"}], "rows": [{"id": "ana", "cells": ["Ana", 12]}, {"id": "bia", "cells": ["Bia"]}]})");
    EXPECT_THROW(gui->set("scores", {{"columns", {{{"text", "Name"}}}}}), std::invalid_argument);
    EXPECT_THROW(gui->set("scores", {{"rows", {{{"id", "leo"}, {"cells", {"Leo", 3, "extra"}}}}}}), std::invalid_argument);

    // A refused change keeps the columns and the rows the table had.
    gui->set("scores", {{"columns", {{{"text", "Name"}}, {{"text", "Score"}}, {{"text", "Rank"}}}}, {"rows", {{{"id", "leo"}, {"cells", {"Leo", 3, 1}}}}}});
    frames();
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A chart takes its series from a Lua table and reads them back as the app gave them.
TEST_F(ComponentTest, TakesTheSeriesOfAChartFromLua) {
    getLuaFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.chart{id = 'sales', height = 200, text = 'Sales by month', series = {{id = 'units', type = 'bar', values = {3, 5, 2}}, {id = 'goal', values = {4, 4, 4}, color = '#FF2E7D32'}}}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local series = gui:get('sales').series return #series .. ' ' .. series[1].type .. ' ' .. tostring(series[1].values[2] == 5) .. ' ' .. series[2].type .. ' ' .. type(series[2].color)"), "2 bar true line string");
    getLuaFixture().runLua("gui:set('sales', {zoom = 4, series = {{id = 'trips', type = 'scatter', points = {{x = 1, y = 2}, {x = 3, y = 5}}}}})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local sales = gui:get('sales') return tostring(sales.zoom == 4) .. ' ' .. sales.series[1].type .. ' ' .. tostring(sales.series[1].points[2].y == 5)"), "true scatter true");
    EXPECT_NE(getLuaFixture().lua("gui:set('sales', {series = {{id = 'units', values = {'many'}}}})").find("The property \"series\" of a \"chart\" gives the series \"units\" a value that is not a number from -1e30 to 1e30."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentTest, TakesTheDatesAndTimesOfPickersFromLua) {
    getLuaFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.datePicker{id = 'day', value = '2026-12-21', minimum = '2026-01-01', dateStyle = 'long'}, ui.timePicker{id = 'alarm', value = '07:15', minuteStep = 15}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local day = gui:get('day') local alarm = gui:get('alarm') return day.value .. ' ' .. day.minimum .. ' ' .. day.dateStyle .. ' ' .. alarm.value .. ' ' .. alarm.minuteStep"), "2026-12-21 2026-01-01 long 07:15 15");
    getLuaFixture().runLua("gui:set('day', {value = '2026-03-02'}) gui:set('alarm', {value = ''})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("return gui:get('day').value .. ' [' .. gui:get('alarm').value .. ']'"), "2026-03-02 []");
    EXPECT_NE(getLuaFixture().lua("gui:set('day', {value = '2026-13-01'})").find("The property \"value\" of a \"datePicker\""), std::string::npos);
    EXPECT_NE(getLuaFixture().lua("gui:set('alarm', {minuteStep = 25})").find("The property \"minuteStep\" of a \"timePicker\" must divide 60, such as 5, 10 or 15."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentTest, TakesTheTracksOfATimelineFromLuaAndReportsItsMoves) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{ui.timeline{id = 'cut', duration = 20, snap = 0.5,
            onSeek = function(event) seeked = event.time end,
            onMoveClip = function(event) moved = event.clip .. ' ' .. event.track .. ' ' .. event.start end,
            tracks = {{id = 'video', text = 'Video', clips = {{id = 'shot', start = 4, length = 2, text = 'Shot', color = '#FF2E7D32'}}}, {id = 'cues', keys = {{id = 'cue', time = 9}}}}}}, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local tracks = gui:get('cut').tracks return #tracks .. ' ' .. tracks[1].clips[1].id .. ' ' .. tracks[1].clips[1].color .. ' ' .. tostring(tracks[2].keys[1].time == 9)"), "2 shot #FF2E7D32 true");

    // The first arrow only shows the ring of the focus, and the next ones act.
    getLuaFixture().runLua("gui:command('cut', 'focus')");
    frames(2);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Right);
    EXPECT_EQ(getLuaFixture().lua("return seeked .. ', ' .. moved .. ', ' .. gui:get('cut').tracks[1].clips[1].start"), "0.5, shot video 4.5, 4.5");
    EXPECT_NE(getLuaFixture().lua("gui:set('cut', {tracks = {{id = 'video', clips = {{id = 'long', start = 19, length = 2}}}}})").find("The property \"tracks\" of a \"timeline\" leaves the clip \"long\" past the end of \"duration\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentTest, RunsTheCommandsOfACommandPaletteFromLua) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{ui.commandPalette{id = 'palette', query = 's', commands = {
            {id = 'open', text = 'Open project', group = 'File', shortcut = 'Ctrl+O'},
            {id = 'save', text = 'Save', shortcut = 'Ctrl+S'},
            {id = 'stop', text = 'Stop', group = 'Run'},
        }, onRun = function(event) ran = event.command end}}, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getLuaFixture().runLua("gui:command('palette', 'focus')");
    frames(2);

    // The query keeps the two commands that hold an "s", in their order, and down moves the highlight to the second.
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(getLuaFixture().lua("local palette = gui:get('palette') return ran .. ' ' .. palette.query .. ' ' .. #palette.recent .. ' ' .. palette.recent[1]"), "stop s 1 stop");
    EXPECT_NE(getLuaFixture().lua("gui:set('palette', {commands = {{id = 'save'}}})").find("The property \"commands\" of a \"commandPalette\" gives the command \"save\" no text."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A focus that a node waits for ends as the node, or a node around it, hides, so showing it again leaves the focus where it is.
TEST_F(ComponentTest, LetsGoOfTheFocusThatANodeWaitsForAsItHides) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{
            ui.button{id = 'play', text = 'Play'},
            ui.column{id = 'panel', visible = false, ui.button{id = 'close', text = 'Close'}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    getLuaFixture().runLua("gui:command('play', 'focus')");
    frames(2);
    getLuaFixture().runLua("gui:set('panel', {visible = true}) gui:command('close', 'focus') gui:set('panel', {visible = false}) gui:set('panel', {visible = true})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("return ui.focused().id"), "play");

    getLuaFixture().runLua("gui:set('panel', {visible = false}) gui:command('close', 'focus')");
    frames(2);
    getLuaFixture().runLua("gui:set('panel', {visible = true})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("return ui.focused().id"), "close");
}

TEST_F(ComponentTest, TakesTheFitChannelBackgroundAndZoomOfAnImageViewFromLua) {
    getLuaFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.imageView{id = 'photo', image = 'art/photo.png', height = 200, fit = 'cover', channel = 'alpha', zoom = 3, background = '#FF102030', text = 'Photo'}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local photo = gui:get('photo') return photo.fit .. ' ' .. photo.channel .. ' ' .. tostring(photo.zoom == 3) .. ' ' .. photo.background .. ' ' .. photo.text"), "cover alpha true #FF102030 Photo");
    getLuaFixture().runLua("gui:set('photo', {zoom = 1.5, channel = 'all'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local photo = gui:get('photo') return photo.channel .. ' ' .. photo.zoom"), "all 1.5");
    EXPECT_NE(getLuaFixture().lua("gui:set('photo', {zoom = 100})").find("\"zoom\""), std::string::npos);
    EXPECT_NE(getLuaFixture().lua("gui:set('photo', {fit = 'stretch'})").find("\"fit\""), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A sound view takes its sound, bus, loop, time and text from Lua, and a play through a bus that does not exist stops the app with the name of the bus.
TEST_F(ComponentTest, TakesTheSoundBusAndPositionOfASoundViewFromLua) {
    getLuaFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.soundView{id = 'clip', sound = 'audio/tone.wav', bus = 'music', loop = true, time = 0.05, text = 'Clip'}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local clip = gui:get('clip') return table.concat({clip.sound, clip.bus, tostring(clip.loop), clip.time, tostring(clip.playing), clip.text}, ' ')"), "audio/tone.wav music true 0.05 false Clip");
    EXPECT_NE(getLuaFixture().lua("gui:set('clip', {position = -1})").find("\"position\""), std::string::npos);

    getLuaFixture().runLua("gui:set('clip', {bus = 'nowhere', playing = true})");
    for (int frame = 0; frame < 60 && getEngine().getError() == nullptr; ++frame) {
        frames(1);
    }

    ASSERT_NE(getEngine().getError(), nullptr);
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("The sound view plays through the audio bus \"nowhere\", which does not exist."), std::string::npos);
}

// A video view takes its properties from Lua, and a platform without a decoder of video files tells the handler of the view why the video does not play.
TEST_F(ComponentTest, TellsLuaWhyAVideoViewDoesNotPlay) {
    getLuaFixture().runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.videoView{id = 'clip', video = 'videos/clip.mp4', fit = 'cover', muted = true, volume = 0.5, controls = false, onFail = function(event) failed = event end}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local clip = gui:get('clip') return table.concat({clip.video, clip.bus, clip.fit, tostring(clip.muted), clip.volume, tostring(clip.controls)}, ' ')"), "videos/clip.mp4 music cover true 0.5 false");
    EXPECT_NE(getLuaFixture().lua("gui:set('clip', {fit = 'stretch'})").find("\"fit\""), std::string::npos);

    ASSERT_TRUE(getLuaFixture().frameUntil([this] { return getLuaFixture().lua("return tostring(failed ~= nil)") == "true"; }));
    EXPECT_EQ(getLuaFixture().lua("return failed.code .. ' ' .. failed.message"), "unsupported This platform has no decoder of video files.");
}

// A view that a script adds shows the files of its asset type in file previews until it disconnects, after which the view of the engine shows them again.
TEST_F(ComponentTest, AddsTheViewOfAFilePreviewFromLua) {
    const haylen::ui::FilePreviews& previews = getUi().getComponents().getFilePreviews();
    getLuaFixture().runLua("ui = require('haylen.ui') shown = ui.addFilePreview{type = 'sound', kind = 'label', property = 'text'}");
    ASSERT_NE(previews.find("sound"), nullptr);
    EXPECT_EQ(previews.find("sound")->kind, "label");

    getLuaFixture().runLua("gui = ui.mount(ui.column{ui.filePreview{id = 'preview', file = 'audio/tone.wav', noPreviewText = 'Nothing'}}, {placement = 'screen'})");
    frames(2);
    EXPECT_EQ(getLuaFixture().lua("local preview = gui:get('preview') return preview.file .. ' ' .. preview.noPreviewText"), "audio/tone.wav Nothing");

    getLuaFixture().runLua("shown:disconnect()");
    EXPECT_EQ(previews.find("sound")->kind, "soundView");
    EXPECT_NE(getLuaFixture().lua("ui.addFilePreview{type = 'sound', kind = 'label'}").find("A view of file previews needs the asset type of its files, the kind of its node and the property of the kind that takes the file."), std::string::npos);
}

// A property editor of a script shows the value of its property in its cell, reads the changes of its cell back, refuses a change with a sentence and leaves when it disconnects.
TEST_F(ComponentTest, ShowsTheValuesOfAnInspectorWithAPropertyEditorOfLua) {
    // clang-format off
    getLuaFixture().runLua(R"(
        ui = require('haylen.ui')
        editor = ui.addPropertyEditor{property = 'speed', cell = ui.slider{min = 0, max = 100, bind = {value = 'percent'}},
            show = function(field, value)
                shown = field.name .. ' ' .. field.unit
                return {percent = value * 10}
            end,
            read = function(field, current, changed, value)
                if value > 90 then
                    return nil, 'The speed is too high.'
                end
                return value / 10
            end}
    )");
    auto gui = mount(R"({"kind": "inspector", "id": "inspector", "height": 300, "properties": [{"name": "speed", "type": "number", "unit": "m/s"}], "values": {"speed": 2}})");
    // clang-format on
    frames(2);
    haylen::ui::CollectionSource& source = *gui->getCollection("inspector").getSource();
    haylen::core::Json value;
    source.readValue(0, "percent", value);
    EXPECT_EQ(value, 20.0);
    EXPECT_EQ(getLuaFixture().lua("return shown"), "speed m/s");

    source.setValue(0, "percent", 70.0);
    frames(1);
    source.setValue(0, "percent", 95.0);
    frames(1);
    EXPECT_EQ(gui->getProperties("inspector")->at("values").at("speed"), 7.0);

    getLuaFixture().runLua("editor:disconnect()");
    frames(2);
    source.readValue(0, "percent", value);
    EXPECT_TRUE(value.is_null());
    EXPECT_NE(getLuaFixture().lua("return select(2, pcall(ui.addPropertyEditor, {type = 'percent', show = print, read = print}))").find("A property editor needs the node table of its cell in \"cell\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// Typing reports only numbers inside the range, and the end of the editing brings any other number into it. Text that is not a finite number changes nothing. The value shows centered, so a click on the field lands inside it and End moves the caret past it.
TEST_F(ComponentTest, CommitsTypedNumbersInsideTheRange) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "numberField", "id": "count", "value": 20, "min": 10, "max": 100}]})");
    // clang-format off
    const auto retype = [this, &gui](std::u32string_view text) {
        click(*gui, "count");
        key(haylen::input::Key::End);
        key(haylen::input::Key::Backspace);
        key(haylen::input::Key::Backspace);
        type(text);
    };
    // clang-format on
    retype(U"50");
    key(haylen::input::Key::Enter);
    retype(U"5");
    key(haylen::input::Key::Enter);
    retype(U"nan");
    key(haylen::input::Key::Enter);
    frames(3);
    ASSERT_EQ(getEventNames(), (std::vector<std::string>{"count:change", "count:change"}));
    EXPECT_EQ(events[0].value, (haylen::core::Json{{"value", 50.0}}));
    EXPECT_EQ(events[1].value, (haylen::core::Json{{"value", 10.0}}));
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
    haylen::ui::Context& context = getUi().getContext();
    const float line = std::floor(haylen::ui::Typography::getLineHeight(context, haylen::ui::Theme::Font::Body));
    EXPECT_GE(getBounds(*gui, "split").height, haylen::ui::Typography::measureParagraph(context, haylen::ui::Theme::Font::Body, text, getBounds(*gui, "left").width).y);
    EXPECT_GE(getBounds(*gui, "top").height, line);
    EXPECT_GE(getBounds(*gui, "bottom").height, line);
}

// A number field shows every digit of a huge value, so its text reads back as the same number.
TEST_F(ComponentTest, ShowsEveryDigitOfAHugeNumber) {
    mount(R"({"kind": "column", "children": [{"kind": "numberField", "id": "big", "value": 1e80, "max": 1e81, "width": 900}]})");
    frames();
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const auto found = std::ranges::find_if(drawn.texts, [](const haylen::ui::DrawListPlayer::DrawnText& text) { return text.content.starts_with("1000"); });
    ASSERT_NE(found, drawn.texts.end());
    EXPECT_EQ(std::stod(found->content), 1e80);
}

// A text area wraps a line longer than its width between its words, and every line draws inside the field.
TEST_F(ComponentTest, WrapsTheLinesOfATextArea) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "textArea", "id": "notes", "width": 400, "rows": 4, "value": "The tide rose over the harbor wall and the boats drifted toward the lighthouse at dusk."}]})");
    frames();
    const haylen::math::Rect2D field = getBounds(*gui, "notes");
    const haylen::ui::DrawListPlayer::Drawn painted = test::UiFixture::inspect(getUi());
    bool drawn = false;
    for (const haylen::ui::DrawListPlayer::DrawnText& text : painted.texts) {
        if (!text.content.starts_with("The tide")) {
            continue;
        }

        drawn = true;
        ASSERT_NE(text.family, nullptr);
        const std::shared_ptr<const haylen::text::Layout> laid = text.family->layout(text.content, text.style);
        EXPECT_GT(laid->lines.size(), 2U);

        for (const haylen::text::Layout::Line& line : laid->lines) {
            const haylen::math::Rect2D box = line.box.translated(text.origin);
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
    const haylen::math::Rect2D form = getBounds(*gui, "form");
    const haylen::math::Rect2D save = getBounds(*gui, "save");
    const haylen::math::Rect2D cancel = getBounds(*gui, "cancel");
    const haylen::math::Rect2D defaults = getBounds(*gui, "defaults");
    EXPECT_LT(save.getBottom(), cancel.y);
    EXPECT_LT(cancel.getBottom(), defaults.y);

    for (const haylen::math::Rect2D& action : {save, cancel, defaults}) {
        EXPECT_EQ(action.x, save.x);
        EXPECT_EQ(action.width, save.width);
        EXPECT_GE(action.x, form.x);
        EXPECT_LE(action.getRight(), form.getRight());
    }
}

// Only the rows in view draw their content, while every row still takes the focus and the pointer.
TEST_F(ComponentTest, DrawsOnlyTheRowsOfAScrolledListInView) {
    // clang-format off
    const auto count = [this](int rows) {
        std::string items;
        for (int index = 0; index < rows; ++index) {
            items += std::string(index == 0 ? "" : ", ") + R"({"id": "i)" + std::to_string(index) + R"(", "text": "Row )" + std::to_string(index) + R"("})";
        }

        auto gui = mount(R"({"kind": "scroll", "height": 300, "align": "start", "children": [{"kind": "list", "id": "list", "items": [)" + items + "]}]}");
        const int drawn = countDrawn();
        getUi().unmount(*gui);
        return drawn;
    };
    // clang-format on
    EXPECT_EQ(count(20), count(200));
}

// A theme without pictures of the stick draws its base as a ring around a guide ring, and its knob raised with a rim in the accent color.
TEST_F(ComponentTest, DrawsAFlatStickWithARaisedKnob) {
    mount(R"({"kind": "column", "children": [{"kind": "touchStick", "id": "stick", "action": "move", "radius": 100}]})");
    frames();
    const haylen::ui::Theme& theme = getUi().getTheme();
    int rims = 0;
    int rings = 0;
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    for (const haylen::graphics2d::Shape2D& shape : drawn.shapes) {
        rims += shape.borderColor == theme.getColor(haylen::ui::Theme::Color::Accent) && shape.bounds.width == 90.0F ? 1 : 0;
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
    const haylen::math::Rect2D stick = getBounds(*gui, "stick");
    const haylen::math::Rect2D attack = getBounds(*gui, "attack");
    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();
    touch(haylen::platform::Event::Type::TouchBegan, 1, stick.getCenter() + haylen::math::Vec2{50.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchBegan, 2, attack.getCenter());
    frames(2);
    ASSERT_TRUE(controls.isButtonDown("attack"));

    gui->set("stick", {{"enabled", false}});
    gui->set("attack", {{"enabled", false}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), haylen::math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));

    // Enabled again under the same fingers, the controls wait for new presses.
    gui->set("stick", {{"enabled", true}});
    gui->set("attack", {{"enabled", true}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), haylen::math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release"}));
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
    const haylen::math::Rect2D stick = getBounds(*gui, "stick");
    const haylen::math::Rect2D attack = getBounds(*gui, "attack");
    touch(haylen::platform::Event::Type::TouchBegan, 1, stick.getCenter() + haylen::math::Vec2{50.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchBegan, 2, attack.getCenter());
    EXPECT_EQ(measure(), empty);

    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();
    EXPECT_TRUE(controls.isButtonDown("attackTheNearestEnemy"));
    EXPECT_GT(controls.getStick("moveTheCharacterAround").x, 0.0F);
    touch(haylen::platform::Event::Type::TouchEnded, 1, stick.getCenter() + haylen::math::Vec2{50.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchEnded, 2, attack.getCenter());
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("attackTheNearestEnemy"));
    EXPECT_EQ(controls.getStick("moveTheCharacterAround"), haylen::math::Vec2());
}

TEST_F(ComponentTest, SlideInButtonsTakeAFingerThatMovesOntoThem) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 40, "children": [
        {"kind": "touchButton", "id": "jump", "action": "jump", "size": 120, "slideIn": true},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120, "slideIn": true},
        {"kind": "touchButton", "id": "defend", "action": "defend", "size": 120}
    ]})");
    // clang-format on
    const haylen::math::Rect2D jump = getBounds(*gui, "jump");
    const haylen::math::Rect2D attack = getBounds(*gui, "attack");
    const haylen::math::Rect2D defend = getBounds(*gui, "defend");
    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();

    // A thumb that lands on one button and slides onto the next presses the second and lets go of the first.
    touch(haylen::platform::Event::Type::TouchBegan, 1, jump.getCenter());
    frames(2);
    EXPECT_TRUE(controls.isButtonDown("jump"));
    touch(haylen::platform::Event::Type::TouchMoved, 1, attack.getCenter());
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("jump"));
    EXPECT_TRUE(controls.isButtonDown("attack"));

    // A button without sliding fingers waits for a finger that lands on it.
    touch(haylen::platform::Event::Type::TouchMoved, 1, defend.getCenter());
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_FALSE(controls.isButtonDown("defend"));
    touch(haylen::platform::Event::Type::TouchEnded, 1, defend.getCenter());
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"jump:press", "jump:release", "attack:press", "attack:release"}));
}

// Scripts never see a finger that landed on a touch stick, wherever it slides, so a camera that follows the fingers of the app turns only with a second finger while the first one moves the stick, and the UI answers that it uses the finger of the stick and not the second finger.
TEST_F(ComponentTest, ScriptsNeverSeeTheFingerOfATouchControl) {
    getLuaFixture().runLua("input = require('haylen.input') ui = require('haylen.ui') input.setTouchAsMouse(true)");
    auto gui = mount(R"({"kind": "row", "padding": 40, "children": [{"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0}]})");
    const haylen::math::Vec2 center = getBounds(*gui, "stick").getCenter();
    touch(haylen::platform::Event::Type::TouchBegan, 1, center);
    frames();
    touch(haylen::platform::Event::Type::TouchMoved, 1, center + haylen::math::Vec2{600.0F, 0.0F});
    frames();
    EXPECT_EQ(getLuaFixture().lua("return #input.touches() .. ' ' .. #input.controlTouches() .. ' ' .. #input.gestures() .. ' ' .. tostring(input.mouseDown('left'))"), "0 1 0 false");
    EXPECT_EQ(getLuaFixture().lua("local finger = input.controlTouches()[1] return finger.id .. ' ' .. tostring(finger.x > finger.startX)"), "1 true");

    touch(haylen::platform::Event::Type::TouchBegan, 2, center + haylen::math::Vec2{900.0F, 200.0F});
    frames();
    EXPECT_EQ(getLuaFixture().lua("return #input.touches() .. ' ' .. input.touches()[1].id .. ' ' .. tostring(input.mouseDown('left'))"), "1 2 true");
    EXPECT_EQ(getLuaFixture().lua("return tostring(ui.usingPointer(1)) .. ' ' .. tostring(ui.usingPointer(input.touches()[1].id)) .. ' ' .. tostring(ui.usingPointer())"), "true false false");
    EXPECT_GT(getEngine().getService<haylen::input::VirtualInput>().getStick("move").x, 0.9F);
    touch(haylen::platform::Event::Type::TouchEnded, 1, center + haylen::math::Vec2{600.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchEnded, 2, center + haylen::math::Vec2{900.0F, 200.0F});
    frames();
}

TEST_F(ComponentTest, DrivesVirtualControlsWithSeveralFingers) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 400, "children": [
        {"kind": "touchStick", "id": "stick", "action": "move", "radius": 100, "deadZone": 0},
        {"kind": "touchButton", "id": "attack", "action": "attack", "size": 120}
    ]})");
    // clang-format on
    const haylen::math::Rect2D stick = getBounds(*gui, "stick");
    const haylen::math::Rect2D attack = getBounds(*gui, "attack");
    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();

    touch(haylen::platform::Event::Type::TouchBegan, 1, stick.getCenter() + haylen::math::Vec2{50.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchBegan, 2, attack.getCenter());
    frames(2);
    EXPECT_NEAR(controls.getStick("move").x, 0.5F, 0.01F);
    EXPECT_TRUE(controls.isButtonDown("attack"));
    EXPECT_TRUE(getUi().isUsingPointer(1));
    EXPECT_TRUE(getUi().isUsingPointer(2));
    EXPECT_FALSE(getUi().isUsingPointer());

    touch(haylen::platform::Event::Type::TouchMoved, 1, stick.getCenter() + haylen::math::Vec2{0.0F, -300.0F});
    frames(2);
    EXPECT_NEAR(controls.getStick("move").y, -1.0F, 0.01F);

    touch(haylen::platform::Event::Type::TouchEnded, 1, stick.getCenter());
    touch(haylen::platform::Event::Type::TouchEnded, 2, attack.getCenter());
    frames(2);
    EXPECT_EQ(controls.getStick("move"), haylen::math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release"}));

    // A control that stops drawing lets go of what it held.
    click(attack.getCenter());
    touch(haylen::platform::Event::Type::TouchBegan, 3, attack.getCenter());
    frames(2);
    EXPECT_TRUE(controls.isButtonDown("attack"));
    gui->set("attack", {{"visible", false}});
    frames(2);
    EXPECT_FALSE(controls.isButtonDown("attack"));
}

TEST_F(ComponentTest, PlacesTheRingOfAStickByItsMode) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 40, "gap": 100, "children": [
        {"kind": "touchStick", "id": "fixed", "action": "walk", "radius": 50, "deadZone": 0, "width": 400, "height": 400},
        {"kind": "touchStick", "id": "floating", "action": "aim", "mode": "floating", "radius": 50, "deadZone": 0, "width": 400, "height": 400},
        {"kind": "touchStick", "id": "following", "action": "look", "mode": "following", "radius": 50, "deadZone": 0, "width": 400, "height": 400}
    ]})");
    // clang-format on
    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();
    const haylen::math::Vec2 start{100.0F, 200.0F};

    // Three fingers land at the same spot of each area and move by the same amount, so each mode shows in the vector it reports.
    for (const auto& [finger, id] : {std::pair{1U, "fixed"}, std::pair{2U, "floating"}, std::pair{3U, "following"}}) {
        touch(haylen::platform::Event::Type::TouchBegan, finger, getBounds(*gui, id).getMin() + start);
    }

    frames(2);
    EXPECT_NEAR(controls.getStick("walk").x, -1.0F, 0.01F);
    EXPECT_EQ(controls.getStick("aim"), haylen::math::Vec2());
    EXPECT_EQ(controls.getStick("look"), haylen::math::Vec2());

    // A finger far past the ring pulls a following ring after it, so moving back reads from the new center.
    for (const auto& [finger, id] : {std::pair{2U, "floating"}, std::pair{3U, "following"}}) {
        touch(haylen::platform::Event::Type::TouchMoved, finger, getBounds(*gui, id).getMin() + start + haylen::math::Vec2{150.0F, 0.0F});
    }

    frames(2);
    EXPECT_NEAR(controls.getStick("aim").x, 1.0F, 0.01F);
    EXPECT_NEAR(controls.getStick("look").x, 1.0F, 0.01F);

    for (const auto& [finger, id] : {std::pair{2U, "floating"}, std::pair{3U, "following"}}) {
        touch(haylen::platform::Event::Type::TouchMoved, finger, getBounds(*gui, id).getMin() + start + haylen::math::Vec2{100.0F, 0.0F});
    }

    frames(2);
    EXPECT_NEAR(controls.getStick("aim").x, 1.0F, 0.01F);
    EXPECT_NEAR(controls.getStick("look").x, 0.0F, 0.01F);

    // A following ring stays inside the area of its stick.
    touch(haylen::platform::Event::Type::TouchMoved, 3, getBounds(*gui, "following").getMin() + haylen::math::Vec2{900.0F, 200.0F});
    frames(2);
    touch(haylen::platform::Event::Type::TouchMoved, 3, getBounds(*gui, "following").getMin() + haylen::math::Vec2{400.0F, 200.0F});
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
    const haylen::math::Rect2D stick = getBounds(*gui, "stick");
    const haylen::math::Rect2D attack = getBounds(*gui, "attack");
    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();

    touch(haylen::platform::Event::Type::TouchBegan, 1, stick.getCenter() + haylen::math::Vec2{50.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchBegan, 2, attack.getCenter());
    frames(2);
    ASSERT_TRUE(controls.isButtonDown("attack"));
    gui->set("stick", {{"visible", false}});
    gui->set("attack", {{"visible", false}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), haylen::math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"attack:press", "attack:release"}));

    // Shown again under the same fingers, the controls wait for new presses, and lifting the old fingers reports nothing.
    gui->set("stick", {{"visible", true}});
    gui->set("attack", {{"visible", true}});
    frames(2);
    EXPECT_EQ(controls.getStick("move"), haylen::math::Vec2());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    touch(haylen::platform::Event::Type::TouchEnded, 1, stick.getCenter());
    touch(haylen::platform::Event::Type::TouchEnded, 2, attack.getCenter());
    frames(2);
    EXPECT_EQ(getEventNames().size(), 2U);

    touch(haylen::platform::Event::Type::TouchBegan, 3, attack.getCenter());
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
    haylen::input::VirtualInput& controls = getEngine().getService<haylen::input::VirtualInput>();
    touch(haylen::platform::Event::Type::TouchBegan, 1, getBounds(*gui, "stick").getCenter() + haylen::math::Vec2{50.0F, 0.0F});
    touch(haylen::platform::Event::Type::TouchBegan, 2, getBounds(*gui, "attack").getCenter());
    frames(2);
    ASSERT_TRUE(controls.isButtonDown("attack"));

    getUi().stop(getEngine());
    EXPECT_FALSE(controls.isButtonDown("attack"));
    EXPECT_EQ(controls.getStick("move"), haylen::math::Vec2());
}

TEST_F(ComponentTest, KeepsMouseClicksOnTheInterfaceFromActions) {
    getEngine().getService<haylen::input::ActionMaps>().getDefault()->load(haylen::core::Json::parse(R"({"actions": [{"name": "attack", "type": "button", "bindings": ["mouse:left", "virtual:attack"]}]})"));
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "button", "id": "pause", "text": "Pause", "align": "start"}]})");
    const haylen::math::Vec2 button = getBounds(*gui, "pause").getCenter();

    pointer(haylen::platform::Event::Type::MouseMove, button);
    frames(2);
    pointer(haylen::platform::Event::Type::MouseDown, button);
    frames();
    EXPECT_TRUE(getEngine().getService<haylen::input::Input>().isPointerCaptured());
    EXPECT_FALSE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown("attack"));
    pointer(haylen::platform::Event::Type::MouseUp, button);
    frames(2);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"pause:click"}));

    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    pointer(haylen::platform::Event::Type::MouseDown, {1500.0F, 900.0F});
    frames();
    EXPECT_FALSE(getEngine().getService<haylen::input::Input>().isPointerCaptured());
    EXPECT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown("attack"));
    pointer(haylen::platform::Event::Type::MouseUp, {1500.0F, 900.0F});
    frames();

    // Virtual buttons keep driving actions while the interface owns the pointer.
    pointer(haylen::platform::Event::Type::MouseMove, button);
    frames(2);
    getEngine().getService<haylen::input::VirtualInput>().setButton("attack", true);
    frames();
    EXPECT_TRUE(getEngine().getService<haylen::input::Input>().isPointerCaptured());
    EXPECT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown("attack"));
}

TEST_F(ComponentTest, KeepsAMousePressWithTheSideThatTookItUntilItIsReleased) {
    getEngine().getService<haylen::input::ActionMaps>().getDefault()->load(haylen::core::Json::parse(R"({"actions": [{"name": "attack", "type": "button", "bindings": ["mouse:left"]}]})"));
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200, "align": "start"}]})");
    const haylen::math::Vec2 card = getBounds(*gui, "card").getCenter();

    // A drag that starts in the game keeps its action down while it crosses the interface.
    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    pointer(haylen::platform::Event::Type::MouseDown, {1500.0F, 900.0F});
    frames();
    ASSERT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown("attack"));
    pointer(haylen::platform::Event::Type::MouseMove, card);
    frames(2);
    EXPECT_TRUE(getEngine().getService<haylen::input::Input>().isPointerCaptured());
    EXPECT_TRUE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown("attack"));
    EXPECT_FALSE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isPressed("attack"));
    pointer(haylen::platform::Event::Type::MouseUp, card);
    frames(2);

    // A press on the interface stays with it when the pointer leaves.
    pointer(haylen::platform::Event::Type::MouseDown, card);
    frames();
    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    EXPECT_FALSE(getEngine().getService<haylen::input::Input>().isPointerCaptured());
    EXPECT_FALSE(getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown("attack"));
}

// The list of a combo opens on the side of its anchor with room above the on-screen keyboard, so none of its items lies under the keyboard.
TEST_F(ComponentTest, OpensTheListOfAComboAboveTheKeyboard) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 400}, {"kind": "combo", "id": "size", "width": 300, "items": [{"id": "small", "text": "Small"}, {"id": "medium", "text": "Medium"}, {"id": "large", "text": "Large"}]}]})");
    const haylen::math::Rect2D anchor = getBounds(*gui, "size");
    const float top = anchor.getBottom() + 40.0F;
    getEngine().handleEvent({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, top, 1920.0F, 1080.0F - top}});
    frames(2);
    click(anchor.getCenter());
    frames(2);

    const haylen::ui::DrawListPlayer::Drawn painted = test::UiFixture::inspect(getUi());
    const auto drawn = std::ranges::find_if(painted.texts, [](const haylen::ui::DrawListPlayer::DrawnText& text) { return text.content == "Large"; });
    ASSERT_NE(drawn, painted.texts.end()) << "The list of the combo does not open.";
    EXPECT_LT(drawn->origin.y, anchor.y) << "The list opens below its anchor, under the keyboard.";
}

// Presses the interface answers itself never reach the actions bound to the same keys and buttons, even while they stay held after the interface lets go, and they reach the actions again once it answers nothing.
TEST_F(ComponentTest, KeepsPressesTheInterfaceAnswersFromActions) {
    getEngine().getService<haylen::input::ActionMaps>().getDefault()->load(haylen::core::Json::parse(R"({"actions": [{"name": "back", "type": "button", "bindings": ["key:escape", "button:east"]}, {"name": "jump", "type": "button", "bindings": ["key:space", "key:j"]}]})"));
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "combo", "id": "size", "width": 300, "items": [{"id": "small", "text": "Small"}, {"id": "large", "text": "Large"}]},
        {"kind": "textField", "id": "name"},
        {"kind": "button", "id": "play", "text": "Play"}
    ]})");
    const auto reaches = [this](haylen::input::Key code, std::string_view action) {
        haylen::platform::Event event;
        event.type = haylen::platform::Event::Type::KeyDown;
        event.key = code;
        getEngine().handleEvent(event);
        bool reached = false;
        for (int frame = 0; frame < 3; ++frame) {
            frames();
            reached = reached || getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown(action);
        }

        event.type = haylen::platform::Event::Type::KeyUp;
        getEngine().handleEvent(event);
        frames();
        return reached;
    };
    const auto reachesButton = [this](haylen::input::GamepadButton pressed, std::string_view action) {
        haylen::input::GamepadState state{.connected = true};
        state.buttons[static_cast<std::size_t>(pressed)] = true;
        getLuaFixture().device().setGamepad(0, state);
        bool reached = false;
        for (int frame = 0; frame < 3; ++frame) {
            frames();
            reached = reached || getEngine().getService<haylen::input::ActionMaps>().getDefault()->isDown(action);
        }

        getLuaFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
        frames();
        return reached;
    };
    // clang-format on

    // The combo keeps the focus once its list closes, so cancel still belongs to the interface until nothing has the focus.
    click(getBounds(*gui, "size").getCenter());
    ASSERT_TRUE(getEngine().isBackCaptured());
    EXPECT_FALSE(reaches(haylen::input::Key::Escape, "back"));
    EXPECT_FALSE(getEngine().isBackCaptured());
    EXPECT_FALSE(reaches(haylen::input::Key::Escape, "back"));
    getLuaFixture().runLua("require('haylen.ui').clearFocus()");
    frames();
    EXPECT_TRUE(reaches(haylen::input::Key::Escape, "back"));

    click(getBounds(*gui, "size").getCenter());
    ASSERT_TRUE(getEngine().isBackCaptured());
    EXPECT_FALSE(reachesButton(haylen::input::GamepadButton::East, "back"));
    EXPECT_FALSE(getEngine().isBackCaptured());
    getLuaFixture().runLua("require('haylen.ui').clearFocus()");
    frames();
    EXPECT_TRUE(reachesButton(haylen::input::GamepadButton::East, "back"));

    // The keys of a text field being edited stay with it, the escape that ends the editing included.
    click(getBounds(*gui, "name").getCenter());
    EXPECT_FALSE(reaches(haylen::input::Key::J, "jump"));
    EXPECT_FALSE(reaches(haylen::input::Key::Escape, "back"));

    // Accept presses the focused control, and jumps again once nothing has the focus.
    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    events.clear();
    EXPECT_FALSE(reaches(haylen::input::Key::Space, "jump"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"play:click"}));
    getLuaFixture().runLua("require('haylen.ui').clearFocus()");
    frames();
    EXPECT_TRUE(reaches(haylen::input::Key::Space, "jump"));

    // A pointer held on empty space edits nothing, so the keys still play the game.
    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    pointer(haylen::platform::Event::Type::MouseDown, {1500.0F, 900.0F});
    frames(2);
    EXPECT_TRUE(reaches(haylen::input::Key::Escape, "back"));
    EXPECT_TRUE(reaches(haylen::input::Key::Space, "jump"));
    pointer(haylen::platform::Event::Type::MouseUp, {1500.0F, 900.0F});
    frames();
}

TEST_F(ComponentTest, FocusesChipsAndRadioGroups) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "chip", "id": "tag", "text": "Wood"},
        {"kind": "radioGroup", "id": "level", "items": [{"id": "easy", "text": "Easy", "enabled": false}, {"id": "hard", "text": "Hard"}]}
    ]})");
    // clang-format on
    gui->command(getUi().getContext(), "tag", "focus", haylen::core::Json::object());
    frames(2);
    key(haylen::input::Key::Enter);
    frames();
    EXPECT_EQ(getLastEvent().id, "tag");
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"selected", true}}));

    gui->command(getUi().getContext(), "level", "focus", haylen::core::Json::object());
    frames(2);
    key(haylen::input::Key::Enter);
    frames();
    EXPECT_EQ(getLastEvent().id, "level");
    EXPECT_EQ(getLastEvent().value, (haylen::core::Json{{"value", "hard"}}));
}

TEST_F(ComponentTest, ActivatesAScriptedFocusWithTheFirstPress) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "first", "text": "First"},
        {"kind": "button", "id": "second", "text": "Second"}
    ]})");
    const auto ringVisible = [this] {
        return getUi().getFocus().isRingVisible();
    };
    // clang-format on
    const haylen::math::Vec2 empty{1500.0F, 900.0F};

    // A mouse player gets a scripted focus without the ring, and the first Enter both shows the ring and presses the button.
    pointer(haylen::platform::Event::Type::MouseMove, empty);
    frames();
    gui->command(getUi().getContext(), "first", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_FALSE(ringVisible());
    key(haylen::input::Key::Enter);
    EXPECT_TRUE(ringVisible());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:click"}));

    // A click on empty space hides the ring again, and Space works the same way.
    click(empty);
    gui->command(getUi().getContext(), "second", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_FALSE(ringVisible());
    key(haylen::input::Key::Space);
    EXPECT_TRUE(ringVisible());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:click", "second:click"}));

    // So does the south button of a gamepad.
    click(empty);
    gui->command(getUi().getContext(), "first", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_FALSE(ringVisible());
    haylen::input::GamepadState pressed{.connected = true};
    pressed.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = true;
    getLuaFixture().device().setGamepad(0, pressed);
    frames();
    getLuaFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
    frames();
    EXPECT_TRUE(ringVisible());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"first:click", "second:click", "first:click"}));
}

TEST_F(ComponentTest, ShowsTheFocusRingOfAScriptedFocusOnlyForGamepadPlayers) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "play", "text": "Play"}]})");
    const haylen::math::Rect2D play = getBounds(*gui, "play");

    // A mouse player gets the focus without the ring, which would otherwise frame the button on start.
    pointer(haylen::platform::Event::Type::MouseMove, play.getCenter());
    frames();
    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    EXPECT_NE(getUi().getFocus().getFocusedTarget(), 0U);
    EXPECT_FALSE(getUi().getFocus().isRingVisible());

    haylen::input::GamepadState start;
    start.connected = true;
    start.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::Start)] = true;
    getLuaFixture().device().setGamepad(0, start);
    frames();
    getLuaFixture().device().setGamepad(0, haylen::input::GamepadState{.connected = true});
    frames();
    ASSERT_EQ(getEngine().getService<haylen::input::Input>().getLastDevice(), haylen::input::InputDevice::Gamepad);
    EXPECT_FALSE(getUi().getFocus().isRingVisible());

    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    EXPECT_TRUE(getUi().getFocus().isRingVisible());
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

// Text measures in whole units, so a window smaller than the design, whose glyphs advance by fractions of a unit, draws a label placed at its measured size whole.
TEST_F(ComponentTest, DrawsChoiceLabelsWholeAtTheirMeasuredSize) {
    getLuaFixture().device().resize({1280.0F, 720.0F});
    // clang-format off
    const auto count = [this](const std::string& node) {
        auto gui = mount(R"({"kind": "column", "children": [)" + node + "]}");
        const int vertices = countDrawn();
        getUi().unmount(*gui);
        return vertices;
    };
    // clang-format on
    for (const std::string kind : {"toggle", "checkbox"}) {
        for (const std::string text : {"Spin", "flipHorizontal", "Fullscreen", "Music"}) {
            const std::string node = R"({"kind": ")" + kind + R"(", "text": ")" + text + R"(")";
            EXPECT_EQ(count(node + R"(, "align": "start"})"), count(node + R"(, "align": "stretch"})")) << kind << " " << text;
        }

        // A label wider than a cramped choice wraps onto more lines and still draws every letter.
        const std::string cramped = R"({"kind": ")" + kind + R"(", "text": "Fullscreen", "width": 130)";
        EXPECT_EQ(count(cramped + "}"), count(cramped + R"(, "width": 900})")) << kind;
    }

    EXPECT_EQ(count(R"({"kind": "statusIndicator", "text": "State: open", "align": "start"})"), count(R"({"kind": "statusIndicator", "text": "State: open", "align": "stretch"})"));
    EXPECT_EQ(count(R"({"kind": "radioGroup", "horizontal": true, "items": [{"id": "a", "text": "Music"}, {"id": "b", "text": "Spin"}]})"), count(R"({"kind": "radioGroup", "items": [{"id": "a", "text": "Music"}, {"id": "b", "text": "Spin"}]})"));
}

TEST_F(ComponentTest, KeepsASliderValueOffItsStepUntilThePlayerMovesIt) {
    auto gui = mount(R"({"kind": "slider", "id": "volume", "width": 400, "value": 0.3499999940395355, "step": 0.05})");
    frames(3);
    EXPECT_TRUE(events.empty());

    // A value the player moves lands on the step.
    const haylen::math::Rect2D volume = getBounds(*gui, "volume");
    click({volume.x + volume.width * 0.8F, volume.getCenter().y});
    ASSERT_EQ(getEventNames(), (std::vector<std::string>{"volume:change"}));
    const double value = getLastEvent().value.at("value").get<double>();
    EXPECT_NEAR(value / 0.05, std::round(value / 0.05), 1e-9);
}

// A slider without a step keeps the digits that its decimals show, however small its range.
TEST_F(ComponentTest, DragsASliderOverASmallRangeToEveryDigit) {
    auto gui = mount(R"({"kind": "slider", "id": "volume", "width": 400, "min": 0, "max": 0.001, "decimals": 6})");
    const haylen::math::Rect2D volume = getBounds(*gui, "volume");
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
    gui->command(getUi().getContext(), "volume", "focus", haylen::core::Json::object());
    frames(2);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Right);
    ASSERT_FALSE(events.empty());
    const double value = getLastEvent().value.at("value").get<double>();
    EXPECT_NEAR(value / 0.05, std::round(value / 0.05), 1e-9);

    events.clear();
    const float label = haylen::ui::Typography::measure(getUi().getContext(), haylen::ui::Theme::Font::Body, "-1000").x + getUi().getTheme().getMetric(haylen::ui::Theme::Metric::ItemSpacing);
    const haylen::math::Rect2D depth = getBounds(*gui, "depth");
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
    const float line = haylen::ui::Typography::getLineHeight(getUi().getContext(), haylen::ui::Theme::Font::Body);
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
    const float line = haylen::ui::Typography::getLineHeight(getUi().getContext(), haylen::ui::Theme::Font::Body);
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
    EXPECT_THROW(gui->set("list", haylen::core::Json::parse(R"({"items": {"id": "a"}})")), std::invalid_argument);

    try {
        gui->set("list", haylen::core::Json::parse(R"({"items": [{"id": "a"}, {"id": "a"}]})"));
        FAIL() << "A repeated item id was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The property \"items\" of a \"list\" uses the item id \"a\" more than once.");
    }
}

TEST_F(ComponentTest, LetsThePointerThroughEmptySpace) {
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "card", "id": "card", "width": 300, "height": 200, "align": "start"}]})");
    pointer(haylen::platform::Event::Type::MouseMove, getBounds(*gui, "card").getCenter());
    frames(2);
    EXPECT_TRUE(getUi().isUsingPointer());
    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    frames(2);
    EXPECT_FALSE(getUi().isUsingPointer());
    EXPECT_FALSE(getUi().isUsingKeyboard());

    EXPECT_TRUE(getUi().unmount(*gui));
    EXPECT_FALSE(getUi().unmount(*gui));
    EXPECT_FALSE(getUi().isMounted(*gui));
}

// A node handle reads and writes the properties of its kind by name, so a tween animates them, and the node refuses what its kind refuses.
TEST_F(ComponentTest, TweensThePropertiesOfANodeByName) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        tween = require('haylen.tween')
        doc = ui.mount(ui.column{id = 'form', ui.slider{id = 'volume', min = 0, max = 10, value = 0}, ui.list{id = 'songs', items = {}}}, {placement = 'screen'})
        volume = doc:node('volume')
        same = rawequal(volume, doc:node('volume'))
        tween.to(volume, 1, {value = 8})
    )");
    // clang-format on
    script.frames(4, 0.125);
    EXPECT_EQ(script.lua("return string.format('%.1f %s %s %s %s', volume.value, volume.kind, volume.id, tostring(volume.visible), tostring(same))"), "4.0 slider volume true true");
    script.frames(8, 0.125);
    EXPECT_EQ(script.lua("return string.format('%.1f', doc:get('volume').value)"), "8.0");

    EXPECT_NE(script.lua("volume.max = -5").find("must be smaller than \"max\""), std::string::npos);
    EXPECT_EQ(script.lua("return volume.max"), "10.0");
    EXPECT_EQ(script.lua("volume.max = 4 return volume.value"), "4.0");
    EXPECT_NE(script.lua("return volume.loudness").find("A \"slider\" node has no property \"loudness\"."), std::string::npos);
    EXPECT_NE(script.lua("return doc:node('songs').items").find("Change it with \"gui:set\"."), std::string::npos);

    script.runLua("doc:replaceChildren('form', {ui.slider{id = 'volume'}})");
    EXPECT_NE(script.lua("return volume.value").find("The node of this handle left its GUI."), std::string::npos);
    EXPECT_EQ(script.lua("return tostring(rawequal(volume, doc:node('volume')))"), "false");
}

// A kind of a script builds the tree of each node from its properties, again once a property changes, and ends with its connection, after which a kind of the name with the same properties takes its place.
TEST_F(ComponentTest, BuildsTheNodesOfAKindOfAScriptFromTheirProperties) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        builds = 0
        definition = {properties = {title = '', starred = false}, build = function(card)
            builds = builds + 1
            return ui.label{id = 'cardTitle', text = card.title .. (card.starred and ' *' or '')}
        end}
        kind = ui.addComponent('profileCard', definition)
        doc = ui.mount(ui.column{ui.profileCard{id = 'card', title = 'Ada'}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(1);
    EXPECT_EQ(script.lua("return doc:get('cardTitle').text .. ' ' .. builds"), "Ada 1");

    script.runLua("doc:set('card', {starred = true})");
    EXPECT_EQ(script.lua("return doc:get('cardTitle').text"), "Ada *");

    script.runLua("card = doc:node('card') card.title = 'Grace'");
    script.frames(1);
    EXPECT_EQ(script.lua("return doc:get('cardTitle').text .. ' ' .. tostring(card.starred) .. ' ' .. builds"), "Grace * true 3");
    script.frames(2);
    EXPECT_EQ(script.lua("return builds"), "3") << "A node builds its tree again only once a property changed.";

    EXPECT_NE(script.lua("ui.mount(ui.profileCard{ui.label{}})").find("The component kind \"profileCard\" makes the children of its nodes from their properties, so its node takes no \"children\"."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('profileCard', definition)").find("The component kind \"profileCard\" is already registered."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('label', definition)").find("The component kind \"label\" is already registered."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('Card', definition)").find("starts with a lowercase letter"), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('emptyCard', {properties = {}})").find("The component kind \"emptyCard\" needs the function \"build\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('emptyCard', {build = print, size = 2})").find("Unknown option \"size\"."), std::string::npos);

    // clang-format off
    script.runLua(R"(
        ui.addComponent('pressCard', {build = function() return ui.button{text = 'Go', onClick = print} end})
        ui.addComponent('plainCard', {build = function() return 'Go' end})
    )");
    // clang-format on
    EXPECT_NE(script.lua("ui.mount(ui.pressCard{})").find("The tree that the component kind \"pressCard\" builds takes no handlers"), std::string::npos);
    EXPECT_NE(script.lua("ui.mount(ui.plainCard{})").find("The function \"build\" of the component kind \"plainCard\" returns the node table of the tree of a node, not a string."), std::string::npos);

    script.runLua("kind:disconnect()");
    EXPECT_NE(script.lua("return ui.profileCard").find("\"haylen.ui\" has no member \"profileCard\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('profileCard', {properties = {title = 0}, build = definition.build})").find("holds other properties than the type of the name that the app added before"), std::string::npos);
    EXPECT_EQ(script.lua("ui.addComponent('profileCard', definition) return ui.mount(ui.profileCard{id = 'again', title = 'Lin'}, {placement = 'screen'}):get('cardTitle').text"), "Lin");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A kind of a script paints each node from a list of drawings that its function fills in one call, only in a frame whose paint changed, at the place of the node.
TEST_F(ComponentTest, PaintsTheNodesOfAKindOfAScriptFromAListOfDrawings) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        paints = 0
        ui.addComponent('levelMeter', {properties = {level = 0}, paint = function(meter, bounds, list)
            paints = paints + 1
            list[#list + 1] = {draw = 'clip', bounds = bounds, radius = 4}
            list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = bounds.width * meter.level, height = bounds.height}, color = '#FF3366'}
            list[#list + 1] = {draw = 'unclip'}
            list[#list + 1] = {draw = 'line', points = {0, 0, bounds.width, bounds.height}, width = 3, color = '#22AA66'}
            list[#list + 1] = {draw = 'text', bounds = bounds, text = 'Level ' .. meter.level, align = 'center'}
        end})
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "levelMeter", "id": "meter", "level": 0.5, "width": 200, "height": 40}]})");
    frames();
    const haylen::math::Rect2D meter = getBounds(*gui, "meter");
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const auto bar = std::ranges::find_if(drawn.shapes, [](const haylen::graphics2d::Shape2D& shape) { return shape.color == haylen::math::Color::fromHex(0xFF3366FF); });
    ASSERT_NE(bar, drawn.shapes.end());
    EXPECT_EQ(bar->bounds, haylen::math::Rect2D(meter.x, meter.y, 100.0F, 40.0F));
    ASSERT_EQ(drawn.polylines.size(), 1U);
    EXPECT_EQ(drawn.polylines[0].points.back(), meter.getMax());
    EXPECT_EQ(drawn.polylines[0].width, 3.0F);
    EXPECT_TRUE(std::ranges::any_of(drawn.texts, [](const haylen::ui::DrawListPlayer::DrawnText& text) { return text.content == "Level 0.5"; }));

    frames(2);
    EXPECT_EQ(script.lua("return paints"), "1") << "A node records its drawings again only once its paint changed.";
    gui->set("meter", haylen::core::Json::parse(R"({"level": 1})"));
    frames(1);
    EXPECT_EQ(script.lua("return paints"), "2");

    // clang-format off
    script.runLua(R"(
        ui.addComponent('oddLine', {paint = function(_, _, list) list[1] = {draw = 'line', points = {0, 0, 4}} end})
        ui.addComponent('lostClip', {paint = function(_, _, list) list[1] = {draw = 'unclip'} end})
        ui.addComponent('boxlessShape', {paint = function(_, _, list) list[1] = {draw = 'shape', color = '#FFFFFF'} end})
        ui.addComponent('sizedLine', {paint = function(_, _, list) list[1] = {draw = 'line', points = {}, size = 2} end})
    )");
    // clang-format on
    EXPECT_NE(paintError("oddLine").find("are one list of numbers, x then y for each point."), std::string::npos);
    EXPECT_NE(paintError("lostClip").find("ends a clip with \"unclip\" only after a \"clip\""), std::string::npos);
    EXPECT_NE(paintError("boxlessShape").find("needs its \"bounds\""), std::string::npos);
    EXPECT_NE(paintError("sizedLine").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('twoWays', {build = 2})").find("the function \"paint\", which records the drawings of a node into a list, or both."), std::string::npos);
}

// The function that paints a node may close another GUI, which draws no more in that frame, and never the GUI that it draws in.
TEST_F(ComponentTest, ClosesAnotherGuiWhileAKindOfAScriptPaints) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        ui.addComponent('curtain', {paint = function()
            refusal = select(2, pcall(function() stage:close() end))
            notice:close()
        end})
        stage = ui.mount(ui.column{ui.node('curtain', {id = 'curtain', width = 100, height = 40})})
        notice = ui.mount(ui.column{ui.label{text = 'Notice'}})
    )");
    // clang-format on
    frames(2);
    EXPECT_NE(script.lua("return tostring(refusal)").find("The GUI cannot replace nodes or unmount while it draws"), std::string::npos);
    EXPECT_EQ(script.lua("return tostring(stage.mounted) .. ' ' .. tostring(notice.mounted)"), "true false");
}

// A kind of a script gives its nodes the look of its style and of their variant under the theme, and its drawings take the boxes and the text colors of its parts as the node resolves them.
TEST_F(ComponentTest, StylesTheNodesOfAKindOfAScriptWithItsStyleAndItsVariants) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        ui.addComponent('statTile', {
            properties = {share = 1},
            parts = {'bar', 'value'},
            style = {background = '#102030', bar = {background = '#405060'}, value = {color = '#708090'}},
            variants = {good = {bar = {background = '#33AA55'}}},
            paint = function(tile, bounds, list)
                list[#list + 1] = {draw = 'box', part = 'bar', bounds = {x = 0, y = 0, width = bounds.width * tile.share, height = 6}}
                list[#list + 1] = {draw = 'text', bounds = bounds, text = 'Sales', part = 'value'}
            end,
        })
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "statTile", "id": "tile", "share": 0.5, "width": 200, "height": 60}]})");
    frames();
    const haylen::math::Rect2D tile = getBounds(*gui, "tile");
    EXPECT_EQ(findShape(0x102030FF), tile);
    EXPECT_EQ(findShape(0x405060FF), haylen::math::Rect2D(tile.x, tile.y, 100.0F, 6.0F));
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(getUi());
    const auto sales = std::ranges::find_if(drawn.texts, [](const haylen::ui::DrawListPlayer::DrawnText& text) { return text.content == "Sales"; });
    ASSERT_NE(sales, drawn.texts.end());
    EXPECT_EQ(sales->style.color, haylen::math::Color::fromHex(0x708090FF));

    gui->set("tile", haylen::core::Json::parse(R"({"variant": "good"})"));
    frames();
    EXPECT_EQ(findShape(0x33AA55FF), haylen::math::Rect2D(tile.x, tile.y, 100.0F, 6.0F));
    EXPECT_FALSE(findShape(0x405060FF).has_value());

    // clang-format off
    script.runLua(R"(
        ui.addComponent('lostBox', {paint = function(_, bounds, list) list[1] = {draw = 'box', bounds = bounds} end})
        ui.addComponent('strangeBox', {parts = {'bar'}, paint = function(_, bounds, list) list[1] = {draw = 'box', part = 'knob', bounds = bounds} end})
    )");
    // clang-format on
    EXPECT_NE(paintError("lostBox").find("needs its \"part\""), std::string::npos);
    EXPECT_NE(paintError("strangeBox").find("names the part \"knob\", which the \"parts\" of the kind do not hold."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('knobTile', {parts = {'bar'}, style = {knob = {background = '#FFFFFF'}}, build = print})").find("names no part of a \"knobTile\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('knobTile', {variants = {good = {knob = {background = '#FFFFFF'}}}, build = print})").find("The property \"variants.good.knob\" of a \"knobTile\""), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('knobTile', {variants = 2, build = print})").find("must map the name of each variant to its style"), std::string::npos);
}

// A kind of a script declares style properties, which its style, its variants and the theme set for the node and its parts, and its function `paint` reads them in the style that it receives and runs again when they change.
TEST_F(ComponentTest, PaintsAKindOfAScriptWithTheStylePropertiesItDeclares) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        trackWidth = 0
        ui.addComponent('gauge', {
            parts = {'track'},
            styleProperties = {needle = '#C0392B', needleWidth = 3},
            style = {properties = {needle = '#2E9E62'}, track = {properties = {needleWidth = 2}}},
            variants = {warn = {properties = {needle = '#E67E22', needleWidth = 5}}},
            paint = function(_, bounds, list, style)
                list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = style.needleWidth, height = bounds.height}, color = style.needle}
                trackWidth = style.track.needleWidth
            end,
        })
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "gauge", "id": "fuel", "width": 200, "height": 40}]})");
    frames();
    const haylen::math::Rect2D fuel = getBounds(*gui, "fuel");
    EXPECT_EQ(findShape(0x2E9E62FF), haylen::math::Rect2D(fuel.x, fuel.y, 3.0F, 40.0F));
    EXPECT_EQ(script.lua("return tostring(trackWidth == 2)"), "true");

    gui->set("fuel", haylen::core::Json::parse(R"({"variant": "warn"})"));
    frames();
    EXPECT_EQ(findShape(0xE67E22FF), haylen::math::Rect2D(fuel.x, fuel.y, 5.0F, 40.0F));

    EXPECT_THROW(gui->set("fuel", haylen::core::Json::parse(R"({"style": {"properties": {"needles": "#FFFFFF"}}})")), std::invalid_argument);
    EXPECT_NE(script.lua("ui.addComponent('dial', {styleProperties = {needle = true}, build = print})").find("takes a color or a finite number as its initial value."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('dial', {parts = {'needle'}, styleProperties = {needle = 1}, build = print})").find("has the name of a part of the kind."), std::string::npos);
    EXPECT_NE(script.lua("ui.addComponent('dial', {styleProperties = {needle = 1}, style = {properties = {needle = 'accent'}}, build = print})").find("takes a number, as the style property \"needle\" of a \"dial\" does."), std::string::npos);
}

// The style properties of a kind of a script move through the transitions of its style, and its function `paint` receives the value of each frame of the motion.
TEST_F(ComponentTest, MovesTheStylePropertiesOfAKindOfAScriptThroughItsTransitions) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        needleWidth = 0
        ui.addComponent('gauge', {
            styleProperties = {needle = '#2E9E62', needleWidth = 2},
            style = {transitions = {needleWidth = {duration = 0.2, easing = {0, 0, 1, 1}}}},
            variants = {warn = {properties = {needle = '#E67E22', needleWidth = 6}}},
            paint = function(_, bounds, list, style)
                list[#list + 1] = {draw = 'shape', bounds = {x = 0, y = 0, width = style.needleWidth, height = bounds.height}, color = style.needle}
                needleWidth = style.needleWidth
            end,
        })
    )");
    // clang-format on
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "gauge", "id": "fuel", "width": 200, "height": 40}]})");
    frames();
    gui->set("fuel", haylen::core::Json::parse(R"({"variant": "warn"})"));
    frames(4);
    EXPECT_EQ(script.lua("return tostring(needleWidth > 2 and needleWidth < 6)"), "true");
    EXPECT_TRUE(findShape(0xE67E22FF).has_value());

    frames(20);
    EXPECT_EQ(script.lua("return tostring(needleWidth == 6)"), "true");
}

// A script describes to screen readers the pieces that a play area draws, every frame if it likes, and hears the actions of a screen reader on them as an event of the node.
TEST_F(ComponentTest, DescribesTheElementsThatAPlayAreaDrawsFromLua) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        accessibility = require('haylen.accessibility')
        accessibility.setTreeEnabled(true)
        acted = ''
        board = ui.mount(ui.column{ui.playArea{id = 'board', accessibilityLabel = 'Board', width = 300, height = 200, onAccessibilityAction = function(event)
            acted = event.element .. ' ' .. event.action
        end}}, {placement = 'screen'})
        pieces = {
            {id = 'rook', bounds = {x = 10, y = 10, width = 40, height = 40}, role = 'button', roleDescription = 'Chess piece', label = 'Rook', selected = true, actions = {'activate'}},
            {id = 'rookMoves', parent = 'rook', bounds = {x = 10, y = 60, width = 40, height = 40}, role = 'text', label = 'Three moves'},
        }
        board:describeElements('board', pieces)
        function find(label)
            for _, element in ipairs(accessibility.elements()) do
                if element.label == label then return element end
            end
        end
    )");
    // clang-format on
    script.frames(2);
    EXPECT_EQ(script.lua("local rook = find('Rook') return rook.role .. ' ' .. rook.roleDescription .. ' ' .. tostring(rook.selected) .. ' ' .. tostring(find('Three moves').parent == rook.id) .. ' ' .. tostring(rook.parent == find('Board').id)"), "button Chess piece true true true");

    script.runLua("board:describeElements('board', pieces) accessibility.perform(find('Rook').id, 'activate')");
    script.frames(2);
    EXPECT_EQ(script.lua("return acted"), "rook activate");

    EXPECT_NE(script.lua("board:describeElements('board', {{id = 'pawn', size = 2}})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(script.lua("board:describeElements('board', {{id = 'pawn', actions = {'replaceText'}}})").find("takes the states"), std::string::npos);
    EXPECT_NE(script.lua("board:describeElements('board', {'pawn'})").find("holds element tables, not a string."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A script edits a long document through the commands of the editor, hears whether its text is the saved one and reads the text back whole.
TEST_F(ComponentTest, EditsADocumentOfAScriptThroughTheCommandsOfTheEditor) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        saved = nil
        doc = ui.mount(ui.column{ui.textEditor{id = 'code', document = 'main.lua', value = 'one\ntwo\nthree', onChange = function(event)
            saved = event.saved
        end}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(1);
    script.runLua("doc:command('code', 'markSaved') doc:command('code', 'goToLine', {line = 3}) doc:command('code', 'focus')");
    script.frames(2);
    getEngine().handleEvent({.type = haylen::platform::Event::Type::Character, .character = U'>'});
    script.frames(2);
    EXPECT_EQ(script.lua("return doc:get('code').value .. ' ' .. tostring(saved)"), "one\ntwo\n>three false");

    script.runLua("doc:command('code', 'undo')");
    script.frames(2);
    EXPECT_EQ(script.lua("return tostring(saved)"), "true");
    EXPECT_NE(script.lua("doc:command('code', 'goToLine', {line = 0})").find("The \"goToLine\" command of a \"textEditor\" takes a table with \"line\", the number of a line from 1."), std::string::npos);
    EXPECT_NE(script.lua("doc:command('code', 'undo', {steps = 2})").find("The \"undo\" command of a \"textEditor\" takes no arguments."), std::string::npos);
}

// A script gives a code editor rules of its own, marks and decorates its lines and folds its blocks.
TEST_F(ComponentTest, DecoratesFoldsMapsAndComparesACodeEditorOfAScript) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        doc = ui.mount(ui.column{ui.codeEditor{id = 'code', value = 'let x', codeLanguage = {name = 'tiny', keywords = {keyword = {'let'}}}, markers = {{line = 1}, {line = 1, kind = 'warning'}}}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(2);
    EXPECT_EQ(script.lua("local code = doc:get('code') return code.codeLanguage.name .. ' ' .. code.markers[1].kind .. ' ' .. code.markers[2].kind .. ' ' .. tostring(code.lineNumbers)"), "tiny breakpoint warning true");
    EXPECT_NE(script.lua("doc:set('code', {codeLanguage = 'cobol'})").find("The property \"codeLanguage\" of a \"codeEditor\" names the built-in rules \"lua\", \"json\" or \"shader\", or is a table of rules."), std::string::npos);
    script.runLua("doc:set('code', {minimap = true, decorations = {{line = 1, from = 1, to = 3, severity = 'warning', message = 'Unknown.'}}}) doc:command('code', 'foldAll')");
    script.frames(1);
    EXPECT_EQ(script.lua("local code = doc:get('code') local item = code.decorations[1] return tostring(code.minimap) .. ' ' .. item.severity .. ' ' .. item.from .. ' ' .. item.to .. ' ' .. item.message"), "true warning 1 3 Unknown.");
    EXPECT_EQ(script.lua("doc:set('code', {compare = {text = 'let y', view = 'sideBySide'}}) local compare = doc:get('code').compare return compare.text .. ' ' .. compare.view"), "let y sideBySide");
    EXPECT_NE(script.lua("doc:set('code', {compare = {text = 'let y', view = 'split'}})").find("The property \"compare\" of a \"codeEditor\" must be a table such as"), std::string::npos);
    EXPECT_NE(script.lua("doc:command('code', 'unfold', {line = 'one'})").find("The \"unfold\" command of a \"codeEditor\" takes a table with \"line\", the number of a line from 1."), std::string::npos);
    EXPECT_NE(script.lua("doc:set('code', {markers = {{line = 0}}})").find("The property \"markers\" of a \"codeEditor\" takes the number of a line from 1 in \"line\" of every mark."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A script styles the text of a rich text editor through its commands, hears the format at the caret and reads the styles back as markup.
TEST_F(ComponentTest, StylesTheTextOfARichTextEditorOfAScript) {
    test::LuaFixture& script = getLuaFixture();
    // clang-format off
    script.runLua(R"(
        ui = require('haylen.ui')
        formats = {}
        doc = ui.mount(ui.column{ui.richTextEditor{id = 'notes', markup = 'Milk [lb]2[rb]', onFormat = function(event)
            formats[#formats + 1] = tostring(event.bold) .. ' ' .. event.list
        end}}, {placement = 'screen'})
    )");
    // clang-format on
    script.frames(2);
    script.runLua("doc:command('notes', 'selectAll') doc:command('notes', 'bold') doc:command('notes', 'list', {kind = 'bullet'})");
    script.frames(2);
    EXPECT_EQ(script.lua("return doc:get('notes').markup .. ' ' .. doc:get('notes').value"), "[ul][b]Milk [lb]2[rb][/b][/ul] Milk [2]");
    EXPECT_EQ(script.lua("return formats[1] .. ', ' .. formats[#formats]"), "false none, true bullet");
    EXPECT_NE(script.lua("doc:set('notes', {markup = '[img=a.png]'})").find("The property \"markup\" of a \"richTextEditor\" holds an image, an icon or a pause, which the rich text editor does not edit."), std::string::npos);
    EXPECT_NE(script.lua("doc:command('notes', 'list', {kind = 'none'})").find("The \"list\" command of a \"richTextEditor\" takes a table with \"kind\", \"bullet\" or \"numbered\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

} // namespace haylen::lua::ui
