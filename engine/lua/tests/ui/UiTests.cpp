#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/layers/Layer.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::ui {

class UiTest : public ::testing::Test {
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

    // A node of a kind of a plugin, which counts itself as it goes.
    class CountedNode final : public haylen::ui::Component {
      public:
        explicit CountedNode(int& destroyedNodes) noexcept : destroyed(destroyedNodes) {}
        ~CountedNode() override {
            ++destroyed;
        }

        static void describe(haylen::ui::KindBuilder<CountedNode>& builder) {
            builder.name("CountedNode");
        }

      protected:
        [[nodiscard]] haylen::math::Vec2 measureContent(haylen::ui::LayoutContext&, const haylen::ui::Constraints&) override {
            return {10.0F, 10.0F};
        }
        void render(haylen::ui::Context&, const haylen::math::Rect2D&) override {}

      private:
        int& destroyed;
    };

    // What the kind of a plugin holds, which leaves with the kind and keeps how many of its nodes were gone by then.
    class KindResource final {
      public:
        KindResource(const int& destroyedNodes, std::optional<int>& gone) noexcept : destroyed(destroyedNodes), goneNodes(gone) {}
        ~KindResource() {
            goneNodes = destroyed;
        }

        KindResource(const KindResource&) = delete;
        KindResource& operator=(const KindResource&) = delete;

      private:
        const int& destroyed;
        std::optional<int>& goneNodes;
    };

    // A layer of a plugin above the GUIs that covers an area and takes the key F2.
    class PanelLayer final : public haylen::ui::Layer {
      public:
        explicit PanelLayer(const haylen::math::Rect2D& panelArea) : area(panelArea) {}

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
        haylen::math::Rect2D area;
    };

    test::LuaFixture fixture;
};

TEST_F(UiTest, MountsTreesAndCallsHandlers) {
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

// A handler of an event that no node of the kind reports would wait forever, so it raises with the closest handler that exists, and the GUI stays as it was.
TEST_F(UiTest, RefusesHandlersOfEventsThatTheKindNeverReports) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        heard = {}
        local function hear(name)
            return function() heard[#heard + 1] = name end
        end
        ui.addComponent('badge', {build = function() return ui.label{text = 'New'} end})
        page = ui.mount(ui.column{id = 'page', padding = 20, ui.button{id = 'play', text = 'Play', onClick = hear('first'), onHover = hear('hover')}}, {placement = 'screen'})
        list = ui.mount(ui.collection{id = 'list', types = {row = {template = ui.row{ui.button{part = 'buy', text = 'Buy'}}}}, onClick = hear('buy'), onEndReached = hear('end')})
        function refuse(work)
            local done, failure = pcall(work, function() end)
            return done and 'taken' or tostring(failure)
        end
    )");
    // clang-format on
    fixture.frames(1);

    const auto refuse = [this](const std::string& work) { return fixture.lua("return refuse(function(f) " + work + " end)"); };
    const std::array<std::pair<std::string, std::string>, 9> cases{{
        {"ui.mount(ui.button{text = 'Go', onClicked = f})", R"(The handler "onClicked" of a "button" answers no event of the kind. Did you mean "onClick"?)"},
        {"ui.mount(ui.column{ui.nativeView{name = 'map', onFailed = f}})", R"(The handler "onFailed" of a "nativeView" answers no event of the kind. Did you mean "onFail"?)"},
        {"ui.mount(ui.label{text = 'Go', onChange = f})", R"(The handler "onChange" of a "label" answers no event of the kind.)"},
        {"ui.mount(ui.badge{onClick = f})", R"(The handler "onClick" of a "badge" answers no event of the kind.)"},
        {"ui.mount(ui.collection{types = {row = {template = ui.label{}}}, onClick = f})", R"(The handler "onClick" of a "collection" answers no event of the kind.)"},
        {"page:set('play', {text = 'Stop', onClicked = f})", R"(The handler "onClicked" of a "button" answers no event of the kind. Did you mean "onClick"?)"},
        {"page:replaceChildren('page', {ui.slider{id = 'volume', onChanged = f}})", R"(The handler "onChanged" of a "slider" answers no event of the kind. Did you mean "onChange"?)"},
        {"page:removeHandler('play', 'clicked')", R"(The handler "onClicked" of a "button" answers no event of the kind. Did you mean "onClick"?)"},
        {"list:set('list', {onSubmit = f})", R"(The handler "onSubmit" of a "collection" answers no event of the kind.)"},
    }};
    for (const auto& [work, sentence] : cases) {
        EXPECT_NE(refuse(work).find(sentence), std::string::npos) << refuse(work);
    }

    EXPECT_EQ(refuse("list:set('list', {onClick = f})"), "taken");
    EXPECT_EQ(refuse("list:set('list', {types = {row = {template = ui.checkbox{text = 'Done'}}}, onChange = f})"), "taken");
    fixture.runLua("list:close()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return page:get('play').text"), "Play");
    click("page", "play");
    EXPECT_EQ(fixture.lua("return heard[#heard]"), "first");
}

TEST_F(UiTest, TellsTheStatesOfANode) {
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

TEST_F(UiTest, MeasuresTheRootAtAWidth) {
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

TEST_F(UiTest, GivesThePointerToTheGuiOfTheHigherLayer) {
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

TEST_F(UiTest, PublishesMountsAndEndsWhatGuisOwn) {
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
    fixture.runLua("hud:close() events.emit('score')");
    const std::string ticks = fixture.lua("return ticks");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tostring(mounted == hud) .. ' ' .. table.concat(heard, ', ')"), "true unmounted true");
    EXPECT_EQ(fixture.lua("return ticks"), ticks);
    EXPECT_NE(ticks, "0");

    // GUIs mounted from C++ reach C++ listeners with their pointer and Lua listeners with a table without a GUI.
    haylen::ui::Ui& plugin = getEngine().getService<haylen::ui::Ui>();
    std::shared_ptr<haylen::ui::Gui> received;
    // clang-format off
    const haylen::core::ScopedConnection listener(getEngine().getEvents().on<haylen::ui::Ui::GuiMounted>([&](const haylen::ui::Ui::GuiMounted& mounted, haylen::core::EventBus::Event&) {
        received = mounted.gui;
    }));
    // clang-format on
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui(haylen::core::Json::parse(R"({"kind": "label", "text": "native"})"));
    plugin.mount(gui, {.layer = 3});
    EXPECT_EQ(received, gui);
    EXPECT_EQ(fixture.lua("return tostring(mounted)"), "nil");
    EXPECT_THROW(plugin.mount(gui), std::invalid_argument);
    EXPECT_TRUE(plugin.unmount(*gui));
    EXPECT_FALSE(plugin.unmount(*gui));
}

TEST_F(UiTest, MountsDeeplyNestedTrees) {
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

TEST_F(UiTest, ChangesHandlersOnlyAfterTheGuiAcceptsTheChange) {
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

TEST_F(UiTest, HandsEventValuesAndListenersToLua) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        seen = {}
        heard = {}
        listener = ui.on('event', function(event) heard[#heard + 1] = event.id .. ':' .. event.name .. ':' .. tostring(event.gui == menu) end)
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
    EXPECT_NE(fixture.lua("listener = ui.on('event', 'not a function')").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("ui.on('click', function() end)").find("The module \"haylen.ui\" has no event \"click\". Its only event is \"event\"."), std::string::npos);
}

TEST_F(UiTest, EndsEventListenersWithTheirOwner) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        scene = require('haylen.scene')
        heard = {}
        menu = ui.mount(ui.button{id = 'play', text = 'Play'}, {placement = 'screen'})
        scene.push({enter = function(self)
            ui.on('event', function(event) if event.name == 'click' then heard[#heard + 1] = event.id end end, {owner = self})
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
    EXPECT_NE(fixture.lua("ui.on('event', function() end, {depth = 1})").find("Unknown option \"depth\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.on('event', function() end, {owner = 3})").find("An owner must be a table or a userdata"), std::string::npos);
}

TEST_F(UiTest, ReplacesChildrenAndUnmounts) {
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
    EXPECT_EQ(fixture.lua("return tostring(menu:close()) .. tostring(menu:close()) .. tostring(menu.mounted)"), "truefalsefalse");
    EXPECT_NE(fixture.lua("menu:set('new', {text = 'x'})").find("not mounted"), std::string::npos);
}

// A condition stands in the place of a node, so a hole in a list hides nothing that follows it, whatever length Lua tells for the table.
TEST_F(UiTest, LeavesOutTheChildrenThatAConditionTurnsOff) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        function order(gui, names)
            local shown = {}
            for name in names:gmatch('%a') do
                if gui:has(name) then
                    shown[#shown + 1] = {name = name, y = gui:bounds(name).y}
                end
            end
            table.sort(shown, function(first, second) return first.y < second.y end)
            for index, node in ipairs(shown) do
                shown[index] = node.name
            end
            return table.concat(shown)
        end
        local function node(name)
            return ui.label{id = name, text = name}
        end
        local off = nil
        first = ui.mount(ui.column{off, node('b'), node('c')})
        middle = ui.mount(ui.column{node('a'), off, off, node('b'), false, node('c')})
        list = ui.mount(ui.column{id = 'list', children = {false, node('a'), off, node('b')}})
        none = ui.mount(ui.column{off, false})
        replaced = ui.mount(ui.column{id = 'list', node('z')})
        replaced:replaceChildren('list', {off, node('a'), off, node('b')})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return order(first, 'abc')"), "bc");
    EXPECT_EQ(fixture.lua("return order(middle, 'abc')"), "abc");
    EXPECT_EQ(fixture.lua("return order(list, 'abc')"), "ab");
    EXPECT_EQ(fixture.lua("return order(replaced, 'abz')"), "ab");
    EXPECT_EQ(fixture.lua("return tostring(none.mounted)"), "true");
}

TEST_F(UiTest, ReportsMistakes) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_NE(fixture.lua("ui.node('spaceship')").find("no UI component kind named \"spaceship\""), std::string::npos);
    EXPECT_NE(fixture.lua("return ui.spaceship").find("\"haylen.ui\" has no member \"spaceship\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{id = '#1'})").find("reserved"), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.column{ui.label{}, children = {}})").find("not both"), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{}, {placement = 'floor'})").find("must be \"safe\" or \"screen\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{}, {depth = 1})").find("Unknown option \"depth\""), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.button{click = function() end})").find("The property \"click\" of a \"button\" takes no function. A handler of an event starts with \"on\" and an upper-case letter, such as \"onClick\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.label{color = require('haylen.math').color('#FF66CCFF')})").find("The property \"color\" of a \"label\" takes a boolean, a number, a string or a table of them, not a haylen.Color."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.slider{id = 'volume'}):set('volume', {value = 0 / 0})").find("The property \"value\" of a \"slider\" must be a number"), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount({kind = 'label', [true] = 1})").find("keys must be strings"), std::string::npos);
    EXPECT_NE(fixture.lua("ui.mount(ui.slotGrid{id = 'bag', slots = {}}):command('bag', 'open')").find("The component kind \"slotGrid\" does not answer the command \"open\"."), std::string::npos);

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

TEST_F(UiTest, PassesTheKeyboardOptionsOfTextComponents) {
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
    EXPECT_EQ(fields[1].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Multiline, .returnKey = TextInput::ReturnKey::Send, .rowMoves = true}));
    EXPECT_EQ(fields[2].options, (TextInput::Options{.keyboard = TextInput::Keyboard::Decimal, .returnKey = TextInput::ReturnKey::Done, .capitalization = TextInput::Capitalization::None, .autocorrect = false}));

    fixture.runLua("form:set('mail', {keyboard = 'url'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getPlatformTextInput().getVisibleFields()[0].options.keyboard, TextInput::Keyboard::Url);
    EXPECT_NE(fixture.lua("ui.mount(ui.textField{keyboard = 'multiline'})").find("The property \"keyboard\" of a \"textField\" must be \"text\", \"number\", \"decimal\", \"phone\", \"email\", \"url\" or \"search\"."), std::string::npos) << "Text areas and secret fields own those keyboards.";
    EXPECT_NE(fixture.lua("ui.mount(ui.secretField{autocapitalize = 'shout'})").find("The property \"autocapitalize\" of a \"secretField\" must be \"none\", \"sentences\", \"words\" or \"characters\"."), std::string::npos);
}

// The UI takes a direction for all of it, and a node takes one for itself and its children.
TEST_F(UiTest, SetsTheDirectionOfTheUiAndOfNodes) {
    fixture.runLua("ui = require('haylen.ui') localization = require('haylen.localization')");
    EXPECT_EQ(fixture.lua("return ui.direction() .. ' ' .. ui.resolvedDirection()"), "leftToRight leftToRight");
    fixture.runLua("ui.setDirection('rightToLeft')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.direction() .. ' ' .. ui.resolvedDirection()"), "rightToLeft rightToLeft");
    fixture.runLua("localization.addTexts('en', {}) localization.addTexts('he', {['@direction'] = 'rightToLeft'}) ui.setDirection('auto')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.direction() .. ' ' .. ui.resolvedDirection()"), "auto leftToRight");
    fixture.runLua("localization.setLanguage('he')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.direction() .. ' ' .. ui.resolvedDirection()"), "auto rightToLeft");

    fixture.runLua("doc = ui.mount(ui.row{direction = 'leftToRight', language = 'he', gap = 10, ui.button{id = 'a', text = 'A'}, ui.button{id = 'b', text = 'B'}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(doc:bounds('a').x < doc:bounds('b').x)"), "true");
    fixture.runLua("doc:set('a', {direction = 'inherit'}) doc:close() doc = ui.mount(ui.row{gap = 10, ui.button{id = 'a', text = 'A'}, ui.button{id = 'b', text = 'B'}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(doc:bounds('a').x > doc:bounds('b').x)"), "true");
    EXPECT_NE(fixture.lua("ui.mount(ui.label{text = 'x', direction = 'up'})").find("The property \"direction\" of a \"label\" must be \"inherit\", \"leftToRight\" or \"rightToLeft\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.setDirection('up')").find("up"), std::string::npos);
}

// The texts of a language may change while the language stays, such as with the texts that a server delivers, so the nodes that show them take their new room.
TEST_F(UiTest, LaysOutTheTextsThatChangeInTheSameLanguage) {
    fixture.runLua("ui = require('haylen.ui') localization = require('haylen.localization') localization.addTexts('en', {offer = 'Sale'})");
    fixture.runLua("doc = ui.mount(ui.row{ui.label{id = 'offer', text = {key = 'offer'}, wrap = false}})");
    fixture.frames(2);
    fixture.runLua("before = doc:bounds('offer').width localization.addTexts('en', {offer = 'Everything at half its price'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(doc:bounds('offer').width > before * 2)"), "true");
}

TEST_F(UiTest, SwitchesThemesAndReadsInputCapture) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return ui.theme()"), "dark");
    EXPECT_EQ(fixture.lua("return tostring((' ' .. table.concat(ui.kinds(), ' ') .. ' '):find(' button ', 1, true) ~= nil)"), "true");
    EXPECT_EQ(fixture.lua("ui.setTheme('light') return ui.theme()"), "light");
    EXPECT_NE(fixture.lua("ui.setTheme('marble')").find("no theme named \"marble\""), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(ui.usingPointer()) .. tostring(ui.usingKeyboard())"), "falsefalse");
    EXPECT_NE(fixture.lua("ui.loadTheme('themes/none.json')").find("The package file \"test/content/themes/none.json\" was not found."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'pixel', fontFiles = {pixel = 'fonts/none.ttf'}})").find("The package file \"test/content/fonts/none.ttf\" was not found."), std::string::npos);
}

// The functions of Lua answer from the router of input, so a layer that a plugin puts above the GUIs uses the pointer and the keyboard as a GUI does.
TEST_F(UiTest, AnswersWhetherALayerOfAPluginUsesThePointerAndTheKeyboard) {
    fixture.runLua("ui = require('haylen.ui')");
    haylen::core::LifetimeSource owner;
    getEngine().getService<haylen::ui::Ui>().addLayer(std::make_shared<PanelLayer>(haylen::math::Rect2D{1400.0F, 800.0F, 200.0F, 200.0F}), owner.getLifetime());
    pointer(haylen::platform::Event::Type::MouseMove, {200.0F, 200.0F});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(ui.usingPointer()) .. tostring(ui.usingKeyboard())"), "falsefalse");
    EXPECT_EQ(fixture.lua("return tostring(ui.covering(1500, 900)) .. tostring(ui.covering(200, 200))"), "truefalse");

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

TEST_F(UiTest, HandsTheEventsOfEveryKindToTheHandlersThatAnswerThem) {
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
    fixture.runLua("heard = {} gui:close() heard[#heard + 1] = 'returned'");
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
TEST_F(UiTest, DropsTheEventsOfAGuiThatAHandlerUnmounted) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        heard = {}
        gui = ui.mount(ui.column{
            ui.card{id = 'first', width = 100, height = 100, onMount = function(event) heard[#heard + 1] = event.id gui:close() end},
            ui.card{id = 'second', width = 100, height = 100, onMount = function(event) heard[#heard + 1] = event.id end},
        }, {placement = 'screen'})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ')"), "first");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST(UiThemeTest, ReadsAndAddsThemes) {
    const std::vector<std::uint8_t> panel = test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/ui/panel.png", std::string(panel.begin(), panel.end())}});
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('accent'):toHex() .. ' ' .. ui.themeMetric('controlHeight') .. ' ' .. ui.themeMetric('caretWidth')"), "#FF4C7DFF 64.0 2.0");
    EXPECT_EQ(fixture.lua("return ui.themeColor('background'):toHex()"), "#FF101418");
    EXPECT_EQ(fixture.lua("local font = ui.themeFont('title') return font.font .. ' ' .. font.size .. ' ' .. tostring(ui.themeSurface('panel')) .. ' ' .. ui.themeImageFilter()"), "default 48.0 nil linear");
    EXPECT_EQ(fixture.lua("return tostring(ui.themeFont('monospace').ligatures) .. ' ' .. tostring(ui.themeFont('body').ligatures)"), "false true");
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'joined', fonts = {body = {ligatures = 'no'}}})").find("The key \"fonts.body.ligatures\" of the table of \"ui.addTheme\" needs true or false, not \"no\"."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        added = ui.addTheme({
            name = 'mint',
            imageFilter = 'linear',
            colors = {accent = '#FF00AA88'},
            metrics = {controlHeight = 80},
            fonts = {title = {size = 72}},
            surfaces = {panel = {image = 'ui/panel.png', slice = 4, padding = {1, 2, 3, 4}, tint = '#FF808080', colorize = true}},
        }, {base = 'light'})
    )");
    // clang-format on
    fixture.runLua("ui.setTheme('mint')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('accent'):toHex() .. ' ' .. ui.themeColor('window'):toHex() .. ' ' .. ui.themeMetric('controlHeight') .. ' ' .. ui.themeFont('title').size .. ' ' .. ui.themeImageFilter()"), "#FF00AA88 #FFF4F5F9 80.0 72.0 linear");
    EXPECT_EQ(fixture.lua("local s = ui.themeSurface('panel') return tostring(s.slice):match('^haylen.NineSlice2D') .. ' ' .. s.scale .. ' ' .. table.concat(s.padding, ',') .. ' ' .. s.tint:toHex() .. ' ' .. tostring(s.colorize)"), "haylen.NineSlice2D 1.0 1.0,2.0,3.0,4.0 #FF808080 true");
    EXPECT_EQ(fixture.lua("return table.concat(ui.themes(), ',')"), "dark,darkHighContrast,debug,light,lightHighContrast,mint");

    fixture.runLua("added:disconnect()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(ui.themes(), ',')"), "dark,darkHighContrast,debug,light,lightHighContrast");

    EXPECT_NE(fixture.lua("ui.themeColor('purple')").find("The theme has no color role named \"purple\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.themeMetric('height')").find("The theme has no metric named \"height\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.themeFont('huge')").find("The theme has no font role named \"huge\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.themeSurface('floor')").find("The theme has no surface named \"floor\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.addTheme({colors = {}})").find("The table of \"ui.addTheme\" lacks the key \"name\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'x'}, {base = 'marble'})").find("no theme named \"marble\" to start from"), std::string::npos);
}

TEST(UiThemeTest, FollowsTheContrastAndTransparencyOfTheSystem) {
    test::LuaFixture fixture;
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('text'):toHex() .. ' ' .. ui.themeColor('tooltip'):toHex()"), "#FFE8EAF2 #FF0F111A");

    // Higher contrast draws the high contrast theme the chosen theme names, which stays the chosen one, and reduced transparency draws the surfaces opaque.
    fixture.device().setAccessibilitySettings({.highContrast = true});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.theme() .. ' ' .. ui.themeColor('text'):toHex() .. ' ' .. ui.themeColor('focus'):toHex()"), "dark #FFFFFFFF #FFFFD60A");
    fixture.runLua("ui.setTheme('light')");
    EXPECT_EQ(fixture.lua("return ui.themeColor('text'):toHex()"), "#FF000000");
    fixture.runLua("ui.addTheme({name = 'glass', colors = {tooltip = '#C01B1E2B'}}, {base = 'light'}) ui.setTheme('glass')");
    fixture.device().setAccessibilitySettings({.reducedTransparency = true});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.themeColor('text'):toHex() .. ' ' .. ui.themeColor('tooltip'):toHex() .. ' ' .. ui.themeColor('hover'):toHex()"), "#FF1B1E2B #FF1B1E2B #0F000000");

    // An app theme takes the high contrast theme of its base, names another one or keeps itself with false.
    fixture.device().setAccessibilitySettings({.highContrast = true});
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        ui.addTheme({name = 'calm', colors = {text = '#FF102030'}})
        ui.addTheme({name = 'bold', colors = {text = '#FF00FF00'}, highContrast = false})
        ui.addTheme({name = 'soft', colors = {text = '#FF405060'}, highContrast = 'bold'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("ui.setTheme('calm') return ui.themeColor('text'):toHex()"), "#FFFFFFFF");
    EXPECT_EQ(fixture.lua("ui.setTheme('bold') return ui.themeColor('text'):toHex()"), "#FF00FF00");
    EXPECT_EQ(fixture.lua("ui.setTheme('soft') return ui.themeColor('text'):toHex()"), "#FF00FF00");
    EXPECT_NE(fixture.lua("ui.addTheme({name = 'odd', highContrast = 3})").find("The key \"highContrast\" of the table of \"ui.addTheme\" needs the name of a theme or false, not 3."), std::string::npos);
    fixture.runLua("ui.addTheme({name = 'lost', highContrast = 'missing'})");
    EXPECT_NE(fixture.lua("ui.setTheme('lost')").find("The theme \"lost\" names the high contrast theme \"missing\", which the UI does not know."), std::string::npos);
}

// A panel, a card and a dialog with `glass` draw glass with the look of the theme, which makes the screen draw into an image the glass reads, where a glass shares the end of the pass and the blur of the glass before it while nothing drawn since then reaches what it reads, and reduced transparency draws them as plain surfaces of the opaque glass color, which reads nothing.
TEST(UiThemeTest, DrawsGlassSurfacesPlainWhileTheSystemReducesTransparency) {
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
    EXPECT_EQ(fixture.lua("return graphics2d.stats().passes"), "18");

    fixture.device().setAccessibilitySettings({.reducedTransparency = true});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return ui.themeColor('glass'):toHex() .. ' ' .. graphics2d.stats().passes"), "#FF1B1E2B 0");
    EXPECT_NE(fixture.lua("ui.mount(ui.panel{glass = 'yes'})").find("glass"), std::string::npos);
}

// What floats over the app blurs what lies behind it once the theme thins its surfaces, and a presentation sets its own blur and opacity. Reduced transparency covers what lies behind them again, and the themes of the engine blur nothing.
TEST(UiThemeTest, BlursWhatLiesBehindWhatFloats) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        graphics2d = require('haylen.graphics2d')
        Page = {build = function() return ui.column{ui.label{text = 'Queue'}} end}
        gui = ui.mount(ui.column{ui.label{text = 'Under it'}}, {placement = 'screen'})
        function passes(blur, opacity)
            local shown = ui.present(Page, {blur = blur, opacity = opacity, transition = {duration = 0}})
            return function()
                local count = graphics2d.stats().passes
                shown:dismiss({transition = {duration = 0}})
                return count
            end
        end
    )");
    // clang-format on
    fixture.frames(3);
    // clang-format off
    const auto count = [&fixture](const std::string& options) {
        fixture.runLua("shown = passes(" + options + ")");
        fixture.frames(6);
        const std::string passes = fixture.lua("return tostring(shown())");
        fixture.frames(6);
        return std::stoi(passes);
    };
    // clang-format on

    EXPECT_EQ(count("nil, nil"), 0);
    EXPECT_EQ(count("12, 1"), 0);
    EXPECT_GT(count("12, 0.6"), 0);

    fixture.runLua("ui.addTheme({name = 'frosted', metrics = {overlayBlur = 16, overlayOpacity = 0.7}}) ui.setTheme('frosted')");
    fixture.frames(3);
    EXPECT_GT(count("nil, nil"), 0);
    EXPECT_EQ(count("0, nil"), 0);

    fixture.device().setAccessibilitySettings({.reducedTransparency = true});
    fixture.frames(2);
    EXPECT_EQ(count("nil, nil"), 0);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_NE(fixture.lua("ui.present(Page, {blur = -1})").find("The blur behind a presentation must be zero or more."), std::string::npos);
    EXPECT_NE(fixture.lua("ui.present(Page, {opacity = 1.5})").find("The opacity of the surface of a presentation must be from 0 to 1."), std::string::npos);
}

TEST(UiThemeTest, ScalesTheTextWithTheSystemUnlessTheAppSetsAScale) {
    test::LuaFixture fixture;
    fixture.runLua("ui = require('haylen.ui') gui = ui.mount(ui.column{ui.label{id = 'title', text = 'Settings'}}, {placement = 'screen'})");
    fixture.frames(2);
    const std::string normal = fixture.lua("return gui:bounds('title').height");
    EXPECT_EQ(fixture.lua("return ui.resolvedTextScale() .. ' ' .. tostring(ui.textScale())"), "1.0 nil");

    fixture.device().setAccessibilitySettings({.textScale = 2.0F, .textCurve = haylen::platform::TextCurve::uniform(2.0F)});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return ui.resolvedTextScale()"), "2.0");
    EXPECT_GT(std::stof(fixture.lua("return gui:bounds('title').height")), std::stof(normal) * 1.5F);

    fixture.runLua("ui.setTextScale(1)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return ui.resolvedTextScale() .. ' ' .. ui.textScale()"), "1.0 1.0");
    EXPECT_EQ(fixture.lua("return gui:bounds('title').height"), normal);
    fixture.runLua("ui.setTextScale(nil)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return ui.resolvedTextScale()"), "2.0");

    for (const char* value : {"0.25", "5", "'large'"}) {
        EXPECT_NE(fixture.lua(std::string("ui.setTextScale(") + value + ")").find("The text scale of the UI is a number from 0.5 to 4. Leave it out to follow the text size of the system."), std::string::npos) << value;
    }
}

TEST_F(UiTest, NavigatesTheFocusAndHearsCancel) {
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

TEST_F(UiTest, TheKeyThatOpensAMenuDoesNotCancelIt) {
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

TEST_F(UiTest, ReportsThePressesTheInterfaceCaptures) {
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

TEST_F(UiTest, ReportsWhereFloatingNodesDraw) {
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

TEST_F(UiTest, SimulatesTheSafeAreaAndKeepsTheBackButton) {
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
    EXPECT_NE(fixture.lua("viewport.setSafeAreaSimulation('watch')").find("There is no simulated device named \"watch\". Use \"iphoneNotch\", "), std::string::npos);
}

TEST_F(UiTest, ChangesTheScalingAndTheDesignSizeWhileRunning) {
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
    EXPECT_NE(fixture.lua("viewport.setDesignSize(0, 720)").find("The design size needs a finite and positive width and height."), std::string::npos);
}

TEST_F(UiTest, PhysicalScaleKeepsControlsTheSameSize) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        clicks = 0
        screen = ui.mount(ui.column{ui.button{id = 'play', text = 'Play', onClick = function() clicks = clicks + 1 end}}, {placement = 'screen'})
        function describe() local scaling = ui.scaling() return ui.scaleMode() .. ' ' .. ui.scale() .. ' ' .. scaling.units .. ' ' .. scaling.points .. ' ' .. screen:bounds('play').height end
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "design 1.0 1.0 1.0 64.0");

    // On a screen of one pixel per point and on one of two, the button keeps 48 points: 48 design units of one pixel, then 48 of two pixels.
    fixture.runLua("ui.setScaleMode('physical')");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "physical 1.0 0.75 0.75 48.0");
    fixture.device().setPixelDensity(2.0F);
    fixture.device().resize({3840.0F, 2160.0F});
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return describe()"), "physical 1.0 0.75 0.75 48.0");
    click("screen", "play");
    EXPECT_EQ(fixture.lua("return clicks"), "1");

    // A dense small screen keeps room for a layout, so the shorter side of the visible area holds 480 UI units.
    fixture.device().setPixelDensity(3.0F);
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

TEST_F(UiTest, PlacesWindowsInTheCoordinatesOfBounds) {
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

// A popup that has no room below its anchor opens above it, and the area of popups lies inside the display.
TEST_F(UiTest, PlacesAPopupInsideAnArea) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("local placed = ui.placePopup({x = 100, y = 600, width = 200, height = 40}, {x = 240, y = 300}, {0, 0, 1000, 800}, {gap = 4}) return placed.side .. ' ' .. placed.frame.y .. ' ' .. placed.arrow"), "top 296.0 100.0");
    EXPECT_EQ(fixture.lua("local placed = ui.placePopup({850, 100, 100, 40}, {200, 100}, {0, 0, 1000, 800}, {side = 'right', align = 'center', gap = 4}) return placed.side .. ' ' .. placed.frame.x"), "left 646.0");
    EXPECT_NE(fixture.lua("return ui.placePopup({0, 0, 10, 10}, {10, 10}, {0, 0, 100, 100}, {edge = 'top'})").find("Unknown option \"edge\""), std::string::npos);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local area = ui.popupArea() return tostring(area.width > 0 and area.height > 0)"), "true");
}

// A script holds its GUIs until its state closes, after the plugins stopped, so the UI ends them before the kinds of plugins leave.
TEST_F(UiTest, EndsTheGuisThatAScriptHoldsBeforeTheKindsOfPluginsLeave) {
    int destroyed = 0;
    std::optional<int> goneNodes;
    // clang-format off
    const haylen::core::Connection kind = getEngine().getService<haylen::ui::Ui>().getComponents().add<CountedNode>("counted", [&destroyed, resource = std::make_shared<KindResource>(destroyed, goneNodes)] {
        return std::make_unique<CountedNode>(destroyed);
    }, {});
    fixture.runLua(R"(
        ui = require('haylen.ui')
        shown = ui.mount(ui.column{ui.node('counted', {id = 'shown'})})
        closed = ui.mount(ui.column{ui.node('counted', {id = 'closed'})})
        closed:close()
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(destroyed, 0);

    fixture.restart();
    EXPECT_EQ(destroyed, 2);
    EXPECT_EQ(goneNodes, 2);
}

// A scene reads the bounds of a GUI and the window in one frame, so both answer for the window of that frame, also in the frame where it changed, and the GUI lays out once for it.
TEST_F(UiTest, AgreesWithTheWindowInTheFrameThatResizesIt) {
    // clang-format off
    fixture.runLua(R"(
        local scene = require('haylen.scene')
        local viewport = require('haylen.viewport')
        local ui = require('haylen.ui')
        hud = ui.mount(ui.stack{
            ui.spacer{id = 'view', anchor = 'stretch', margin = {40, 40, 40, 40}},
            ui.window{id = 'map', title = 'Map', width = 300, height = 200, ui.label{id = 'name', text = 'Harbor'}},
        }, {placement = 'screen'})
        scene.push({update = function()
            local view, map, name, visible = hud:bounds('view'), hud:bounds('map'), hud:bounds('name'), viewport.visibleRect()
            if view and map and name then
                local function near(a, b) return math.abs(a - b) <= 4 end
                local fits = near(view.x - visible.x, 40) and near(view.y - visible.y, 40) and near(visible.width - view.width, 80) and near(visible.height - view.height, 80)
                local centered = near(map.x + map.width / 2, visible.x + visible.width / 2) and near(map.y + map.height / 2, visible.y + visible.height / 2)
                local inside = name.x >= map.x and name.y >= map.y and name.x + name.width <= map.x + map.width and name.y + name.height <= map.y + map.height
                seen = string.format('%s %s %s', fits, centered, inside)
            end
        end})
    )");
    // clang-format on
    fixture.frames(5);
    ASSERT_EQ(fixture.lua("return seen"), "true true true");

    for (const haylen::math::Vec2 size : {haylen::math::Vec2{960.0F, 1400.0F}, haylen::math::Vec2{1600.0F, 400.0F}}) {
        fixture.device().resize(size);
        fixture.frames(1);
        EXPECT_EQ(fixture.lua("return seen"), "true true true") << size.x << " by " << size.y;
        const haylen::ui::LayoutStats& stats = getEngine().getService<haylen::ui::Ui>().getContext().getLayoutStats();
        EXPECT_EQ(stats.roots.area + stats.roots.environment, 1U);
    }
}

} // namespace haylen::lua::ui
