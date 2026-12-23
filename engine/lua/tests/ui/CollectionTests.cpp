#include <gtest/gtest.h>

#include <lua.hpp>

#include <array>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

class CollectionTest : public ::testing::Test {
  protected:
    // Mounts `gui` with the collection `list` of rows 60 units tall at the top of the screen, ten of which show, and gives it `count` items in the global `items`.
    void mountRows(int count, const std::string& more = {}) {
        fixture.runLua("ui = require('haylen.ui') items = {} for i = 1, " + std::to_string(count) + " do items[i] = {id = 'i' .. i, title = 'Item ' .. i} end");
        fixture.runLua("gui = ui.mount(ui.column{ui.collection{id = 'list', height = 600, gap = 0, cacheAhead = 0, cacheBehind = 0" + more + ", types = {row = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}}}}, {placement = 'screen'}) list = gui:collection('list') list:setItems(items)");
        fixture.frames(3);
    }

    // Clicks the middle of a row of the list, from 1.
    void clickRow(int row, float x = 100.0F) {
        click(x, 60.0F * static_cast<float>(row) - 30.0F);
    }

    // Clicks a point of the list, from its top left corner.
    void click(float x, float y) {
        const std::string top = fixture.lua("return gui:bounds('list').y");
        const std::string left = fixture.lua("return gui:bounds('list').x");
        const haylen::math::Vec2 origin = getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin();
        const haylen::math::Vec2 point = haylen::math::Vec2{std::stof(left) + x, std::stof(top) + y} - origin;
        for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::MouseMove, haylen::platform::Event::Type::MouseDown, haylen::platform::Event::Type::MouseUp}) {
            haylen::platform::Event event;
            event.type = type;
            event.position = getEngine().getService<haylen::graphics::Viewport>().toFramebuffer(point + origin);
            getEngine().handleEvent(event);
            fixture.frames(1);
        }

        fixture.frames(1);
    }

    // Presses the mouse in the middle of a row of the list, from 1, moves it in steps to the middle of another row and lets go.
    void dragRow(int from, int to) {
        const float top = std::stof(fixture.lua("return gui:bounds('list').y"));
        const float left = std::stof(fixture.lua("return gui:bounds('list').x"));
        // clang-format off
        const auto send = [&](haylen::platform::Event::Type type, float row) {
            haylen::platform::Event event;
            event.type = type;
            event.position = getEngine().getService<haylen::graphics::Viewport>().toFramebuffer(haylen::math::Vec2{left + 100.0F, top + 60.0F * row - 30.0F});
            getEngine().handleEvent(event);
            fixture.frames(1);
        };
        // clang-format on
        send(haylen::platform::Event::Type::MouseMove, static_cast<float>(from));
        send(haylen::platform::Event::Type::MouseDown, static_cast<float>(from));

        for (int step = 1; step <= 8; ++step) {
            send(haylen::platform::Event::Type::MouseMove, static_cast<float>(from) + static_cast<float>(to - from) * static_cast<float>(step) / 8.0F);
        }

        send(haylen::platform::Event::Type::MouseUp, static_cast<float>(to));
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

    haylen::core::Engine& getEngine() {
        return fixture.engine();
    }

    // Runs frames until the app fails and returns the message, which stops the app.
    std::string waitForError() {
        if (!fixture.frameUntil([&] { return getEngine().getError() != nullptr; }, std::chrono::seconds(5))) {
            return "no error";
        }

        return getEngine().getError()->what();
    }

    test::LuaFixture fixture;
};

TEST_F(CollectionTest, ChangesTheListAndTheCollectionTogether) {
    mountRows(100);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. tostring(gui:collection('list') == list)"), "100 true");
    fixture.runLua("list:insert(1, {{id = 'new', title = 'New'}, {id = 'newer', title = 'Newer'}})");
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. items[1].id .. ' ' .. items[3].id .. ' ' .. #items .. ' ' .. list:indexOf('i1')"), "102 new i1 102 3");
    fixture.runLua("list:remove(1, 2)");
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. items[1].id .. ' ' .. tostring(items[101]) .. ' ' .. tostring(list:indexOf('new'))"), "100 i1 nil nil");
    fixture.runLua("list:move(1, 3)");
    EXPECT_EQ(fixture.lua("return items[1].id .. items[2].id .. items[3].id .. list:indexOf('i1')"), "i2i3i13");
    fixture.runLua("list:replace(2, {id = 'other', title = 'Other'})");
    EXPECT_EQ(fixture.lua("return items[2].id .. ' ' .. tostring(list:indexOf('i3'))"), "other nil");
    fixture.runLua("items[5].title = 'Changed' list:reload('i6') list:reload({1, 'i7'})");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local first, last = list:visibleRange() return first .. ' ' .. last"), "1 10");

    // A second list compares with the first by id, and the same list changed in place too.
    fixture.runLua("table.insert(items, 1, {id = 'head', title = 'Head'}) list:setItems(items)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. list:indexOf('head')"), "101 1");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A reload or a replacement checks the ids it adds, never a copy of every id, and arranges the lines from the item it changed.
TEST_F(CollectionTest, ReloadsAndReplacesItemsAtTheCostOfTheItemsItChanges) {
    mountRows(100000);
    {
        const test::AllocationTracker tracker;
        fixture.runLua("items[50000].title = 'Changed' list:reload(50000) list:replace(60000, {id = 'other', title = 'Other'}) list:remove(70000)");
        EXPECT_LT(tracker.getLargest(), std::size_t{64} * 1024U);
    }
    EXPECT_NE(fixture.lua("list:replace(1, {id = 'i2', title = 'Twice'})").find("The items of the collection \"list\" use the id \"i2\" more than once."), std::string::npos);
    EXPECT_NE(fixture.lua("list:insert(1, {{id = 'other'}})").find("The items of the collection \"list\" use the id \"other\" more than once."), std::string::npos);
    fixture.runLua("list:replace(1, {id = 'i1', title = 'Same'}) list:insert(1, {{id = 'i70000', title = 'Back'}})");
    fixture.runLua("list:scrollTo(60001, {animated = false})");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. list:indexOf('other') .. ' ' .. list:cellOf('other').item"), "100000 60001 other");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// Types that join a collection that drew take their estimates before the next frame arranges the items.
TEST_F(CollectionTest, EstimatesTheTypesThatJoinADrawnCollection) {
    fixture.runLua("ui = require('haylen.ui') items = {} for i = 1, 30 do items[i] = {id = 'i' .. i, type = 'row', title = 'Item ' .. i} end");
    fixture.runLua("gui = ui.mount(ui.column{ui.collection{id = 'list', height = 600, gap = 0, cacheAhead = 0, cacheBehind = 0, types = {row = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}}}}, {placement = 'screen'}) list = gui:collection('list') list:setItems(items)");
    fixture.frames(3);
    fixture.runLua("gui:set('list', {types = {row = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}, tall = {template = ui.label{}, estimatedSize = 200}, wide = {template = ui.label{}, estimatedSize = 100}}})");
    fixture.runLua("local extra = {} for i = 1, 1000 do extra[i] = {id = 'b' .. i, type = 'tall'} end list:insert(31, extra)");
    fixture.frames(2);
    const float length = std::stof(fixture.lua("return list.contentLength"));
    EXPECT_GE(length, 1000.0F * 200.0F);
    EXPECT_LT(length, 1000.0F * 200.0F + 30.0F * 200.0F);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A staggered grid ends where its longest lane ends, shorter than a grid of the same items whose lines take their tallest cells.
TEST_F(CollectionTest, PlacesTheCellsOfAStaggeredGridInLanes) {
    fixture.runLua("ui = require('haylen.ui') items = {} for i, size in ipairs({150, 60, 60, 60, 60, 150}) do items[i] = {id = 'i' .. i, size = size} end");
    fixture.runLua("gui = ui.mount(ui.column{ui.collection{id = 'list', height = 600, gap = 0, layout = 'staggered', lanes = 3, types = {cell = {template = ui.label{bind = {height = 'size'}}}}}}, {placement = 'screen'}) list = gui:collection('list') list:setItems(items)");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return list.contentLength"), "270.0");

    fixture.runLua("gui:set('list', {layout = 'grid'})");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return list.contentLength"), "300.0");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, ReportsTheErrorsOfItsMethods) {
    mountRows(100);
    const auto error = [this](const std::string& source) { return fixture.lua(source); };
    EXPECT_NE(error("gui:collection('missing')").find("The GUI has no node with the id \"missing\"."), std::string::npos);
    EXPECT_NE(error("local other = ui.mount(ui.label{id = 'title', text = 'x'}) other:collection('title')").find("The node \"title\" is a \"label\", not a \"collection\"."), std::string::npos);
    EXPECT_NE(error("list:setItems({{id = 'a'}, {title = 'b'}})").find("The item at index 2 of the collection \"list\" needs a non-empty string id."), std::string::npos);
    EXPECT_NE(error("list:setItems({{id = 'a'}, 3})").find("The item at index 2 of the collection \"list\" must be a table."), std::string::npos);
    EXPECT_NE(error("list:setItems({{id = 'a'}, {id = 'a'}})").find("The items of the collection \"list\" use the id \"a\" more than once."), std::string::npos);
    EXPECT_NE(error("list:setItems({{id = 'a', type = 'card'}})").find("The item \"a\" of the collection \"list\" has the type \"card\", which the collection does not declare."), std::string::npos);
    EXPECT_NE(error("list:setItems({{id = 'a', type = 3}})").find("The type of the item \"a\" of the collection \"list\" must be a string."), std::string::npos);
    EXPECT_NE(error("list:insert(1, {{id = 'i5'}})").find("The items of the collection \"list\" use the id \"i5\" more than once."), std::string::npos);
    EXPECT_NE(error("list:scrollTo('zzz')").find("The collection \"list\" has no item with the id \"zzz\"."), std::string::npos);
    EXPECT_NE(error("list:remove(500)").find("The index 500 is outside the items of the collection \"list\", which holds 100."), std::string::npos);
    EXPECT_NE(error("list:insert(102, {})").find("The index 102 is outside the items of the collection \"list\", which holds 100."), std::string::npos);
    EXPECT_NE(error("list:scrollTo(1, {speed = 2})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(error("list:scrollTo(1, {align = 'top'})").find("The option \"align\" must be \"nearest\", \"start\", \"center\" or \"end\"."), std::string::npos);
    EXPECT_NE(error("list:setBinder('card', function() end)").find("The collection \"list\" has no type named \"card\"."), std::string::npos);
    EXPECT_NE(error("return list.nothing").find("The type \"haylen.UiCollection\" has no member \"nothing\"."), std::string::npos);
    EXPECT_NE(error("list.count = 3").find("The type \"haylen.UiCollection\" has no writable property \"count\"."), std::string::npos);
    EXPECT_NE(error("list:setPages({count = 10})").find("The option \"load\" must be a function."), std::string::npos);
    EXPECT_NE(error("list:setPages({load = function() end})").find("The option \"count\" is required."), std::string::npos);
    EXPECT_NE(error("list:setPages({count = 10, pageSize = 0, load = function() end})").find("The option \"pageSize\" must be at least 1."), std::string::npos);
    EXPECT_NE(error("list:restore({item = 'i1', place = 3})").find("Unknown option \"place\"."), std::string::npos);
    EXPECT_NE(error("list:remove(math.maxinteger)").find("The index 9223372036854775807 is outside the items of the collection \"list\", which holds 100."), std::string::npos);
    EXPECT_NE(error("gui:set('list', {types = {row = {template = ui.label{}}, [1] = 'card'}})").find("The types of a collection are named by strings, not by a number."), std::string::npos);
    EXPECT_NE(error("gui:set('list', {types = {row = {template = ui.label{}, [2] = 1}}})").find("The fields of the collection type \"row\" are named by strings, not by a number."), std::string::npos);

    // A scroll by a number that is not finite would leave the view nowhere, so the collection refuses it and keeps its place.
    fixture.runLua("list.scrollOffset = 120");
    EXPECT_NE(error("list.scrollOffset = 0 / 0").find("The scroll offset of the collection \"list\" must be a finite number."), std::string::npos);
    EXPECT_NE(error("list:scrollBy(math.huge)").find("The distance to scroll of the collection \"list\" must be a finite number."), std::string::npos);
    EXPECT_NE(error("list:scrollTo(5, {offset = -math.huge})").find("The offset of a scroll to an item of the collection \"list\" must be a finite number."), std::string::npos);
    EXPECT_NE(error("list:restore({item = 'i5', distance = 0 / 0})").find("The distance of a saved state of the collection \"list\" must be a finite number."), std::string::npos);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return list.scrollOffset"), "120.0");

    // Ids and types keep the bytes after a zero byte.
    EXPECT_EQ(fixture.lua("list:setItems({{id = 'a\\0b'}, {id = 'a\\0c'}}) return list.count .. ' ' .. list:indexOf('a\\0c')"), "2 2");
    fixture.runLua("list:setItems(items)");

    fixture.runLua("multi = ui.mount(ui.collection{id = 'multi', height = 100, types = {a = {template = ui.label{}}, b = {template = ui.label{}}}}):collection('multi')");
    EXPECT_NE(error("multi:setItems({{id = 'x'}})").find("The item \"x\" of the collection \"multi\" needs a type, because the collection declares several."), std::string::npos);
    EXPECT_NE(error("multi:insert(1, {})").find("The collection \"multi\" has no list of items. Give it one with \"setItems\"."), std::string::npos);
    fixture.runLua("multi:setPages({count = 10, load = function(first, count) local page = {} for i = 1, count do page[i] = {id = 'p' .. (first + i - 1), type = 'a'} end return page end})");
    EXPECT_NE(error("multi:remove(1)").find("The collection \"multi\" pages its items, so it changes them with \"setPages\"."), std::string::npos);

    // Templates name their nodes with parts and take no handlers.
    EXPECT_NE(error("ui.mount(ui.collection{types = {row = {template = ui.button{text = 'Buy', onClick = function() end}}}})").find("A collection template takes no handlers. Handle the events of its parts on the collection, where they arrive with \"part\" and \"cell\"."), std::string::npos);
    EXPECT_NE(error("ui.mount(ui.collection{types = {row = {template = ui.label{id = 'name'}}}})").find("A node inside a collection template names itself with \"part\", not \"id\"."), std::string::npos);
    EXPECT_NE(error("gui:set('list', {types = {row = {template = ui.row{ui.label{part = 'a'}, ui.label{part = 'a'}}}}})").find("The part \"a\" is used more than once in the template of the type \"row\"."), std::string::npos);

    // New types that an item still lacks fail before the collection changes, so it goes on drawing its items.
    fixture.runLua("kinds = ui.mount(ui.collection{id = 'kinds', height = 100, types = {a = {template = ui.label{}}, b = {template = ui.label{}}}}) kinds:collection('kinds'):setItems({{id = 'x', type = 'a'}, {id = 'y', type = 'b'}})");
    EXPECT_NE(error("kinds:set('kinds', {types = {b = {template = ui.label{}}}})").find("The item \"x\" of the collection \"kinds\" has the type \"a\", which the collection does not declare."), std::string::npos);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return kinds:collection('kinds').count .. ' ' .. tostring(kinds:get('kinds').types.a ~= nil)"), "2 true");
    fixture.runLua("kinds:close()");

    fixture.runLua("gui:close()");
    EXPECT_NE(error("return list.count").find("The GUI is not mounted."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, ReadsItsStateThroughProperties) {
    mountRows(100, ", selection = 'multiple', selected = {'i3', 'i1'}");
    EXPECT_EQ(fixture.lua("return list.contentLength .. ' ' .. list.viewportLength .. ' ' .. list.scrollOffset .. ' ' .. table.concat(list.selected, ',')"), "6000.0 600.0 0.0 i1,i3");
    fixture.runLua("list.scrollOffset = 120");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local first = list:visibleRange() return list.scrollOffset .. ' ' .. first"), "120.0 3");
    fixture.runLua("list:scrollBy(60, {animated = false}) list:focus('i7')");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return list.scrollOffset .. ' ' .. list.focusedItem"), "180.0 i7");
    EXPECT_EQ(fixture.lua("local focus = ui.focused() return focus.id .. ' ' .. focus.item .. ' ' .. tostring(focus.part)"), "list i7 nil");

    fixture.runLua("state = list:save() list.scrollOffset = 3000 list:restore(state)");
    fixture.frames(4);
    EXPECT_EQ(fixture.lua("return state.item .. ' ' .. state.distance .. ' ' .. state.focused .. ' ' .. list.scrollOffset"), "i4 0.0 i7 180.0");

    // A state saved right after every item left keeps no item, and the empty id of an item that did not load names none.
    fixture.runLua("list:remove(1, list.count) emptied = list:save()");
    EXPECT_EQ(fixture.lua("return tostring(emptied.item) .. ' ' .. tostring(list:indexOf(''))"), "nil nil");
}

// A binder that removes itself while cells wait for it leaves the other cells unbound instead of calling a binder that is gone.
TEST_F(CollectionTest, SkipsTheBinderThatABinderRemoved) {
    fixture.runLua("binds = 0");
    mountRows(1000);
    fixture.runLua("list:setBinder('row', function(cell, item) binds = binds + 1 list:setBinder('row', nil) end)");
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return binds"), "1");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, CallsTheLuaBinderOncePerBoundCell) {
    fixture.runLua("binds = 0");
    mountRows(1000);
    fixture.runLua("list:setBinder('row', function(cell, item, index) binds = binds + 1 cell:set('title', {text = item.title .. ' at ' .. index}) end)");
    fixture.frames(30);
    // Ten rows show and one more binds on each side that has items.
    EXPECT_EQ(fixture.lua("return binds"), "11");
    fixture.frames(60);
    EXPECT_EQ(fixture.lua("return binds"), "11");
    fixture.runLua("list:scrollBy(60, {animated = false})");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return binds"), "12");
    fixture.runLua("list:setBinder('row', nil)");
    fixture.runLua("list:scrollBy(60, {animated = false})");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return binds"), "12");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, RunsNoLuaWhileIdle) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        binds, loads, events = 0, 0, 0
        gui = ui.mount(ui.column{ui.collection{id = 'pages', height = 600, placeholder = 'wait', types = {
            entry = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}},
            wait = {template = ui.busyIndicator{}, estimatedSize = 60},
        }}})
        pages = gui:collection('pages')
        pages:setBinder('entry', function() binds = binds + 1 end)
        pages:setPages({count = 100000, pageSize = 20, load = function(first, count)
            loads = loads + 1
            local page = {}
            for i = 1, count do page[i] = {id = 'e' .. (first + i - 1), type = 'entry', title = 'Entry ' .. (first + i - 1)} end
            return page
        end})
        ui.on('event', function() events = events + 1 end)
    )");
    // clang-format on
    fixture.frames(30);
    const std::string settled = fixture.lua("return binds .. ' ' .. loads .. ' ' .. events");
    fixture.frames(120);
    EXPECT_EQ(fixture.lua("return binds .. ' ' .. loads .. ' ' .. events"), settled);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A page whose loader failed loads again once the app resumes, such as after a fix in development, instead of showing nothing for good.
TEST_F(CollectionTest, LoadsAPageAgainAfterItsLoaderFailed) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        loads = 0
        gui = ui.mount(ui.column{ui.collection{id = 'pages', height = 600, gap = 0, cacheAhead = 0, cacheBehind = 0, types = {entry = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}}}})
        pages = gui:collection('pages')
        pages:setPages({count = 100, pageSize = 50, load = function(first, count)
            loads = loads + 1
            if loads == 1 then error('The server is away.') end
            local page = {}
            for i = 1, count do page[i] = {id = 'e' .. (first + i - 1), title = 'Entry ' .. (first + i - 1)} end
            return page
        end})
    )");
    // clang-format on
    EXPECT_NE(waitForError().find("The server is away."), std::string::npos);
    ASSERT_TRUE(getEngine().clearError());
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return loads .. ' ' .. pages:cellOf(1).item"), "2 e1");
}

TEST_F(CollectionTest, PagesItemsFromTheLuaLoader) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        loads = {}
        loader = function(first, count)
            loads[#loads + 1] = first
            local page = {}
            for i = 1, count do page[i] = {id = 'e' .. (first + i - 1), title = 'Entry ' .. (first + i - 1)} end
            return page
        end
        gui = ui.mount(ui.column{ui.collection{id = 'pages', height = 600, gap = 0, cacheAhead = 0, cacheBehind = 0, types = {entry = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}}}})
        pages = gui:collection('pages')
        pages:setPages({count = 100000, pageSize = 50, maxPages = 4, load = loader})
        loadsOf = function(first)
            local found = 0
            for _, loaded in ipairs(loads) do
                if loaded == first then found = found + 1 end
            end
            return found
        end
    )");
    // clang-format on
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return table.concat(loads, ',') .. ' ' .. pages.count .. ' ' .. pages:cellOf(1).item"), "1 100000 e1");

    // A jump loads the pages around the view only, and the pages kept within the limit do not load again.
    fixture.runLua("pages:scrollTo(50000, {animated = false})");
    fixture.frames(10);
    EXPECT_EQ(fixture.lua("return pages:cellOf(50000).item .. ' ' .. loadsOf(1) .. ' ' .. loadsOf(49951) .. ' ' .. tostring(#loads <= 4)"), "e50000 1 1 true");
    fixture.runLua("pages:scrollTo(1, {animated = false})");
    fixture.frames(10);
    EXPECT_EQ(fixture.lua("return pages:cellOf(1).item .. ' ' .. loadsOf(1)"), "e1 1");

    // The same loader keeps the pages it loaded while the count changes.
    const std::string before = fixture.lua("return #loads");
    fixture.runLua("pages:setPages({count = 200, pageSize = 50, maxPages = 4, load = loader})");
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return #loads .. ' ' .. pages.count .. ' ' .. pages:cellOf(1).item"), before + " 200 e1");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, ShowsPlaceholdersUntilAPromiseResolves) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        jobs = require('haylen.jobs')
        gui = ui.mount(ui.column{ui.collection{id = 'pages', height = 600, placeholder = 'wait', types = {
            entry = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}},
            wait = {template = ui.label{part = 'state', text = 'Loading', height = 60}},
        }}})
        pages = gui:collection('pages')
        pages:setPages({count = 1000, pageSize = 25, load = function(first, count)
            return jobs.spawn(function()
                local page = {}
                for i = 1, count do page[i] = {id = 'e' .. (first + i - 1), type = 'entry', title = 'Entry ' .. (first + i - 1)} end
                return page
            end).promise
        end})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return pages:cellOf(1).type .. ' ' .. tostring(pages:indexOf(''))"), "wait nil");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("local cell = pages:cellOf(1) return cell and cell.type") == "entry"; }));
    EXPECT_EQ(fixture.lua("return pages:cellOf(1).item .. ' ' .. pages:indexOf('e2')"), "e1 2");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A page that arrives after its GUI was unmounted leaves nothing behind, so the values the GUI kept in Lua never come back for it.
TEST_F(CollectionTest, DropsPagesThatArriveAfterTheGuiWasUnmounted) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        jobs = require('haylen.jobs')
        gui = ui.mount(ui.column{ui.collection{id = 'pages', height = 600, types = {entry = {template = ui.label{part = 'title', bind = {text = 'title'}, height = 60}}}}})
        pages = gui:collection('pages')
        pages:setPages({count = 10, pageSize = 10, load = function(first, count)
            return jobs.spawn(function()
                local deadline = os.clock() + 10
                while not released do
                    if os.clock() > deadline then error('The page was never released.') end
                    jobs.checkpoint()
                end
                local page = {}
                for i = 1, count do page[i] = {id = 'e' .. i, type = 'entry', title = 'Entry'} end
                done = true
                return page
            end).promise
        end})
    )");
    // clang-format on
    fixture.frames(2);
    fixture.runLua("gui:close() released = true");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return done") == "true"; }));
    fixture.frames(2);

    lua_State* L = fixture.lua();
    const int top = lua_gettop(L);
    lua_getfield(L, LUA_REGISTRYINDEX, "haylen.ui.collections");
    lua_pushnil(L);
    EXPECT_EQ(lua_next(L, -2), 0) << "The registry still holds the values of a GUI.";
    lua_settop(L, top);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, HandsBindersCellsThatGoStaleWithTheirItem) {
    mountRows(1000, ", poolSize = 1");
    fixture.runLua("list:setBinder('row', function(cell, item, index) if index == 1 then first = cell end end)");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return first.item .. ' ' .. first.index .. ' ' .. first.type .. ' ' .. tostring(first.bound)"), "i1 1 row true");
    EXPECT_NE(fixture.lua("first:set('nothing', {text = 'x'})").find("The template of the type \"row\" has no part named \"nothing\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("first:set('title', {text = 'First'}) first:transform('title').opacity = 0.5 return 'ok'"), "ok");
    fixture.runLua("list.scrollOffset = 30000");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tostring(first.bound)"), "false");
    EXPECT_NE(fixture.lua("return first.item").find("This cell no longer shows the item \"i1\"."), std::string::npos);
    EXPECT_NE(fixture.lua("first:set('title', {text = 'x'})").find("This cell no longer shows the item \"i1\"."), std::string::npos);
}

TEST_F(CollectionTest, OpensTheContextMenuOfAPartAndTellsWhereACellDrew) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        rows = {}
        for i = 1, 30 do rows[i] = {id = 'r' .. i, title = 'Row ' .. i} end
        picked = 'none'
        gui = ui.mount(ui.column{ui.collection{id = 'list', height = 600, gap = 0, cacheAhead = 0, cacheBehind = 0, types = {row = {template = ui.row{height = 60,
            ui.label{part = 'title', bind = {text = 'title'}, grow = 1},
            ui.contextMenu{part = 'menu', items = {{id = 'share', text = 'Share'}, {id = 'delete', text = 'Delete'}}, ui.button{part = 'more', text = 'More'}},
        }}}, onSelect = function(event) picked = event.part .. ' ' .. event.item .. ' ' .. event.cell.item end}}, {placement = 'screen'})
        list = gui:collection('list')
        list:setItems(rows)
    )");
    // clang-format on
    fixture.frames(3);
    fixture.runLua("list:cellOf(2):command('menu', 'open')");
    fixture.frames(2);
    key(haylen::input::Key::Enter);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return picked"), "menu share r2");

    // A cell draws below the one before it, and a part inside its cell.
    EXPECT_EQ(fixture.lua("local area, first, second = gui:bounds('list'), list:cellOf(1):bounds(), list:cellOf(2):bounds() return string.format('%d %d %d', first.y - area.y, second.y - first.y, first.height)"), "0 60 60");
    EXPECT_EQ(fixture.lua("local cell, more = list:cellOf(2):bounds(), list:cellOf(2):bounds('more') return tostring(more.x >= cell.x and more.y >= cell.y and more.x + more.width <= cell.x + cell.width + 0.5)"), "true");

    EXPECT_NE(fixture.lua("list:cellOf(1):command('title', 'open')").find("The component kind \"label\" does not answer the command \"open\"."), std::string::npos);
    EXPECT_NE(fixture.lua("list:cellOf(1):command('nothing', 'open')").find("The template of the type \"row\" has no part named \"nothing\"."), std::string::npos);
    EXPECT_NE(fixture.lua("list:cellOf(1):bounds('nothing')").find("The template of the type \"row\" has no part named \"nothing\"."), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, ReportsTheMovesOfAReorderableCollection) {
    mountRows(30, ", reorderable = true, onReorder = function(event) moved = event.item .. ' ' .. event.from .. ' ' .. event.to list:move(event.from, event.to) end, onDragStart = function(event) lifted = event.item .. ' ' .. event.index end, onSelect = function(event) picked = event.item end");
    dragRow(2, 5);
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return lifted .. ', ' .. moved .. ', ' .. items[5].id .. ', ' .. tostring(picked)"), "i2 2, i2 2 5, i2, nil");

    // The keyboard presses an item, picks it up with a second press and drops it on another item.
    fixture.runLua("list:focus(1)");
    fixture.frames(2);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(fixture.lua("return picked"), "i1");
    key(haylen::input::Key::Enter);
    EXPECT_EQ(fixture.lua("return lifted"), "i1 1");
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(fixture.lua("return moved .. ', ' .. items[3].id"), "i1 1 3, i1");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, WritesPlayerValuesBackBeforeTheHandlersRun) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        rows = {}
        for i = 1, 30 do rows[i] = {id = 'r' .. i, on = false} end
        seen = 'none'
        gui = ui.mount(ui.column{ui.collection{id = 'list', height = 600, gap = 0, types = {row = {template = ui.toggle{part = 'switch', bind = {checked = 'on'}, height = 60}}},
            onChange = function(event)
                seen = event.part .. ' ' .. event.cell.item .. ' ' .. event.cell.index .. ' ' .. tostring(rows[event.cell.index].on) .. ' ' .. event.id
            end,
        }}, {placement = 'screen'})
        list = gui:collection('list')
        list:setItems(rows)
    )");
    // clang-format on
    fixture.frames(3);
    clickRow(2, 30.0F);
    EXPECT_EQ(fixture.lua("return seen"), "switch r2 2 true list");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, ReportsSelectionsWithTheItem) {
    mountRows(50, ", selection = 'single', onSelect = function(event) picked = event.item .. ' ' .. event.index .. ' ' .. tostring(event.selected) end");
    clickRow(3);
    EXPECT_EQ(fixture.lua("return picked .. ' ' .. table.concat(list.selected, ',')"), "i3 3 true i3");
}

// A page that arrives keeps every page the view needs, even when the view needs more pages than the collection keeps, so no page loads again while nothing scrolls.
TEST_F(CollectionTest, KeepsThePagesInViewWhenMoreShowThanItKeeps) {
    mountRows(10);
    fixture.runLua("loads = 0 list:setPages({count = 200, pageSize = 5, maxPages = 1, load = function(first, count) loads = loads + 1 local page = {} for i = 1, count do page[i] = {id = 'p' .. (first + i - 1), title = 'Page'} end return page end})");
    fixture.frames(10);
    const std::string settled = fixture.lua("return loads");
    fixture.frames(30);
    EXPECT_EQ(fixture.lua("return loads"), settled);
}

// Code that runs while the collection binds cells or loads a page never replaces the items, the nodes or the source that it runs inside.
TEST_F(CollectionTest, RefusesChangesWhileItBindsCellsOrLoadsAPage) {
    struct Refusal {
        std::string_view change;
        std::string_view message;
    };
    static constexpr std::string_view kItems = "The collection \"list\" cannot change its items while it binds cells or loads them.";
    static constexpr std::string_view kNodes = "The GUI cannot replace nodes or unmount while it draws, its collections bind cells or its composite nodes make their children.";
    static constexpr std::array<Refusal, 3> kRefusals{{{"list:insert(1, {{id = 'x'}})", kItems}, {"gui:replaceChildren('list', {})", kNodes}, {"gui:close()", kNodes}}};

    mountRows(100);
    fixture.runLua("try = function(change) message = select(2, pcall(change)) end");
    for (const Refusal& refusal : kRefusals) {
        fixture.runLua("message = nil list:setBinder('row', function() try(function() " + std::string(refusal.change) + " end) end) list.scrollOffset = list.scrollOffset > 0 and 0 or 3000");
        fixture.frames(3);
        EXPECT_NE(fixture.lua("return tostring(message)").find(refusal.message), std::string::npos) << refusal.change;
    }

    fixture.runLua("message = nil list:setBinder('row', nil) list:setPages({count = 50, load = function(first, count) try(function() list:setItems({}) end) local page = {} for i = 1, count do page[i] = {id = 'p' .. (first + i - 1), title = 'Page'} end return page end})");
    fixture.frames(3);
    EXPECT_NE(fixture.lua("return tostring(message)").find(kItems), std::string::npos);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(CollectionTest, StopsTheAppOnABinderError) {
    mountRows(100);
    fixture.runLua("list:setBinder('row', function() error('the binder broke') end) list.scrollOffset = 3000");
    EXPECT_NE(waitForError().find("the binder broke"), std::string::npos);
}

TEST_F(CollectionTest, StopsTheAppOnAnItemValueAPartRejects) {
    mountRows(100);
    fixture.runLua("items[70].title = {} list:reload(70) list.scrollOffset = 3900");
    EXPECT_NE(waitForError().find("The item \"i70\" gives the part \"title\" a value it does not accept."), std::string::npos);
}

TEST_F(CollectionTest, StopsTheAppOnAPageOfTheWrongLength) {
    fixture.runLua("ui = require('haylen.ui') pages = ui.mount(ui.collection{id = 'pages', height = 600, types = {entry = {template = ui.label{}}}}):collection('pages')");
    fixture.runLua("pages:setPages({count = 100, pageSize = 10, load = function() return {{id = 'only'}} end})");
    EXPECT_NE(waitForError().find("The page loader of the collection \"pages\" returned 1 items for a page of 10."), std::string::npos);
}

// A data grid shows the list of the app under its header, which reports the sort that a press on a title asks, so the app orders its list and sets it again.
TEST_F(CollectionTest, SortsTheListOfADataGridWhenAPressOnATitleAsks) {
    fixture.runLua("ui = require('haylen.ui') files = {} for i = 1, 1000 do files[i] = {id = 'f' .. i, name = 'File ' .. i, size = i} end");
    // clang-format off
    fixture.runLua(R"(
        local function sortFiles(event)
            table.sort(files, function(a, b)
                if event.descending then
                    return a.size > b.size
                end
                return a.size < b.size
            end)
            gui:set('list', {sortColumn = event.column, sortDescending = event.descending})
            list:setItems(files)
        end
        gui = ui.mount(ui.column{ui.dataGrid{id = 'list', width = 400, height = 600, cacheAhead = 0, cacheBehind = 0, onSort = sortFiles, columns = {{key = 'name', text = 'Name'}, {key = 'size', text = 'Size', width = 100, align = 'end'}}}}, {placement = 'screen'})
        list = gui:collection('list')
        list:setItems(files)
    )");
    // clang-format on
    fixture.frames(3);

    click(350.0F, 12.0F);
    click(350.0F, 12.0F);
    EXPECT_EQ(fixture.lua("return list:indexOf('f1000') .. ' ' .. gui:get('list').sortColumn .. ' ' .. tostring(gui:get('list').sortDescending)"), "1 size true");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A tree table shows the items of its property, so the collection that it is reports where it stands and takes no list of the app.
TEST_F(CollectionTest, ShowsTheRowsOfATreeTableFromItsProperties) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        gui = ui.mount(ui.column{ui.treeTable{id = 'list', height = 600, expanded = {'docs'}, onToggle = function(event) toggled = event.item .. ' ' .. tostring(event.expanded) end, columns = {{key = 'name', text = 'Name'}, {key = 'size', text = 'Size', width = 100}}, items = {
            {id = 'docs', name = 'Docs', size = 2, children = {{id = 'a', name = 'Alpha', size = 1}, {id = 'b', name = 'Beta', size = 1}}},
            {id = 'music', name = 'Music', size = 0},
        }}}, {placement = 'screen'})
        list = gui:collection('list')
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. list:indexOf('music')"), "4 4");
    EXPECT_NE(fixture.lua("list:setItems({})").find("The \"treeTable\" \"list\" shows the items of its property \"items\", so it takes no list or pages of items."), std::string::npos);
    EXPECT_NE(fixture.lua("list:insert(1, {{id = 'x'}})").find("The collection \"list\" has no list of items. Give it one with \"setItems\"."), std::string::npos);

    fixture.runLua("gui:set('list', {expanded = {}})");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. list:indexOf('music')"), "2 2");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A grid that selects cells moves along them with the arrows, reports the cell it selects and turns an editable check cell, so the app writes the value into its list.
TEST_F(CollectionTest, SelectsAndEditsTheCellsOfADataGrid) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        files = {{id = 'f1', name = 'File 1', done = false}, {id = 'f2', name = 'File 2', done = true}}
        gui = ui.mount(ui.column{ui.dataGrid{id = 'list', width = 400, height = 600, selection = 'single', selectionUnit = 'cell',
            onSelect = function(event) selected = event.item .. ' ' .. event.column end,
            onEdit = function(event) edited = event.item .. ' ' .. event.column .. ' ' .. tostring(event.checked) end,
            columns = {{key = 'name', text = 'Name', pin = 'start', width = 200}, {key = 'done', text = 'Done', type = 'check', editable = true, width = 80}}}}, {placement = 'screen'})
        list = gui:collection('list')
        list:setItems(files)
    )");
    // clang-format on
    fixture.frames(3);

    fixture.runLua("list:focus(2)");
    fixture.frames(2);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(fixture.lua("return selected .. ', ' .. gui:get('list').selectedColumn"), "f2 name, name");

    key(haylen::input::Key::Right);
    key(haylen::input::Key::Enter);
    EXPECT_EQ(fixture.lua("return edited"), "f2 done false");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// A tree table asks for the children of an open item that has them elsewhere, and shows them once the app gives them in its items.
TEST_F(CollectionTest, LoadsTheChildrenOfATreeTableWhenAnItemOpens) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        local function load(event)
            asked = event.item
            gui:set('list', {items = {{id = 'remote', name = 'Remote', children = {{id = 'r1', name = 'One'}}}}})
        end
        gui = ui.mount(ui.column{ui.treeTable{id = 'list', height = 600, onLoad = load, columns = {{key = 'name', text = 'Name'}}, items = {{id = 'remote', name = 'Remote', hasChildren = true}}}}, {placement = 'screen'})
        list = gui:collection('list')
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. tostring(asked)"), "1 nil");

    fixture.runLua("gui:set('list', {expanded = {'remote'}})");
    fixture.frames(4);
    EXPECT_EQ(fixture.lua("return list.count .. ' ' .. asked .. ' ' .. list:indexOf('r1')"), "2 remote 2");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

} // namespace haylen::lua::ui
