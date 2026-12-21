#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/UiPlugin.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

class UiLuaTest : public ::testing::Test {
  protected:
    haylen::core::Engine& getEngine() {
        return fixture.engine();
    }

    void pointer(haylen::platform::Event::Type type, haylen::math::Vec2 point) {
        haylen::platform::Event event;
        event.type = type;
        event.position = getEngine().getService<haylen::graphics::Viewport>().toFramebuffer(point + getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin());
        getEngine().handleEvent(event);
    }

    // Clicks the center of the bounds Lua reports for a node, which are in design coordinates.
    void click(const std::string& gui, const std::string& id) {
        const std::string center = fixture.lua("local b = " + gui + ":bounds('" + id + "') return b.x + b.width / 2 .. ',' .. b.y + b.height / 2");
        const std::size_t comma = center.find(',');
        ASSERT_NE(comma, std::string::npos) << center;
        const haylen::math::Vec2 point = haylen::math::Vec2{std::stof(center.substr(0, comma)), std::stof(center.substr(comma + 1))} - getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin();
        pointer(haylen::platform::Event::Type::MouseMove, point);
        fixture.frames(1);
        pointer(haylen::platform::Event::Type::MouseDown, point);
        fixture.frames(1);
        pointer(haylen::platform::Event::Type::MouseUp, point);
        fixture.frames(2);
    }

    void key(haylen::input::Key code) {
        for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::KeyDown, haylen::platform::Event::Type::KeyUp}) {
            haylen::platform::Event event;
            event.type = type;
            event.key = code;
            getEngine().handleEvent(event);
            fixture.frames(1);
        }
    }

    // A layer of a plugin above the GUIs that covers an area and takes the key F2.
    class PanelLayer final : public haylen::ui::Layer {
      public:
        explicit PanelLayer(const haylen::math::Rect& panelArea) : area(panelArea) {}

        [[nodiscard]] int getOrder() const noexcept override {
            return 10;
        }
        [[nodiscard]] bool hitTest(haylen::math::Vec2 point) const override {
            return area.contains(point);
        }
        bool handleKey(const haylen::ui::KeyEvent& event) override {
            return event.key == haylen::input::Key::F2;
        }

      private:
        haylen::math::Rect area;
    };

    test::LuaFixture fixture;
};

TEST_F(UiLuaTest, MountsTreesAndCallsHandlers) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        clicks = {}
        hud = ui.mount(ui.column{padding = 20,
            ui.label{id = 'day', text = 'Day 1'},
            ui.button{id = 'play', text = 'Play', onClick = function(event) clicks[#clicks + 1] = event.id .. ':' .. event.name .. ':' .. tostring(event.gui == hud) end},
            ui.checkbox{text = 'Music', onChange = function(event) clicks[#clicks + 1] = 'music ' .. tostring(event.checked) .. ' ' .. event.id end},
        }, {placement = 'screen', layer = 2, sharedFocus = true})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(hud.mounted) .. ' ' .. hud.placement .. ' ' .. tostring(hud.visible) .. ' ' .. tostring(hud:has('play'))"), "true screen true true");
    EXPECT_EQ(fixture.lua("local shared = hud.sharedFocus hud.sharedFocus = false return tostring(shared) .. ' ' .. tostring(hud.sharedFocus)"), "true false");
    EXPECT_EQ(fixture.lua("return hud:get('day').text .. ' ' .. tostring(hud:get('nothing'))"), "Day 1 nil");
    EXPECT_EQ(fixture.lua("return hud:bounds('play').height"), "64.0");

    click("hud", "play");
    click("hud", "#1");
    EXPECT_EQ(fixture.lua("return table.concat(clicks, ', ')"), "play:click:true, music true #1");

    // clang-format off
    fixture.runLua(R"(
        hud:set('day', {text = 'Day 2'})
        hud:set('play', {text = 'Go', onClick = function() clicks[#clicks + 1] = 'changed' end})
    )");
    // clang-format on
    fixture.frames(1);
    click("hud", "play");
    EXPECT_EQ(fixture.lua("return clicks[#clicks] .. ' ' .. hud:get('day').text .. ' ' .. hud:get('play').text"), "changed Day 2 Go");
}

TEST_F(UiLuaTest, TellsTheStatesOfANode) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        form = ui.mount(ui.column{
            ui.checkbox{id = 'remember', text = 'Remember', checked = true},
            ui.button{id = 'off', text = 'Off', enabled = false},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local states = form:states('remember') return tostring(states.checked) .. ' ' .. tostring(states.disabled)"), "true nil");
    EXPECT_EQ(fixture.lua("return tostring(form:states('off').disabled)"), "true");
    EXPECT_EQ(fixture.lua("return select(2, pcall(form.states, form, 'nothing'))"), "The GUI has no node with the id \"nothing\".");
}

TEST_F(UiLuaTest, MeasuresTheRootAtAWidth) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        card = ui.mount(ui.card{width = 300, height = 200}, {placement = 'screen'})
        note = ui.mount(ui.label{text = 'A long line of words that wraps onto more lines once its column grows narrow.'}, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return string.format('%d', card:measure(500).y)"), "200");
    EXPECT_EQ(fixture.lua("return tostring(note:measure(120).y > note:measure(2000).y)"), "true");
    EXPECT_EQ(fixture.lua("return select(2, pcall(card.measure, card, 0))"), "A GUI measures at a width that is a positive number.");
}

TEST_F(UiLuaTest, GivesThePointerToTheGuiOfTheHigherLayer) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        clicks = {}
        local function record(event) clicks[#clicks + 1] = event.id end
        page = ui.mount(ui.column{
            ui.button{id = 'under', text = 'Under', width = 600, height = 200, onClick = record},
            ui.scroll{id = 'list', width = 600, height = 400, ui.column{ui.button{id = 'row', text = 'Row', width = 600, height = 120, onClick = record}}},
        }, {placement = 'screen'})
        card = ui.mount(ui.column{
            ui.button{id = 'overButton', text = 'Over', width = 300, height = 120, onClick = record},
            ui.card{id = 'overList', width = 400, height = 300, ui.button{id = 'overRow', text = 'Over the list', onClick = record}},
        }, {placement = 'screen', layer = 100})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_EQ(fixture.lua("local b = card:bounds('overList') local l = page:bounds('list') return tostring(b.y < l.y + l.height and b.y + b.height > l.y)"), "true");

    click("card", "overButton");
    click("card", "overRow");
    click("page", "row");
    EXPECT_EQ(fixture.lua("return table.concat(clicks, ', ')"), "overButton, overRow");
}

TEST_F(UiLuaTest, PublishesMountsAndEndsWhatGuisOwn) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        events = require('haylen.events')
        timer = require('haylen.timer')
        heard = {}
        events.on('guiMounted', function(event) mounted = event.gui end)
        events.on('guiUnmounted', function(event) heard[#heard + 1] = 'unmounted ' .. tostring(event.gui == hud) end)
        hud = ui.mount(ui.label{text = 'Day 1'})
        ticks = 0
        timer.every(0.01, function() ticks = ticks + 1 end, {owner = hud})
        events.on('score', function() heard[#heard + 1] = 'score' end, {owner = hud})
    )");
    // clang-format on
    fixture.frames(2);
    fixture.runLua("hud:unmount() events.emit('score')");
    const std::string ticks = fixture.lua("return ticks");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tostring(mounted == hud) .. ' ' .. table.concat(heard, ', ')"), "true unmounted true");
    EXPECT_EQ(fixture.lua("return ticks"), ticks);
    EXPECT_NE(ticks, "0");

    // GUIs mounted from C++ reach C++ listeners with their pointer and Lua listeners with a table without a GUI.
    haylen::ui::UiPlugin& plugin = getEngine().getService<haylen::ui::UiPlugin>();
    std::shared_ptr<haylen::ui::Gui> received;
    // clang-format off
    const haylen::core::ScopedConnection listener(getEngine().getEvents().on<haylen::ui::UiPlugin::GuiMounted>([&](const haylen::ui::UiPlugin::GuiMounted& mounted, haylen::core::EventBus::Event&) {
        received = mounted.gui;
    }));
    // clang-format on
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui(haylen::core::Json::parse(R"({"kind": "label", "text": "native"})"));
    plugin.mount(gui, 3);
    EXPECT_EQ(received, gui);
    EXPECT_EQ(fixture.lua("return tostring(mounted)"), "nil");
    EXPECT_THROW(plugin.mount(gui), std::invalid_argument);
    EXPECT_TRUE(plugin.unmount(*gui));
    EXPECT_FALSE(plugin.unmount(*gui));
}

TEST_F(UiLuaTest, MountsDeeplyNestedTrees) {
    fixture.runLua("ui = require('haylen.ui') function nested(levels) local node = ui.label{id = 'leaf', text = 'deep'} for level = 2, levels do node = ui.column{node} end return node end");
    fixture.runLua("deep = ui.mount(nested(64), {placement = 'screen'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return deep:get('leaf').text"), "deep");
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_NE(fixture.lua("ui.mount(nested(65))").find("limited to 64 levels"), std::string::npos);

    // A table that holds itself, or shares its children until the tree outgrows a GUI, fails instead of converting without end.
    EXPECT_NE(fixture.lua("local c = ui.column{} c[1] = c ui.mount(c)").find("limited to 64 levels"), std::string::npos);
    EXPECT_NE(fixture.lua("local c = ui.column{} c[1] = c ui.mount(ui.column{id = 'list'}):replaceChildren('list', {c})").find("limited to 64 levels"), std::string::npos);
    EXPECT_NE(fixture.lua("local node = ui.label{} for level = 1, 40 do node = ui.column{node, node} end ui.mount(node)").find("20000 nodes"), std::string::npos);
}

TEST_F(UiLuaTest, ChangesHandlersOnlyAfterTheGuiAcceptsTheChange) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        clicks = {}
        hud = ui.mount(ui.column{id = 'list', ui.button{id = 'play', text = 'Play', onClick = function() clicks[#clicks + 1] = 'old' end}}, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_NE(fixture.lua("hud:set('play', {colour = 'red', onClick = function() clicks[#clicks + 1] = 'set' end})").find("The property \"colour\" of a \"button\" does not exist."), std::string::npos);
    EXPECT_NE(fixture.lua("hud:replaceChildren('list', {ui.button{id = 'play', onClick = function() clicks[#clicks + 1] = 'replaced' end}, ui.label{id = 'list'}})").find("used more than once"), std::string::npos);
    EXPECT_NE(fixture.lua("hud:set('missing', {onClick = function() end})").find("no node with the id \"missing\""), std::string::npos);
    click("hud", "play");
    EXPECT_EQ(fixture.lua("return table.concat(clicks, ',')"), "old");

    // A node built anew by a replace keeps none of the handlers of the node it replaced.
    fixture.runLua("hud:replaceChildren('list', {ui.button{id = 'play', text = 'Play'}})");
    fixture.frames(1);
    click("hud", "play");
    EXPECT_EQ(fixture.lua("return table.concat(clicks, ',')"), "old");

    fixture.runLua("hud:set('play', {onClick = function() clicks[#clicks + 1] = 'new' end})");
    click("hud", "play");
    EXPECT_EQ(fixture.lua("return tostring(hud:removeHandler('play', 'click')) .. ' ' .. tostring(hud:removeHandler('play', 'click'))"), "true false");
    click("hud", "play");
    EXPECT_EQ(fixture.lua("return table.concat(clicks, ',')"), "old,new");
    EXPECT_NE(fixture.lua("hud:removeHandler('missing', 'click')").find("no node with the id \"missing\""), std::string::npos);
}

TEST_F(UiLuaTest, HandsEventValuesAndListenersToLua) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        seen = {}
        heard = {}
        listener = ui.onEvent(function(event) heard[#heard + 1] = event.id .. ':' .. event.name .. ':' .. tostring(event.gui == menu) end)
        menu = ui.mount(ui.column{
            ui.list{id = 'slots', items = {{id = 'slot1', text = 'Slot 1'}}, onSelect = function(event) seen[#seen + 1] = event.id .. ' ' .. event.name .. ' ' .. event.item end},
            ui.dialog{id = 'quit', buttons = {{id = 'stay', text = 'Stay'}, {id = 'leave', text = 'Leave'}}, onAnswer = function(event) seen[#seen + 1] = event.id .. ' ' .. event.button end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    // The dialog focuses its last button without showing the ring, and the first Enter shows the ring and presses it.
    for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::KeyDown, haylen::platform::Event::Type::KeyUp}) {
        getEngine().handleEvent({.type = type, .key = haylen::input::Key::Enter});
        fixture.frames(1);
    }

    fixture.frames(2);
    click("menu", "slots");
    EXPECT_EQ(fixture.lua("return table.concat(seen, ',')"), "quit leave,slots select slot1");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ',')"), "quit:focus:true,quit:answer:true,slots:focus:true,slots:select:true,quit:blur:true");

    fixture.runLua("listener:disconnect()");
    click("menu", "slots");
    EXPECT_EQ(fixture.lua("return #heard .. ' ' .. #seen"), "5 3");

    // Lua turns an empty table into an empty JSON object, and list properties read it as an empty list.
    EXPECT_EQ(fixture.lua("ui.mount(ui.column{ui.list{items = {}}, ui.tree{items = {}, expanded = {}}, ui.table{columns = {}, rows = {}}, ui.dialog{buttons = {}}}) return 'ok'"), "ok");
    EXPECT_NE(fixture.lua("listener = ui.onEvent('not a function')").find("error: "), std::string::npos);
}

TEST_F(UiLuaTest, EndsEventListenersWithTheirOwner) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        scene = require('haylen.scene')
        heard = {}
        menu = ui.mount(ui.button{id = 'play', text = 'Play'}, {placement = 'screen'})
        scene.push({enter = function(self)
            ui.onEvent(function(event) if event.name == 'click' then heard[#heard + 1] = event.id end end, {owner = self})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    click("menu", "play");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ',')"), "play");

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    click("menu", "play");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ',')"), "play");
    EXPECT_NE(fixture.lua("ui.onEvent(function() end, {depth = 1})").find("Unknown option \"depth\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.onEvent(function() end, {owner = 3})").find("An owner must be a table or a userdata"), std::string::npos);
}

TEST_F(UiLuaTest, ReplacesChildrenAndUnmounts) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        picked = {}
        menu = ui.mount(ui.node('column', {id = 'list', children = {ui.button{id = 'old', text = 'Old', onClick = function() end}}}), {placement = 'screen'})
        menu:replaceChildren('list', {ui.button{id = 'new', text = 'New', onClick = function(e) picked[#picked + 1] = e.id end}})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(menu:has('old')) .. tostring(menu:has('new'))"), "falsetrue");
    click("menu", "new");
    EXPECT_EQ(fixture.lua("return table.concat(picked, ',')"), "new");

    EXPECT_NE(fixture.lua("menu:replaceChildren('list', {ui.label{id = 'list'}})").find("used more than once"), std::string::npos);
    EXPECT_EQ(fixture.lua("menu.visible = false return tostring(menu.visible)"), "false");
    EXPECT_EQ(fixture.lua("return tostring(menu:unmount()) .. tostring(menu:unmount()) .. tostring(menu.mounted)"), "truefalsefalse");
    EXPECT_NE(fixture.lua("menu:set('new', {text = 'x'})").find("not mounted"), std::string::npos);
}

TEST_F(UiLuaTest, ReportsMistakes) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_NE(fixture.lua("ui.node('spaceship')").find("no UI component kind named \"spaceship\""), std::string::npos);
    EXPECT_NE(fixture.lua("return ui.spaceship").find("\"haylen.ui\" has no member \"spaceship\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{id = '#1'})").find("reserved"), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.column{ui.label{}, children = {}})").find("not both"), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{}, {placement = 'floor'})").find("must be \"safe\" or \"screen\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{}, {depth = 1})").find("Unknown option \"depth\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{text = function() end})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount({kind = 'label', [true] = 1})").find("keys must be strings"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        broken = ui.mount(ui.button{id = 'boom', text = 'Boom', onClick = function() error('handler failed') end}, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(1);
    click("broken", "boom");
    ASSERT_NE(getEngine().getError(), nullptr);
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("handler failed"), std::string::npos);
}

TEST_F(UiLuaTest, PassesTheKeyboardOptionsOfTextComponents) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        form = ui.mount(ui.column{
            ui.textField{id = 'mail', keyboard = 'email', returnKey = 'next', autocorrect = false, autocapitalize = 'words', maxLength = 40},
            ui.textArea{id = 'notes', returnKey = 'send'},
            ui.numberField{id = 'age', decimals = 1, returnKey = 'done'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(1);
    using TextInput = haylen::platform::TextInput;
    const std::vector<TextInput::Field>& fields = fixture.device().getPlatformTextInput().getVisibleFields();
    ASSERT_EQ(fields.size(), 3U);
    EXPECT_EQ(fields[0].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Email, .returnKey = TextInput::ReturnKey::Next, .capitalization = TextInput::Capitalization::Words, .autocorrect = false, .maxLength = 40}));
    EXPECT_EQ(fields[1].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Multiline, .returnKey = TextInput::ReturnKey::Send}));
    EXPECT_EQ(fields[2].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Decimal, .returnKey = TextInput::ReturnKey::Done, .capitalization = TextInput::Capitalization::None, .autocorrect = false}));

    fixture.runLua("form:set('mail', {keyboard = 'url'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getPlatformTextInput().getVisibleFields()[0].options.keyboard, TextInput::Keyboard::Url);
    EXPECT_NE(fixture.lua("ui.mount(ui.textField{keyboard = 'multiline'})").find("The property \"keyboard\" of a \"textField\" must be \"text\", \"number\", \"decimal\", \"phone\", \"email\", \"url\" or \"search\"."), std::string::npos) << "Text areas and secret fields own those keyboards.";
    EXPECT_NE(fixture.lua("ui.mount(ui.secretField{autocapitalize = 'shout'})").find("The property \"autocapitalize\" of a \"secretField\" must be \"none\", \"sentences\", \"words\" or \"characters\"."), std::string::npos);
}

// The UI takes a direction for all of it, and a node takes one for itself and its children.
TEST_F(UiLuaTest, SetsTheDirectionOfTheUiAndOfNodes) {
    fixture.runLua("ui = require('haylen.ui') localization = require('haylen.localization')");
    EXPECT_EQ(fixture.lua("local set, drawn = ui.direction() return set .. ' ' .. drawn"), "leftToRight leftToRight");
    fixture.runLua("ui.setDirection('rightToLeft')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local set, drawn = ui.direction() return set .. ' ' .. drawn"), "rightToLeft rightToLeft");
    fixture.runLua("localization.add('en', {}) localization.add('he', {['@direction'] = 'rightToLeft'}) ui.setDirection('auto')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local set, drawn = ui.direction() return set .. ' ' .. drawn"), "auto leftToRight");
    fixture.runLua("localization.setLanguage('he')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local set, drawn = ui.direction() return set .. ' ' .. drawn"), "auto rightToLeft");

    fixture.runLua("doc = ui.mount(ui.row{direction = 'leftToRight', language = 'he', gap = 10, ui.button{id = 'a', text = 'A'}, ui.button{id = 'b', text = 'B'}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(doc:bounds('a').x < doc:bounds('b').x)"), "true");
    fixture.runLua("doc:set('a', {direction = 'inherit'}) doc:unmount() doc = ui.mount(ui.row{gap = 10, ui.button{id = 'a', text = 'A'}, ui.button{id = 'b', text = 'B'}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(doc:bounds('a').x > doc:bounds('b').x)"), "true");
    EXPECT_NE(fixture.lua("ui.mount(ui.label{text = 'x', direction = 'up'})").find("The property \"direction\" of a \"label\" must be \"inherit\", \"leftToRight\" or \"rightToLeft\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.setDirection('up')").find("up"), std::string::npos);
}

TEST_F(UiLuaTest, SwitchesThemesAndReadsInputCapture) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return ui.theme() .. ' ' .. table.concat(ui.themes(), ',')"), "dark dark,darkHighContrast,debug,light,lightHighContrast");
    EXPECT_EQ(fixture.lua("ui.setTheme('light') return ui.theme()"), "light");
    EXPECT_NE(fixture.lua("ui.setTheme('marble')").find("no theme named \"marble\""), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(ui.usingPointer()) .. tostring(ui.usingKeyboard())"), "falsefalse");
    EXPECT_EQ(fixture.lua("local kinds = ui.kinds() return #kinds .. ' ' .. kinds[1]"), "71 accordion");
    EXPECT_NE(fixture.lua("ui.loadTheme('themes/none.json')").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'pixel', fontFiles = {pixel = 'fonts/none.ttf'}}, 'dark')").find("error: "), std::string::npos);
}

// The functions of Lua answer from the router of input, so a layer that a plugin puts above the GUIs uses the pointer and the keyboard as a GUI does.
TEST_F(UiLuaTest, AnswersWhetherALayerOfAPluginUsesThePointerAndTheKeyboard) {
    fixture.runLua("ui = require('haylen.ui')");
    haylen::core::LifetimeSource owner;
    getEngine().getService<haylen::ui::UiPlugin>().addLayer(std::make_shared<PanelLayer>(haylen::math::Rect{1400.0F, 800.0F, 200.0F, 200.0F}), owner.getLifetime());
    pointer(haylen::platform::Event::Type::MouseMove, {200.0F, 200.0F});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(ui.usingPointer()) .. tostring(ui.usingKeyboard())"), "falsefalse");

    pointer(haylen::platform::Event::Type::MouseMove, {1500.0F, 900.0F});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(ui.usingPointer())"), "true");

    for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::KeyDown, haylen::platform::Event::Type::KeyUp}) {
        haylen::platform::Event event;
        event.type = type;
        event.key = haylen::input::Key::F2;
        getEngine().handleEvent(event);
        fixture.frames(1);
        EXPECT_EQ(fixture.lua("return tostring(ui.usingKeyboard())"), type == haylen::platform::Event::Type::KeyDown ? "true" : "false");
    }

    owner.end();
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(ui.usingPointer())"), "false");
}

TEST_F(UiLuaTest, HandsTheEventsOfEveryKindToTheHandlersThatAnswerThem) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        heard = {}
        function note(event) heard[#heard + 1] = event.id .. ':' .. event.name end
        gui = ui.mount(ui.column{id = 'box',
            ui.card{id = 'card', width = 300, height = 200, onMount = note, onUnmount = note, onShow = note, onPress = note, onRelease = note},
            ui.label{id = 'plain', text = 'Plain'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "card:mount card:show");

    click("gui", "card");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "card:mount card:show card:press card:release");
    fixture.runLua("gui:removeHandler('card', 'press') heard = {}");
    click("gui", "card");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "card:release");

    // The unmount handler of a node that leaves runs before the change returns, and the handlers of the nodes that arrive answer from the next draw.
    fixture.runLua("heard = {} gui:replaceChildren('box', {ui.card{id = 'card', onMount = note, onUnmount = note}}) heard[#heard + 1] = 'returned'");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "card:unmount returned card:mount");
    fixture.runLua("heard = {} gui:unmount() heard[#heard + 1] = 'returned'");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "card:unmount returned");

    // A failing unmount handler shows the error screen and still lets the GUI change.
    fixture.runLua("broken = ui.mount(ui.column{id = 'box', ui.card{id = 'gone', onUnmount = function() error('unmount failed') end}})");
    fixture.frames(2);
    fixture.runLua("broken:replaceChildren('box', {ui.label{id = 'after', text = 'After'}})");
    EXPECT_EQ(fixture.lua("return tostring(broken:has('after')) .. ' ' .. tostring(broken:has('gone'))"), "true false");
    ASSERT_NE(getEngine().getError(), nullptr);
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("unmount failed"), std::string::npos);
}

// A handler that unmounts its GUI ends the events of that GUI that were still waiting in the same frame.
TEST_F(UiLuaTest, DropsTheEventsOfAGuiThatAHandlerUnmounted) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        heard = {}
        gui = ui.mount(ui.column{
            ui.card{id = 'first', width = 100, height = 100, onMount = function(event) heard[#heard + 1] = event.id gui:unmount() end},
            ui.card{id = 'second', width = 100, height = 100, onMount = function(event) heard[#heard + 1] = event.id end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "first");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(UiLuaTest, StylesNodesWithStylesThemesAndCursors) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{
            ui.button{id = 'plain', text = 'Plain'},
            ui.row{id = 'styled', style = {metrics = {controlHeight = 100}, colors = {accent = '#FF2E9E62'}}, ui.button{id = 'inside', text = 'Plain'}},
            ui.panel{theme = 'light', ui.button{id = 'light', text = 'Light', cursor = 'pointingHand'}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return gui:bounds('plain').height .. ' ' .. gui:bounds('inside').height"), "64.0 100.0");
    fixture.runLua("gui:set('styled', {style = {metrics = {controlHeight = 80}}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return gui:bounds('inside').height"), "80.0");
    fixture.runLua("gui:set('styled', {style = {}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return gui:bounds('inside').height"), "64.0");

    EXPECT_NE(fixture.lua("gui:set('inside', {style = {metrics = {controlHeight = 'tall'}}})").find("The key \"metrics.controlHeight\" of the property \"style\" of a \"button\" needs a number, not \"tall\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{style = {fonts = {body = {bold = 'yes'}}}})").find("The key \"fonts.body.bold\" of the property \"style\" of a \"label\" needs true or false, not \"yes\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{theme = 4})").find("The property \"theme\" of a \"label\" must be a string."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{cursor = 'hand'})").find("The property \"cursor\" of a \"label\" must be \"default\""), std::string::npos);
}

TEST(UiLuaThemeTest, ReadsAndAddsThemes) {
    const std::vector<std::uint8_t> panel = test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/ui/panel.png", std::string(panel.begin(), panel.end())}});
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('accent'):toHex() .. ' ' .. ui.themeMetric('controlHeight') .. ' ' .. ui.themeMetric('caretWidth')"), "#FF4C7DFF 64.0 2.0");
    EXPECT_EQ(fixture.lua("return ui.themeColor('background'):toHex()"), "#FF101418");
    EXPECT_EQ(fixture.lua("local font = ui.themeFont('title') return font.font .. ' ' .. font.size .. ' ' .. tostring(ui.themeSurface('panel')) .. ' ' .. ui.themeImageFilter()"), "default 48.0 nil nearest");
    EXPECT_EQ(fixture.lua("return tostring(ui.themeFont('monospace').ligatures) .. ' ' .. tostring(ui.themeFont('body').ligatures)"), "false true");
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'joined', fonts = {body = {ligatures = 'no'}}})").find("The theme font \"body\" must set \"ligatures\" to \"true\" or \"false\"."), std::string::npos);

    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        return ui.addTheme({
            name = 'mint',
            imageFilter = 'linear',
            colors = {accent = '#FF00AA88'},
            metrics = {controlHeight = 80},
            fonts = {title = {size = 72}},
            surfaces = {panel = {image = 'ui/panel.png', slice = 4, padding = {1, 2, 3, 4}, tint = '#FF808080', colorize = true}},
        }, 'light')
    )"), "mint");
    // clang-format on
    fixture.runLua("ui.setTheme('mint')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('accent'):toHex() .. ' ' .. ui.themeColor('window'):toHex() .. ' ' .. ui.themeMetric('controlHeight') .. ' ' .. ui.themeFont('title').size .. ' ' .. ui.themeImageFilter()"), "#FF00AA88 #FFF4F5F9 80.0 72.0 linear");
    EXPECT_EQ(fixture.lua("local s = ui.themeSurface('panel') return tostring(s.slice):match('^haylen.NineSlice') .. ' ' .. s.scale .. ' ' .. table.concat(s.padding, ',') .. ' ' .. s.tint:toHex() .. ' ' .. tostring(s.colorize)"), "haylen.NineSlice 1.0 1.0,2.0,3.0,4.0 #FF808080 true");
    EXPECT_EQ(fixture.lua("return table.concat(ui.themes(), ',')"), "dark,darkHighContrast,debug,light,lightHighContrast,mint");

    EXPECT_NE(fixture.lua("ui.themeColor('purple')").find("The theme has no color role named \"purple\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.themeMetric('height')").find("The theme has no metric named \"height\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.themeFont('huge')").find("The theme has no font role named \"huge\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.themeSurface('floor')").find("The theme has no surface named \"floor\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.addTheme({colors = {}})").find("The table of \"ui.addTheme\" lacks the key \"name\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'x'}, 'marble')").find("no theme named \"marble\" to start from"), std::string::npos);
}

TEST(UiLuaThemeTest, FollowsTheContrastAndTransparencyOfTheSystem) {
    test::LuaFixture fixture;
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('text'):toHex() .. ' ' .. ui.themeColor('tooltip'):toHex()"), "#FFE8EAF2 #FF0F111A");

    // Higher contrast draws the high contrast theme the chosen theme names, which stays the chosen one, and reduced transparency draws the surfaces opaque.
    fixture.device().setAccessibilitySettings({.highContrast = true});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.theme() .. ' ' .. ui.themeColor('text'):toHex() .. ' ' .. ui.themeColor('focus'):toHex()"), "dark #FFFFFFFF #FFFFD60A");
    fixture.runLua("ui.setTheme('light')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('text'):toHex()"), "#FF000000");
    fixture.runLua("ui.setTheme(ui.addTheme({name = 'glass', colors = {tooltip = '#C01B1E2B'}}, 'light'))");
    fixture.device().setAccessibilitySettings({.reducedTransparency = true});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.themeColor('text'):toHex() .. ' ' .. ui.themeColor('tooltip'):toHex() .. ' ' .. ui.themeColor('hover'):toHex()"), "#FF1B1E2B #FF1B1E2B #0F000000");

    // An app theme takes the high contrast theme of its base, names another one or keeps itself with false.
    fixture.device().setAccessibilitySettings({.highContrast = true});
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        ui.addTheme({name = 'calm', colors = {text = '#FF102030'}}, 'dark')
        ui.addTheme({name = 'bold', colors = {text = '#FF00FF00'}, highContrast = false}, 'dark')
        ui.addTheme({name = 'soft', colors = {text = '#FF405060'}, highContrast = 'bold'}, 'dark')
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("ui.setTheme('calm') return ui.themeColor('text'):toHex()"), "#FFFFFFFF");
    EXPECT_EQ(fixture.lua("ui.setTheme('bold') return ui.themeColor('text'):toHex()"), "#FF00FF00");
    EXPECT_EQ(fixture.lua("ui.setTheme('soft') return ui.themeColor('text'):toHex()"), "#FF00FF00");
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'odd', highContrast = 3})").find("The high contrast theme of a theme must be the name of a theme or \"false\"."), std::string::npos);
    fixture.runLua("ui.addTheme({name = 'lost', highContrast = 'missing'})");
    EXPECT_NE(fixture.lua("ui.setTheme('lost')").find("The theme \"lost\" names the high contrast theme \"missing\", which the UI does not know."), std::string::npos);
}

// A panel, a card and a dialog with `glass` draw glass with the look of the theme, which makes the screen draw into an image the glass reads, where a glass shares the end of the pass of the glass before it while nothing drawn since then reaches what it reads, and reduced transparency draws them as plain surfaces of the opaque glass color, which reads nothing.
TEST(UiLuaThemeTest, DrawsGlassSurfacesPlainWhileTheSystemReducesTransparency) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        graphics2d = require('haylen.graphics2d')
        ui.mount(ui.column{
            ui.panel{glass = true, width = 400, height = 120, ui.label{text = 'Panel'}},
            ui.card{glass = true, width = 400, height = 120, ui.label{text = 'Card'}},
            ui.dialog{glass = true, title = 'Glass', message = 'Behind it the app shows through.'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return graphics2d.stats().passes"), "26");

    fixture.device().setAccessibilitySettings({.reducedTransparency = true});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return ui.themeColor('glass'):toHex() .. ' ' .. graphics2d.stats().passes"), "#FF1B1E2B 0");
    EXPECT_NE(fixture.lua("ui.mount(ui.panel{glass = 'yes'})").find("glass"), std::string::npos);
}

TEST(UiLuaThemeTest, ScalesTheTextWithTheSystemUnlessTheAppSetsAScale) {
    test::LuaFixture fixture;
    fixture.runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.label{id = 'title', text = 'Settings'}}, {placement = 'screen'})");
    fixture.frames(2);
    const std::string normal = fixture.lua("return gui:bounds('title').height");
    EXPECT_EQ(fixture.lua("local scale, system = ui.textScale() return scale .. ' ' .. tostring(system)"), "1.0 true");

    fixture.device().setAccessibilitySettings({.textScale = 2.0F, .textCurve = haylen::platform::TextCurve::uniform(2.0F)});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return ui.textScale()"), "2.0");
    EXPECT_GT(std::stof(fixture.lua("return gui:bounds('title').height")), std::stof(normal) * 1.5F);

    fixture.runLua("ui.setTextScale(1)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local scale, system = ui.textScale() return scale .. ' ' .. tostring(system)"), "1.0 false");
    EXPECT_EQ(fixture.lua("return gui:bounds('title').height"), normal);
    fixture.runLua("ui.setTextScale('system')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.textScale()"), "2.0");

    for (const char* value : {"0.25", "5", "'large'", "nil"}) {
        EXPECT_NE(fixture.lua(std::string("ui.setTextScale(") + value + ")").find("The text scale of the UI is a number from 0.5 to 4, or \"system\" to follow the text size of the system."), std::string::npos) << value;
    }
}

TEST_F(UiLuaTest, DrawsImmediateWindowsInsideScenes) {
    // clang-format off
    fixture.runLua(R"(
        imgui = require('haylen.imgui')
        scene = require('haylen.scene')
        results = {}
        scene.push({
            ui = function(self)
                local visible, open = imgui.beginWindow('Debug', {x = 10, y = 10, width = 500, height = 700, closable = true, menuBar = true})
                if visible then
                    if imgui.beginMenuBar() then
                        if imgui.beginMenu('File') then results.item = imgui.menuItem('Save', 'Ctrl+S', false, true) imgui.endMenu() end
                        imgui.endMenuBar()
                    end
                    imgui.text('Frame')
                    imgui.textColored('#FFFF0000', 'Red')
                    imgui.textWrapped('Wrapped text')
                    results.button = imgui.button('Press', 120, 40)
                    results.check = select(2, imgui.checkbox('Check', true))
                    results.slider = select(2, imgui.sliderFloat('Slide', 0.5, 0, 1))
                    results.sliderInt = select(2, imgui.sliderInt('Count', 3, 0, 9))
                    results.drag = select(2, imgui.dragFloat('Drag', 2, 0.1, 0, 10))
                    results.text = select(2, imgui.inputText('Name', 'Ana', 'hint'))
                    results.float = select(2, imgui.inputFloat('Float', 1.5))
                    results.int = select(2, imgui.inputInt('Int', 7))
                    results.color = select(2, imgui.colorEdit('Color', '#FF336699')):toHex()
                    results.combo = select(2, imgui.combo('Combo', 2, {'a', 'b', 'c'}))
                    imgui.selectable('Pick', false)
                    if imgui.treeNode('Tree') then imgui.text('Inside') imgui.treePop() end
                    imgui.collapsingHeader('Header')
                    imgui.separator() imgui.sameLine() imgui.spacing() imgui.dummy(4, 4)
                    if imgui.beginChild('child', 200, 60, true) then imgui.text('Child') end
                    imgui.endChild()
                    if imgui.beginTabBar('tabs') then
                        if imgui.beginTabItem('Tab') then imgui.text('Tab body') imgui.endTabItem() end
                        imgui.endTabBar()
                    end
                    if imgui.beginTable('table', 2) then
                        imgui.tableSetupColumn('A') imgui.tableSetupColumn('B') imgui.tableHeadersRow()
                        imgui.tableNextRow() imgui.tableNextColumn() imgui.text('1')
                        imgui.endTable()
                    end
                    imgui.progressBar(0.5, 200, 20, 'half')
                    imgui.plotLines('Lines', {1, 3, 2}) imgui.plotHistogram('Bars', {1, 2, 3})
                    imgui.image(require('haylen.graphics').whiteTexture(), 16, 16)
                    imgui.setNextItemWidth(100) imgui.pushId('scope') imgui.popId()
                    imgui.pushFont('default', 40) imgui.text('Big') imgui.popFont()
                    results.hovered = imgui.isItemHovered()
                    results.small = imgui.smallButton('Small')
                    results.radio = imgui.radioButton('Radio', true)
                    results.dragInt = select(2, imgui.dragInt('Steps', 4, 1, 0, 9))
                    results.notes = select(2, imgui.inputTextMultiline('Notes', 'a\nb', 200, 60))
                    imgui.bulletText('Point')
                    if imgui.beginListBox('List', 200, 60) then imgui.selectable('Row', true) imgui.endListBox() end
                    imgui.indent(10) imgui.unindent(10)
                    imgui.beginGroup() imgui.text('Grouped') imgui.endGroup()
                    results.active = imgui.isItemActive() or imgui.isItemClicked()
                    if imgui.beginTooltip() then imgui.text('Tip') imgui.endTooltip() end
                    imgui.openPopup('modal')
                    if imgui.beginPopupModal('modal') then imgui.text('Sure?') imgui.closeCurrentPopup() imgui.endPopup() end
                    imgui.openPopup('popup')
                    if imgui.beginPopup('popup') then imgui.text('Popup') imgui.closeCurrentPopup() imgui.endPopup() end
                    imgui.setTooltip('tip')
                end
                imgui.endWindow()
                imgui.setNextWindowPos(600, 10, true) imgui.setNextWindowSize(200, 100, true)
                imgui.beginWindow('Second') imgui.endWindow()
                if imgui.beginMainMenuBar() then imgui.menuItem('Quit') imgui.endMainMenuBar() end
                results.open = open
                results.fps = imgui.framerate() >= 0
            end,
        })
    )");
    // clang-format on
    fixture.frames(3);
    ASSERT_EQ(getEngine().getError(), nullptr) << getEngine().getError()->what();
    EXPECT_EQ(fixture.lua("return tostring(results.button) .. ' ' .. tostring(results.check) .. ' ' .. results.slider .. ' ' .. results.sliderInt .. ' ' .. results.drag"), "false true 0.5 3 2.0");
    EXPECT_EQ(fixture.lua("return results.text .. ' ' .. results.float .. ' ' .. results.int .. ' ' .. results.color .. ' ' .. results.combo .. ' ' .. tostring(results.open) .. ' ' .. tostring(results.fps)"), "Ana 1.5 7 #FF336699 2 true true");
    EXPECT_EQ(fixture.lua("return tostring(results.small) .. ' ' .. tostring(results.radio) .. ' ' .. results.dragInt .. ' ' .. tostring(results.notes == 'a\\nb') .. ' ' .. tostring(results.active) .. ' ' .. tostring(results.item)"), "false false 4 true false nil");
    EXPECT_NE(fixture.lua("require('haylen.imgui').text('late')").find("only be used while a frame is running"), std::string::npos);
}

TEST_F(UiLuaTest, AcceptsOnlyNumberFormatsInSliders) {
    // clang-format off
    fixture.runLua(R"(
        imgui = require('haylen.imgui')
        results = {}
        require('haylen.scene').push({ui = function()
            imgui.beginWindow('Formats')
            for _, format in ipairs({'%.0f%%', 'Volume %5.1f dB', '%lf', 'no number', '%s', '%d', '%.1f %.1f', '%*f', '%'}) do
                results[#results + 1] = tostring(pcall(imgui.sliderFloat, format, 0.5, 0, 1, format))
            end
            imgui.endWindow()
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(results, ' ')"), "true true true true false false false false false");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(UiLuaTest, RefusesAComboItemOutsideItsItems) {
    // clang-format off
    fixture.runLua(R"(
        imgui = require('haylen.imgui')
        results = {}
        require('haylen.scene').push({ui = function()
            imgui.beginWindow('Combos')
            for _, current in ipairs({0, 3, 4, math.mininteger}) do
                local ok, message = pcall(imgui.combo, 'Combo', current, {'a', 'b', 'c'})
                results[#results + 1] = ok and 'true' or message:match('not (.+)%.$')
            end
            imgui.endWindow()
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(results, ' ')"), "true true 4 -9223372036854775808");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(UiLuaTest, TurnsImGuiMisuseIntoScriptErrors) {
    // clang-format off
    fixture.runLua(R"(
        imgui = require('haylen.imgui')
        require('haylen.scene').push({ui = function() imgui.endWindow() end})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_NE(getEngine().getError(), nullptr);
    EXPECT_NE(std::string_view(getEngine().getError()->what()).find("The immediate UI of \"haylen.imgui\" refused a call out of order, with the reason \""), std::string::npos);
}

// Dear ImGui trusts that a row goes into an open table and a tree pop closes an open node, so these checks happen before it runs.
TEST_F(UiLuaTest, RaisesMisuseDearImGuiDoesNotCheck) {
    // clang-format off
    fixture.runLua(R"(
        imgui = require('haylen.imgui')
        results = {}
        require('haylen.scene').push({ui = function()
            imgui.beginWindow('Misuse')
            results.row = select(2, pcall(imgui.tableNextRow))
            imgui.pushId('scope')
            results.pop = select(2, pcall(imgui.treePop))
            imgui.popId()
            imgui.endWindow()
        end})
    )");
    // clang-format on
    fixture.frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr) << getEngine().getError()->what();
    EXPECT_EQ(fixture.lua("return results.row"), "There is no open table for \"imgui.tableNextRow\" to add a row to.");
    EXPECT_EQ(fixture.lua("return results.pop"), "There is no open tree node for \"imgui.treePop\" to close.");
}

TEST_F(UiLuaTest, ShowsTheToolWindowsOfDearImGui) {
    fixture.runLua("imgui = require('haylen.imgui') require('haylen.scene').push({ui = function() imgui.showDemoWindow() imgui.showMetricsWindow() end})");
    fixture.frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr) << getEngine().getError()->what();
    getEngine().getService<haylen::ui::UiPlugin>().getBackend().makeCurrent();
    EXPECT_NE(ImGui::FindWindowByName("Dear ImGui Demo"), nullptr);
    EXPECT_NE(ImGui::FindWindowByName("Dear ImGui Metrics/Debugger"), nullptr);
}

TEST_F(UiLuaTest, NavigatesTheFocusAndHearsCancel) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        heard = {}
        local function note(event) heard[#heard + 1] = event.name .. ' ' .. event.id end
        screen = ui.mount(ui.column{id = 'screen', onCancel = note,
            ui.button{id = 'play', text = 'Play', autofocus = true, onFocus = note, onBlur = note},
            ui.button{id = 'quit', text = 'Quit', focusUp = 'quit', onFocus = note},
        })
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local focus = ui.focused() return tostring(focus.gui == screen) .. ' ' .. focus.id .. ' ' .. tostring(ui.focusRingVisible())"), "true play false");

    key(haylen::input::Key::Down);
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Up);
    key(haylen::input::Key::Escape);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return ui.focused().id .. ' ' .. tostring(ui.focusRingVisible())"), "quit true");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "focus play, blur play, focus quit, cancel screen");

    fixture.runLua("ui.clearFocus()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(ui.focused())"), "nil");
}

TEST_F(UiLuaTest, TheKeyThatOpensAMenuDoesNotCancelIt) {
    // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        scene = require('haylen.scene')
        ui = require('haylen.ui')
        heard = {}
        input.loadActions({actions = {{name = 'pause', type = 'button', bindings = {'key:escape'}}}})
        local menu = {enter = function()
            ui.mount(ui.column{onCancel = function() heard[#heard + 1] = 'cancel' scene.pop() end, ui.button{id = 'resume', text = 'Resume', autofocus = true}})
        end}
        scene.push({update = function() if input.pressed('pause') then heard[#heard + 1] = 'pause' scene.push(menu) end end})
    )");
    // clang-format on
    fixture.frames(2);

    // Escape opens the menu, and the same press still held once the menu shows is no cancel.
    haylen::platform::Event event{.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::Escape};
    getEngine().handleEvent(event);
    fixture.frames(4);
    event.type = haylen::platform::Event::Type::KeyUp;
    getEngine().handleEvent(event);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ') .. ' ' .. scene.size()"), "pause 2");

    key(haylen::input::Key::Escape);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ') .. ' ' .. scene.size()"), "pause cancel 1");
}

TEST_F(UiLuaTest, ReportsThePressesTheInterfaceCaptures) {
    // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        ui = require('haylen.ui')
        input.loadActions({actions = {{name = 'back', type = 'button', bindings = {'key:escape', 'button:east'}}}})
        screen = ui.mount(ui.column{ui.combo{id = 'size', width = 300, items = {{id = 'small', text = 'Small'}}}})
    )");
    // clang-format on
    fixture.frames(1);
    click("screen", "size");

    // The escape that closes the list stays with the interface, while the raw keyboard still reports it.
    haylen::platform::Event event;
    event.type = haylen::platform::Event::Type::KeyDown;
    event.key = haylen::input::Key::Escape;
    getEngine().handleEvent(event);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(input.keyCaptured('escape')) .. ' ' .. tostring(input.keyDown('escape')) .. ' ' .. tostring(input.down('back')) .. ' ' .. tostring(input.gamepadButtonCaptured('east'))"), "true true false false");
    event.type = haylen::platform::Event::Type::KeyUp;
    getEngine().handleEvent(event);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(input.keyCaptured('escape'))"), "false");
}

TEST_F(UiLuaTest, ReportsWhereFloatingNodesDraw) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        screen = ui.mount(ui.column{
            ui.window{id = 'map', title = 'Map', x = 300, y = 200, width = 400, ui.label{text = 'Inside'}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local b = screen:bounds('map') return b.x .. ' ' .. b.y .. ' ' .. b.width"), "300.0 200.0 400.0");

    // The window moves with its title bar, and its bounds follow.
    pointer(haylen::platform::Event::Type::MouseMove, {320.0F, 220.0F});
    fixture.frames(1);
    pointer(haylen::platform::Event::Type::MouseDown, {320.0F, 220.0F});
    fixture.frames(1);
    pointer(haylen::platform::Event::Type::MouseMove, {420.0F, 270.0F});
    fixture.frames(1);
    pointer(haylen::platform::Event::Type::MouseUp, {420.0F, 270.0F});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local b = screen:bounds('map') return b.x .. ' ' .. b.y"), "400.0 250.0");

    fixture.runLua("screen:set('map', {open = false})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(screen:bounds('map'))"), "nil");
}

TEST_F(UiLuaTest, SimulatesTheSafeAreaAndKeepsTheBackButton) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        viewport = require('haylen.viewport')
        window = require('haylen.window')
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(window.backLeavesApp()) .. ' ' .. tostring(window.hasPointerDevice()) .. ' ' .. tostring(viewport.safeAreaSimulation())"), "true true nil");
    fixture.runLua("window.setBackLeavesApp(false) viewport.setSafeAreaSimulation('television') ui.setSafeAreaVisible(true)");
    fixture.frames(1);
    EXPECT_FALSE(getEngine().canBackLeaveApp());
    EXPECT_EQ(fixture.lua("local rect = viewport.safeRect() return viewport.safeAreaSimulation() .. ' ' .. rect.x .. ' ' .. rect.y .. ' ' .. tostring(ui.safeAreaVisible())"), "television 80.0 60.0 true");

    fixture.runLua("viewport.setSafeAreaSimulation({12, 0}) ui.setSafeAreaVisible(false)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return viewport.safeRect().y .. ' ' .. table.concat(viewport.safeAreaSimulation(), ',')"), "12.0 12.0,0.0,12.0,0.0");
    EXPECT_EQ(fixture.lua("viewport.setSafeAreaSimulation(nil) return tostring(viewport.safeAreaSimulation()) .. ' ' .. viewport.safeRect().y"), "nil 0.0");
    EXPECT_NE(fixture.lua("viewport.setSafeAreaSimulation('watch')").find("There is no simulated device named \"watch\"."), std::string::npos);
}

TEST_F(UiLuaTest, ChangesTheScalingAndTheDesignSizeWhileRunning) {
    fixture.device().resize({1920.0F, 1200.0F});
    // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        ui = require('haylen.ui')
        viewport = require('haylen.viewport')
        screen = ui.mount(ui.column{id = 'root', ui.label{text = 'Title'}}, {placement = 'screen'})
        function describe(rect) return rect.x .. ' ' .. rect.y .. ' ' .. rect.width .. ' ' .. rect.height end
    )");
    // clang-format on
    haylen::platform::Event move;
    move.type = haylen::platform::Event::Type::MouseMove;
    move.position = {0.0F, 0.0F};
    getEngine().handleEvent(move);
    fixture.frames(1);

    // The design size and the policy apply at once, and the UI lays out in the new visible area from the next frame.
    fixture.runLua("viewport.setDesignSize(1280, 720)");
    EXPECT_EQ(fixture.lua("local width, height = viewport.designSize() return width .. ' ' .. height .. ' ' .. describe(viewport.visibleRect())"), "1280.0 720.0 0.0 -40.0 1280.0 800.0");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return describe(screen:bounds('root'))"), "0.0 -40.0 1280.0 800.0");

    fixture.runLua("viewport.setScaling('fit')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return viewport.scaling() .. ' ' .. describe(viewport.pixelRect()) .. ' ' .. describe(screen:bounds('root'))"), "fit 0.0 60.0 1920.0 1080.0 0.0 0.0 1280.0 720.0");

    // The pointer stays on its screen point, which lies somewhere else in design space under the new policy.
    EXPECT_EQ(fixture.lua("local x, y = input.mousePosition() return x .. ' ' .. y"), "0.0 -40.0");
    fixture.runLua("viewport.setScaling('stretch')");
    EXPECT_EQ(fixture.lua("local x, y = input.mousePosition() return x .. ' ' .. y"), "0.0 0.0");

    EXPECT_NE(fixture.lua("viewport.setScaling('zoom')").find("unknown value 'zoom'"), std::string::npos);
    EXPECT_NE(fixture.lua("viewport.setDesignSize(0, 720)").find("The design size needs a positive width and height."), std::string::npos);
}

TEST_F(UiLuaTest, PhysicalScaleKeepsControlsTheSameSize) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        clicks = 0
        screen = ui.mount(ui.column{ui.button{id = 'play', text = 'Play', onClick = function() clicks = clicks + 1 end}}, {placement = 'screen'})
        function describe() local factor, scale, points = ui.scale() return ui.scaleMode() .. ' ' .. factor .. ' ' .. scale .. ' ' .. points .. ' ' .. screen:bounds('play').height end
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "design 1.0 1.0 1.0 64.0");

    // On a screen of one pixel per point and on one of two, the button keeps 48 points: 48 design units of one pixel, then 48 of two pixels.
    fixture.runLua("ui.setScaleMode('physical')");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "physical 1.0 0.75 0.75 48.0");
    fixture.device().setDpiScale(2.0F);
    fixture.device().resize({3840.0F, 2160.0F});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "physical 1.0 0.75 0.75 48.0");
    click("screen", "play");
    EXPECT_EQ(fixture.lua("return clicks"), "1");

    // A dense small screen keeps room for a layout, so the shorter side of the visible area holds 480 UI units.
    fixture.device().setDpiScale(3.0F);
    fixture.device().resize({1200.0F, 540.0F});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "physical 1.0 2.25 0.375 144.0");
    fixture.runLua("ui.setScaleMode('design') ui.setScale(1.5)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "design 1.5 1.5 0.25 96.0");
    click("screen", "play");
    EXPECT_EQ(fixture.lua("return clicks"), "2");

    EXPECT_NE(fixture.lua("ui.setScaleMode('huge')").find("The UI scale mode \"huge\" is unknown. It is \"design\" or \"physical\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.setScale(10)").find("The UI scale must be from 0.25 to 4."), std::string::npos);
}

TEST_F(UiLuaTest, PlacesWindowsInTheCoordinatesOfBounds) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        ui.setScale(1.5)
        page = ui.mount(ui.column{padding = 120, ui.panel{id = 'dock', width = 300, height = 200}, ui.window{id = 'bag', title = 'Bag', width = 300}}, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    fixture.runLua("local dock = page:bounds('dock') page:set('bag', {x = dock.x, y = dock.y})");
    fixture.frames(2);

    // A window placed at the bounds of a node lies over that node, in the same design coordinates.
    EXPECT_EQ(fixture.lua("local dock, bag = page:bounds('dock'), page:bounds('bag') return string.format('%.1f %.1f', bag.x - dock.x, bag.y - dock.y)"), "0.0 0.0");
}

TEST_F(UiLuaTest, BuildsTheComponentsForGamesAndApps) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        heard = {}
        local function note(event) heard[#heard + 1] = event.id .. ' ' .. event.name .. ' ' .. tostring(event.value or event.item or event.page or '') end
        screen = ui.mount(ui.column{padding = 20,
            ui.stepper{id = 'players', value = 1, min = 1, max = 3, autofocus = true, onChange = note},
            ui.segmentedControl{id = 'view', items = {{id = 'a', text = 'A'}, {id = 'b', text = 'B'}}, onChange = note},
            ui.rangeSlider{id = 'range', low = 0.2, high = 0.8},
            ui.circularProgress{id = 'cooldown', value = 0.5, variant = 'cooldown'},
            ui.keyCapture{id = 'jump', value = 'key:space'},
            ui.accordion{id = 'faq', items = {{id = 'one', text = 'One'}}, ui.label{text = 'Answer'}},
            ui.carousel{id = 'pages', height = 120, ui.label{text = 'First'}, ui.label{text = 'Second'}},
            ui.slotGrid{id = 'bag', slots = {{id = 's1'}, {id = 's2'}}},
            ui.contextMenu{id = 'menu', items = {{id = 'copy', text = 'Copy'}}, onSelect = note, ui.label{text = 'Target'}},
            ui.window{id = 'map', title = 'Map', x = 900, y = 100, ui.label{text = 'Inside'}},
            ui.scroll{axis = 'horizontal', snap = true, width = 300, ui.row{ui.button{text = 'Card'}}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("local names = {} for _, kind in ipairs(ui.kinds()) do names[kind] = true end return tostring(names.slotGrid and names.keyCapture and names.contextMenu and names.window and names.carousel)"), "true");

    key(haylen::input::Key::Right);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Right);
    key(haylen::input::Key::Right);
    fixture.runLua("screen:command('menu', 'open')");
    fixture.frames(2);
    key(haylen::input::Key::Enter);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "players change 2.0, view change a, view change b, menu select copy");
    EXPECT_NE(fixture.lua("screen:set('players', {step = 0})").find("The property \"step\" of a \"stepper\" must be greater than zero."), std::string::npos);
    EXPECT_NE(fixture.lua("screen:command('bag', 'open')").find("The component kind \"slotGrid\" does not answer the command \"open\"."), std::string::npos);
}

// The sides of a padding read back in the form a script gave them: logical sides as a table of the sides it set, and four numbers as a list from the top clockwise.
TEST_F(UiLuaTest, ReadsTheSidesOfAPaddingBackInTheirForm) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        page = ui.mount(ui.column{
            ui.column{id = 'logical', padding = {start = 12, vertical = 4}},
            ui.column{id = 'physical', padding = {1, 2, 3, 4}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local p = page:get('logical').padding return string.format('%g %g %g %s', p.start, p.top, p.bottom, tostring(p['end']))"), "12 4 4 nil");
    EXPECT_EQ(fixture.lua("local p = page:get('physical').padding return string.format('%g %g %g %g', p[1], p[2], p[3], p[4])"), "1 2 3 4");
    EXPECT_NE(fixture.lua("page:set('logical', {padding = {left = 1, start = 2}})").find("The property \"padding\" of a \"column\" takes either \"left\" and \"right\" or \"start\" and \"end\", never both."), std::string::npos);
}

// A popup that has no room below its anchor opens above it, and the area of popups lies inside the display.
TEST_F(UiLuaTest, PlacesAPopupInsideAnArea) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("local placed = ui.placePopup({x = 100, y = 600, width = 200, height = 40}, {x = 240, y = 300}, {0, 0, 1000, 800}, {gap = 4}) return placed.side .. ' ' .. placed.frame.y .. ' ' .. placed.arrow"), "top 296 100");
    EXPECT_EQ(fixture.lua("local placed = ui.placePopup({850, 100, 100, 40}, {200, 100}, {0, 0, 1000, 800}, {side = 'right', align = 'center', gap = 4}) return placed.side .. ' ' .. placed.frame.x"), "left 646");
    EXPECT_NE(fixture.lua("return ui.placePopup({0, 0, 10, 10}, {10, 10}, {0, 0, 100, 100}, {edge = 'top'})").find("Unknown option \"edge\""), std::string::npos);
    EXPECT_EQ(fixture.lua("local area = ui.popupArea() return tostring(area.width > 0 and area.height > 0)"), "true");
}

} // namespace haylen::lua::ui
