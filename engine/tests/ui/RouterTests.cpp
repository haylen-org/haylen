#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationSplit.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Router.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/Failure.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A frame with a middle where the tabs of the routes show, and screens that remember the parameters they were made from.
class RouterTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A screen that creates a split of its list and detail the first time it shows, as the screen of a tab of messages does.
    class SplitScreen final : public Screen {
      public:
        SplitScreen(Ui& owner, std::shared_ptr<Screen> list) : ui(owner), root(std::move(list)) {}

        [[nodiscard]] std::shared_ptr<Gui> build(core::Engine&, Placement placement) override {
            return ui.createGui(core::Json::parse(R"({"kind": "row", "children": [{"kind": "column", "id": "list", "grow": 1}, {"kind": "column", "id": "detail", "grow": 1}]})"), placement);
        }

        void appear(core::Engine&) override {
            if (!split) {
                split = ui.getNavigation().createSplit({.primary = {.gui = getGui(), .node = "list"}, .detail = {.gui = getGui(), .node = "detail"}, .root = root});
            }
        }

        std::shared_ptr<NavigationSplit> split;

      private:
        Ui& ui;
        std::shared_ptr<Screen> root;
    };

    RouterTest() {
        frame = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "middle", "grow": 1, "align": "stretch"}]})");
    }

    // A screen whose name holds the parameters it was made from, and whose GUI holds the areas of a split.
    std::shared_ptr<test::RecordingScreen> make(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log, R"({"kind": "row", "children": [{"kind": "column", "id": "list", "grow": 1}, {"kind": "column", "id": "detail", "grow": 1}]})");
    }

    Router::Factory named(const std::string& prefix, const char* key = nullptr) {
        // clang-format off
        return [this, prefix, key](const core::Json& parameters) {
            const std::string name = key == nullptr ? prefix : prefix + ":" + parameters.at(key).dump();
            return make(name);
        };
        // clang-format on
    }

    [[nodiscard]] Navigation& getNavigation() {
        return getUi().getNavigation();
    }

    // Tabs for the home and the search, whose roots are screens of their names.
    std::shared_ptr<NavigationTabs> createTabs() {
        // clang-format off
        return getNavigation().createTabs({.region = {.gui = frame, .node = "middle"}, .tabs = {
            {.id = "home", .root = [this] { return make("home"); }},
            {.id = "search", .root = [this] { return make("search"); }},
        }, .selected = "home"});
        // clang-format on
    }

    std::vector<Router::Route> createRoutes() {
        return {
            {.name = "home", .path = "home", .tab = "home"},
            {.name = "artist", .path = "artist/{artist}", .tab = "search", .screen = named("artist", "artist")},
            {.name = "album", .path = "artist/{artist}/album/{id:integer}", .query = {{"track", Router::Type::Integer}}, .parent = "artist", .screen = named("album", "id")},
            {.name = "player", .path = "player", .present = Presentation::Options{.style = std::string(Presentation::kFullScreen)}, .screen = named("player")},
        };
    }

    // The names of the screens of a stack, from the root to the top.
    [[nodiscard]] static std::string describe(const NavigationStack& stack) {
        std::string names;
        for (const std::shared_ptr<Screen>& screen : stack.getScreens()) {
            names += (names.empty() ? "" : " ") + std::static_pointer_cast<test::RecordingScreen>(screen)->getName();
        }

        return names;
    }

    std::shared_ptr<Gui> frame;
    std::vector<std::string> log;
};

// A path matches with its typed parameters, a link of a scheme of the app reads its host as the first segment, a web link of a host of the app reads its path, and a segment of another type matches no route.
TEST_F(RouterTest, MatchesLinksWithTheirTypedParameters) {
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = createTabs(), .schemes = {"music"}, .hosts = {"music.example.com"}});
    const std::optional<Router::Match> album = router->match("music://artist/sea%20wolves/album/7?track=3&utm=mail#top");
    ASSERT_TRUE(album.has_value());
    EXPECT_EQ(album->route->name, "album");
    EXPECT_EQ(album->parameters, (core::Json{{"artist", "sea wolves"}, {"id", 7}, {"track", 3}}));

    const std::optional<Router::Match> artist = router->match("https://music.example.com/artist/42");
    ASSERT_TRUE(artist.has_value());
    EXPECT_EQ(artist->parameters, (core::Json{{"artist", "42"}}));
    const std::optional<Router::Match> home = router->match("/home");
    ASSERT_TRUE(home.has_value());
    EXPECT_EQ(home->route->name, "home");
    EXPECT_TRUE(router->match("HTTPS://Music.Example.com/artist/42").has_value());
    EXPECT_TRUE(router->match("Music://artist/42").has_value());
    EXPECT_FALSE(router->match("music://artist/42/album/seven").has_value());
    EXPECT_FALSE(router->match("photos://artist/42").has_value());
    EXPECT_FALSE(router->match("https://other.example.com/artist/42").has_value());
    EXPECT_THROW(static_cast<void>(router->match("artist/42/album/7?track=first")), std::invalid_argument);

    // Anyone can write a link whose escapes are no text, which would fail the state of the navigation as the app saves it.
    EXPECT_FALSE(router->match("music://artist/%FF%FE").has_value());
    EXPECT_TRUE(router->match("music://artist/42?utm=%C3").has_value());
    EXPECT_TRUE(router->match("music://artist/%C3%A9").has_value());
}

// A link selects the tab of its route and builds its stack from the root of the tab, the screens of its parents and its own screen, and a link of a presentation presents its screen over them.
TEST_F(RouterTest, OpensALinkWithTheScreensOfItsParentsInItsTab) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .schemes = {"music"}});
    frames(2);

    router->open("music://artist/42/album/7");
    frames(30);
    EXPECT_EQ(tabs->getSelected(), "search");
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"42\" album:7");
    EXPECT_EQ(router->getLocation(*tabs->getCurrent()->getTop()), "artist/42/album/7");

    router->push("player");
    frames(30);
    ASSERT_EQ(getNavigation().getPresentations().size(), 1U);
    const std::shared_ptr<Presentation> player = getNavigation().getPresentations().front();
    EXPECT_EQ(router->getLocation(*player->getScreen()), "player");

    // A link replaces what the person was doing, so the presentation leaves.
    router->open("home");
    frames(30);
    EXPECT_EQ(tabs->getSelected(), "home");
    EXPECT_TRUE(getNavigation().getPresentations().empty());
    EXPECT_EQ(player->getReason(), Presentation::Reason::Replaced);
    EXPECT_THROW(router->open("music://nowhere"), std::invalid_argument);
}

// The link that launched the app arrives before the app creates its router, such as while its first scene loads, and the first router that opens links opens it once, after the state it restored.
TEST_F(RouterTest, OpensTheLinkThatLaunchedTheAppOnceTheRouterStarts) {
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://lost/1"});
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/12"});
    frames(2);

    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .schemes = {"music"}});
    frames(30);
    EXPECT_EQ(tabs->getSelected(), "search");
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"12\"");

    tabs->select("home");
    frames(30);
    const std::shared_ptr<Router> second = getNavigation().createRouter({.routes = createRoutes(), .tabs = createTabs(), .schemes = {"music"}});
    frames(30);
    EXPECT_EQ(tabs->getSelected(), "home");
}

// A link that would close a screen with unsaved work asks it as the system back does, leaves everything in place while the screen keeps it, and opens once that screen left.
TEST_F(RouterTest, WaitsWithALinkForTheScreenThatKeepsItsPlace) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .schemes = {"music"}});
    router->open("artist/9");
    const std::shared_ptr<test::RecordingScreen> artist = std::static_pointer_cast<test::RecordingScreen>(tabs->getCurrent()->getTop());
    const auto draft = make("draft");
    draft->keeping = true;
    const std::shared_ptr<Presentation> sheet = getNavigation().present(draft, {});
    frames(30);

    log.clear();
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/42"});
    frames(30);
    EXPECT_EQ(log, std::vector<std::string>{"draft:back"});
    EXPECT_FALSE(sheet->isDismissed());
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"9\"");
    EXPECT_EQ(router->getWaitingLink(), "music://artist/42");

    // The screen under the sheet is asked too once the sheet left, and the link goes on waiting for it.
    artist->keeping = true;
    sheet->dismiss();
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"9\"");
    EXPECT_EQ(router->getWaitingLink(), "music://artist/42");

    tabs->getCurrent()->pop();
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"42\"");
    EXPECT_EQ(router->getWaitingLink(), std::nullopt);

    const std::shared_ptr<Presentation> second = getNavigation().present(draft, {});
    frames(30);
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/7"});
    frames(2);
    router->dropWaitingLink();
    second->dismiss();
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"42\"");
}

// A route with a detail shows its screen as the detail of the split that the screen under it holds.
TEST_F(RouterTest, ShowsADetailInTheSplitOfTheScreenUnderIt) {
    const auto inbox = make("inbox");
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = {.gui = frame, .node = "middle"}, .root = inbox});
    frames(2);
    const std::shared_ptr<NavigationSplit> split = getNavigation().createSplit({.primary = {.gui = inbox->getGui(), .node = "list"}, .detail = {.gui = inbox->getGui(), .node = "detail"}, .root = make("people")});
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = {{.name = "chat", .path = "chat/{person}", .detail = true, .screen = named("chat", "person")}}, .stack = stack});
    router->open("chat/ana");
    frames(30);
    EXPECT_EQ(describe(*split->getDetail()), "chat:\"ana\"");

    const std::shared_ptr<Router> lost = getNavigation().createRouter({.routes = {{.name = "chat", .path = "chat/{person}", .detail = true, .screen = named("chat", "person")}}, .stack = split->getDetail()});
    EXPECT_THROW(lost->push("chat/bruno"), std::logic_error);
}

// A detail restored in a tab that is not selected shows once the screen of the tab created its split, the first time the tab shows, and the router keeps it meanwhile.
TEST_F(RouterTest, RestoresADetailOnceTheSplitOfItsTabShows) {
    const auto mail = std::make_shared<SplitScreen>(getUi(), make("inbox"));
    // clang-format off
    const std::shared_ptr<NavigationTabs> tabs = getNavigation().createTabs({.region = {.gui = frame, .node = "middle"}, .tabs = {
        {.id = "home", .root = [this] { return make("home"); }},
        {.id = "mail", .root = [mail] { return mail; }},
    }, .selected = "home"});
    // clang-format on
    std::vector<Router::Route> routes{{.name = "chat", .path = "chat/{person}", .tab = "mail", .detail = true, .screen = named("chat", "person")}};
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = std::move(routes), .tabs = tabs});
    frames(2);

    router->restore({{"tab", "home"}, {"details", {"chat/ana"}}});
    frames(2);
    EXPECT_EQ(tabs->getSelected(), "home");
    EXPECT_EQ(mail->split, nullptr);
    EXPECT_EQ(router->save().at("details"), (core::Json{"chat/ana"}));

    tabs->select("mail");
    frames(30);
    ASSERT_NE(mail->split, nullptr);
    EXPECT_EQ(describe(*mail->split->getDetail()), "chat:\"ana\"");
    EXPECT_EQ(router->save().at("details"), (core::Json{"chat/ana"}));
}

// The state of the navigation reads back as the same tabs, stacks and presentations, made again from their locations.
TEST_F(RouterTest, SavesAndRestoresTheStateOfTheNavigation) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs});
    router->open("artist/42/album/7?track=3");
    router->push("player");
    frames(30);
    const core::Json state = router->save();
    EXPECT_EQ(state.at("tab"), "search");
    EXPECT_EQ(state.at("stacks").at("search"), (core::Json{"artist/42", "artist/42/album/7?track=3"}));
    EXPECT_EQ(state.at("presented"), (core::Json{"player"}));

    router->open("home");
    frames(30);
    core::Json changed = state;
    changed["stacks"]["search"].push_back("lost/1");
    router->restore(changed);
    frames(30);
    EXPECT_EQ(tabs->getSelected(), "search");
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"42\" album:7");
    EXPECT_EQ(getNavigation().getPresentations().size(), 1U);
}

// A link that opens the app reaches the router through `linkOpened`. One that no route reads, such as one whose query does not read as its type, is told like a link that no route matches, and the links after it still open.
TEST_F(RouterTest, TellsALinkThatNoRouteReadsAndOpensTheNextOne) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .schemes = {"music"}});
    std::vector<std::string> missed;
    static_cast<void>(router->unmatched.connect([&missed](const std::string& url) { missed.push_back(url); }));

    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/7/album/1?track=first"});
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/7"});
    frames(30);
    EXPECT_EQ(missed, (std::vector<std::string>{"music://artist/7/album/1?track=first"}));
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"7\"");
}

// The state that a router keeps survives one owner that ends its tabs before it, as a scene does when the app stops, and a router whose state fails to build closes and leaves the links to the next one.
TEST_F(RouterTest, KeepsTheStateWhenItsTabsCloseFirstAndClosesWhenItFailsToBuildIt) {
    std::shared_ptr<NavigationTabs> tabs = createTabs();
    std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .restore = true});
    router->open("artist/42");
    frames(30);
    // clang-format off
    core::ScopedConnection ending(getEngine().getEvents().on<core::Engine::AppStopping>([&](const core::Engine::AppStopping&, core::EventBus::Event&) {
        tabs->close();
        router->close();
    }));
    // clang-format on
    getEngine().requestRestart();
    getFixture().restart();
    ending.disconnect();

    frame = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "middle", "grow": 1, "align": "stretch"}]})");
    tabs = createTabs();
    router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .restore = true});
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"42\"");
    router->close();
    tabs->close();

    getEngine().requestRestart();
    getFixture().restart();
    frame = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "middle", "grow": 1, "align": "stretch"}]})");
    tabs = createTabs();
    std::vector<Router::Route> failing = createRoutes();
    failing[1].screen = [](const core::Json&) -> std::shared_ptr<Screen> { throw std::runtime_error("The artist could not load."); };
    EXPECT_THROW(static_cast<void>(getNavigation().createRouter({.routes = std::move(failing), .tabs = tabs, .schemes = {"music"}, .restore = true})), std::runtime_error);

    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/9"});
    frames(2);
    EXPECT_EQ(tabs->getSelected(), "home");
    router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .schemes = {"music"}});
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"9\"");
}

// A screen that a route presented belongs to the router, so it leaves with it instead of staying over what the app shows next, while the state keeps its location and the stacks and what the app presented itself stay.
TEST_F(RouterTest, TakesTheScreensItPresentedAlongAsItCloses) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .restore = true});
    const std::shared_ptr<Presentation> own = getNavigation().present(make("own"), {});
    router->push("artist/42");
    router->push("player");
    frames(30);
    ASSERT_EQ(getNavigation().getPresentations().size(), 2U);
    const std::shared_ptr<Presentation> player = getNavigation().getPresentations().back();

    log.clear();
    router->close();
    EXPECT_EQ(log, (std::vector<std::string>{"player:disappear", "player:disappeared", "player:remove"}));
    EXPECT_EQ(player->getReason(), Presentation::Reason::Owner);
    EXPECT_EQ(getNavigation().getPresentations(), (std::vector<std::shared_ptr<Presentation>>{own}));
    EXPECT_EQ(describe(*tabs->getCurrent()), "home artist:\"42\"");

    const std::shared_ptr<Router> next = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs});
    EXPECT_TRUE(next->save().at("presented").empty());
}

// A plus sign stands for a space only in a query, so a segment of a path keeps it.
TEST_F(RouterTest, ReadsAPlusSignAsASpaceOnlyInTheQuery) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = {.gui = frame, .node = "middle"}, .root = make("root")});
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = {{.name = "search", .path = "search/{term}", .query = {{"q", Router::Type::String}}}}, .stack = stack});
    const std::optional<Router::Match> search = router->match("search/rock+roll?q=rock+roll");
    ASSERT_TRUE(search.has_value());
    EXPECT_EQ(search->parameters, (core::Json{{"term", "rock+roll"}, {"q", "rock roll"}}));
}

// A route whose path has no segment, such as the address of a site alone, keeps its screen in the state like any other.
TEST_F(RouterTest, KeepsTheScreenOfARouteWithoutSegments) {
    const std::shared_ptr<NavigationStack> stack = getNavigation().createStack({.region = {.gui = frame, .node = "middle"}, .root = make("root")});
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = {{.name = "start", .path = "", .screen = named("start")}}, .stack = stack, .hosts = {"music.example.com"}});
    router->push("https://music.example.com");
    const core::Json state = router->save();
    stack->popToRoot();
    router->restore(state);
    EXPECT_EQ(describe(*stack), "root start");
}

// A saved location whose query no longer reads as its type is left out, and the rest of the state builds again.
TEST_F(RouterTest, LeavesOutASavedLocationThatNoRouteReads) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs});
    frames(2);
    router->restore({{"tab", "search"}, {"stacks", {{"search", {"artist/42", "artist/42/album/7?track=first"}}}}});
    frames(30);
    EXPECT_EQ(tabs->getSelected(), "search");
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"42\"");
}

// A router whose tabs closed shows nothing, so the links, the one that launched the app among them, go to a router that still shows.
TEST_F(RouterTest, LeavesLinksToTheRoutersThatStillShow) {
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/12"});
    frames(2);
    const std::shared_ptr<NavigationTabs> gone = createTabs();
    const std::shared_ptr<Router> stale = getNavigation().createRouter({.routes = createRoutes(), .tabs = gone, .schemes = {"music"}});
    gone->close();

    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    const std::shared_ptr<Router> router = getNavigation().createRouter({.routes = createRoutes(), .tabs = tabs, .schemes = {"music"}});
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"12\"");

    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/7"});
    frames(30);
    EXPECT_EQ(describe(*tabs->getCurrent()), "search artist:\"7\"");
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(RouterTest, RefusesRoutesThatCannotWork) {
    const std::shared_ptr<NavigationTabs> tabs = createTabs();
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = createRoutes()})); }), "A router shows its routes in the stacks of \"tabs\" or in one \"stack\".");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = {{.name = "a", .path = "a"}, {.name = "a", .path = "b"}}, .tabs = tabs})); }), "The route \"a\" is given more than once.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = {{.name = "a", .path = "a", .tab = "lost"}}, .tabs = tabs})); }), "The route \"a\" shows in the tab \"lost\", which the router has no tabs with.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = {{.name = "a", .path = "a", .parent = "b"}, {.name = "b", .path = "b", .parent = "a"}}, .tabs = tabs})); }), "The parents of the route \"a\" lead back to a route they passed.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = {{.name = "a", .path = "a/{id:color}"}}, .tabs = tabs})); }), "The path of the route \"a\" has a parameter of the type \"color\", which is not \"string\", \"integer\", \"number\" or \"boolean\".");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = {{.name = "a", .path = "a", .detail = true, .present = Presentation::Options{}}}, .tabs = tabs})); }), "The route \"a\" shows its screen as a detail or as a presentation, not as both.");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(getNavigation().createRouter({.routes = {{.name = "artist", .path = "artist/{artist}"}, {.name = "album", .path = "album/{id}", .parent = "artist"}}, .tabs = tabs})); }), "The path of the route \"album\" lacks the parameter \"artist\" of its parent \"artist\".");
}

} // namespace haylen::ui
