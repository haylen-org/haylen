#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Screen.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordingScreen.hpp"

namespace haylen::lua::ui {

// A frame with a middle where the tabs of the routes show, and screens that remember the parameters they were made from.
class RouterTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    RouterTest() {
        frame = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "middle", "grow": 1, "align": "stretch"}]})");
    }

    // A screen whose name holds the parameters it was made from, and whose GUI holds the areas of a split.
    std::shared_ptr<test::RecordingScreen> make(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log, R"({"kind": "row", "children": [{"kind": "column", "id": "list", "grow": 1}, {"kind": "column", "id": "detail", "grow": 1}]})");
    }

    [[nodiscard]] haylen::ui::Navigation& getNavigation() {
        return getUi().getNavigation();
    }

    // Tabs for the home and the search, whose roots are screens of their names.
    std::shared_ptr<haylen::ui::NavigationTabs> createTabs() {
        // clang-format off
        return getNavigation().createTabs({.region = {.gui = frame, .node = "middle"}, .tabs = {
            {.id = "home", .root = [this] { return make("home"); }},
            {.id = "search", .root = [this] { return make("search"); }},
        }, .selected = "home"});
        // clang-format on
    }

    std::shared_ptr<haylen::ui::Gui> frame;
    std::vector<std::string> log;
};

// Routes of Lua open links with typed parameters through the tabs and the screens of their parents, push a location, match a link and locate a screen, tell about a link that no route matches, and keep the state of the navigation across a restart.
TEST_F(RouterTest, RoutesLinksFromLuaAndKeepsTheStateAcrossARestart) {
    // clang-format off
    const std::string app = R"(
        local haylen = require('haylen')
        ui = require('haylen.ui')
        Page = haylen.class('Page', ui.Screen)
        function Page:init(name) self.name = name end
        function Page:build() return ui.column{ui.label{text = self.name}} end
        frame = ui.mount(ui.column{ui.column{id = 'middle', grow = 1, align = 'stretch'}}, {placement = 'screen'})
        tabs = ui.newNavigationTabs{gui = frame, id = 'middle', tabs = {{id = 'home', root = function() return Page('home') end}, {id = 'search', root = function() return Page('search') end}}}
        missed = {}
        router = ui.newRouter{tabs = tabs, schemes = {'music'}, restore = true, routes = {
            {name = 'home', path = 'home', tab = 'home'},
            {name = 'artist', path = 'artist/{artist}', tab = 'search', screen = function(p) return Page('artist ' .. p.artist) end},
            {name = 'album', path = 'artist/{artist}/album/{id:integer}', query = {track = 'integer'}, parent = 'artist', screen = function(p) return Page('album ' .. p.id .. ' ' .. tostring(p.track)) end},
            {name = 'player', path = 'player', present = {style = 'fullScreen'}, screen = function() return Page('player') end},
        }}
        router:on('unmatched', function(event) missed[#missed + 1] = event.url end)
        function names()
            local list = {}
            for index, screen in ipairs(tabs.current.screens) do list[index] = screen.name end
            return tabs.selected .. ': ' .. table.concat(list, ', ')
        end
    )";
    // clang-format on
    getFixture().runLua(app);
    getFixture().runLua("router:open('music://artist/sea/album/7?track=2')");
    getEngine().getEvents().emit(haylen::core::Engine::LinkOpened{.url = "music://lost/1"});
    frames(30);
    EXPECT_EQ(getFixture().lua("return names()"), "search: search, artist sea, album 7 2");
    EXPECT_EQ(getFixture().lua("return router:location(tabs.current.top) .. ' ' .. table.concat(missed, ',')"), "artist/sea/album/7?track=2 music://lost/1");
    EXPECT_EQ(getFixture().lua("local name, p = router:match('music://artist/sea/album/7') return name .. ' ' .. p.artist .. ' ' .. p.id"), "album sea 7");
    EXPECT_EQ(getFixture().lua("return tostring(router:match('music://lost'))"), "nil");
    EXPECT_NE(getFixture().lua("router:open('lost/1')").find("No route matches the link \"lost/1\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("router:match('artist/a/album/7?track=one')").find("The query parameter \"track\" of the link \"artist/a/album/7?track=one\" must be of the type \"integer\"."), std::string::npos);
    EXPECT_NE(getFixture().lua("ui.newRouter{tabs = tabs, routes = {{name = 'a', path = 'a', speed = 2}}}").find("Unknown option \"speed\""), std::string::npos);

    // A screen that keeps its place holds a link back until it leaves or the app drops the link.
    getFixture().runLua("draft = Page('draft') function draft:back() return true end sheet = ui.present(draft)");
    getEngine().getEvents().emit(haylen::core::Engine::LinkOpened{.url = "music://home"});
    frames(30);
    EXPECT_EQ(getFixture().lua("return router.waitingLink"), "music://home");
    getFixture().runLua("router:dropWaitingLink() sheet:dismiss()");
    frames(30);
    EXPECT_EQ(getFixture().lua("return tostring(router.waitingLink) .. ' ' .. tabs.selected"), "nil search");

    // A restart, such as after a change of the code in development, builds the same state again from the locations the router kept.
    getFixture().runLua("router:push('player')");
    frames(30);
    getEngine().requestRestart();
    getFixture().restart();
    getFixture().runLua(app);
    frames(30);
    EXPECT_EQ(getFixture().lua("return names()"), "search: search, artist sea, album 7 2");
    EXPECT_EQ(getUi().getNavigation().getPresentations().size(), 1U);
}

} // namespace haylen::lua::ui
