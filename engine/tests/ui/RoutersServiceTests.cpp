#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "UsherPlugin.h"
#include "core/VariantJson.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/test/FakeUiRouteScreens.hpp"
#include "haylen/test/FakeUiScreen.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/RoutersClient.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// An app of any language opens its screens by links: an artist of a music app and an album over the artist.
class RoutersServiceTest : public ::testing::Test, public test::UiFixture {
  protected:
    RoutersServiceTest() : test::UiFixture(std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.appPlugins = {{.id = "c-usher", .entry = &haylen_plugin_c_usher}}})) {}

    void SetUp() override {
        root.answers.build = [] { return makeTree("Library"); };
        // clang-format off
        maker.answers.makeScreen = [this](std::string_view route, const core::Variant& parameters) {
            const std::string title = std::string(route) + core::VariantJson::toJson(parameters).dump();
            made.push_back(title);
            screens[title].answers.build = [title] { return makeTree(title); };
            screens[title].answers.getName = [name = std::string(route)]() -> std::string_view { return name; };
            return screens[title].getClient();
        };
        // clang-format on
        maker.answers.unmatched = [this](std::string_view link) { lost.emplace_back(link); };

        const core::Variant area = core::VariantJson::fromJson(core::Json::parse(R"({"kind": "column", "id": "area", "width": 800, "height": 600})"));
        stack = navigation.createStack({.gui = guis.mount(area, {.placement = Placement::Screen}), .node = "area", .root = root.getClient()});
        const std::array<HaylenUiRoutersRoute, 2> routes{RoutersClient::Route::toC({.name = "artist", .path = "artist/{id:integer}"}), RoutersClient::Route::toC({.name = "album", .path = "artist/{id:integer}/album/{name}", .parent = "artist"})};
        const std::array<HaylenString, 1> schemes{core::ContractValues::toC("music")};
        router = routers.create(0, maker.getClient(), {.stack = stack, .routes = routes, .schemes = schemes, .links = true});
        frames(2);
    }

    [[nodiscard]] static core::Variant makeTree(std::string_view title) {
        return core::VariantJson::fromJson({{"kind", "label"}, {"text", title}});
    }

    [[nodiscard]] HaylenObject getScout() {
        return getEngine().findObject(core::Names::intern(TEST_USHER_SERVICE));
    }

    [[nodiscard]] std::string getScoutLog() {
        return static_cast<const TestUsherTable*>(getScout().table)->getLog(getScout().self);
    }

    static constexpr std::string_view kArtist = R"(artist{"id":7})";
    static constexpr std::string_view kAlbum = R"(album{"id":7,"name":"Blue Sea"})";

    GuisClient guis = getEngine().findClient<GuisClient>();
    NavigationClient navigation = getEngine().findClient<NavigationClient>();
    RoutersClient routers = getEngine().findClient<RoutersClient>();
    test::FakeUiScreen root;
    std::map<std::string, test::FakeUiScreen, std::less<>> screens;
    test::FakeUiRouteScreens maker;
    std::vector<std::string> made;
    std::vector<std::string> lost;
    HaylenHandle stack = 0;
    HaylenHandle router = 0;
};

TEST_F(RoutersServiceTest, ALinkShowsTheScreenOfItsRouteOverTheOneOfItsParent) {
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/7/album/Blue%20Sea"});
    EXPECT_EQ(made, (std::vector<std::string>{std::string(kArtist), std::string(kAlbum)}));
    EXPECT_EQ(routers.getLocation(router, screens.find(kAlbum)->second.getClient()), "artist/7/album/Blue%20Sea");
    EXPECT_EQ(routers.getLocation(router, root.getClient()), "");

    const RoutersClient::Match match = routers.match(router, "artist/9");
    EXPECT_TRUE(match.matched);
    EXPECT_EQ(match.route, "artist");
    EXPECT_FALSE(routers.match(router, "artist/nobody").matched);

    // A link that no route matches reaches the plugin, and the screens stay.
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://concerts"});
    EXPECT_EQ(lost, (std::vector<std::string>{"music://concerts"}));
    EXPECT_THROW(routers.open(router, "music://concerts", {}), core::ContractError);
    EXPECT_EQ(made.size(), 2U);
}

// An analytics written in C follows the screens and the clicks of an app that never calls it, and reaches the GUI that it heard.
TEST_F(RoutersServiceTest, APluginOfCFollowsTheScreensAndTheClicksOfTheApp) {
    EXPECT_EQ(getScoutLog(), "+ \n");
    routers.open(router, "artist/7", {.effect = "none"});
    frames(2);
    EXPECT_NE(getScoutLog().find("- \n"), std::string::npos);
    EXPECT_NE(getScoutLog().find("+artist artist/7\n"), std::string::npos);
    navigation.popToRoot(stack, {.effect = "none"});
    frames(2);
    EXPECT_NE(getScoutLog().find("-artist artist/7\n"), std::string::npos);
    EXPECT_NE(getScoutLog().rfind("+ \n"), 0U);

    // The app mounts a GUI of its own, which no plugin made.
    const std::shared_ptr<Gui> own = getUi().createGui(core::Json::parse(R"({"kind": "column", "children": [{"kind": "button", "id": "save", "text": "Save"}]})"), Placement::Screen);
    getUi().mount(own, {.layer = 1});
    frames(2);
    click(*own, "save");
    EXPECT_TRUE(getScoutLog().ends_with("click save\n"));
    EXPECT_EQ(static_cast<const TestUsherTable*>(getScout().table)->hideLast(getScout().self, nullptr), HAYLEN_RESULT_OK);
    EXPECT_FALSE(own->isVisible());
    getUi().unmount(*own);
}

// An app that signs out as a link opens lets go of its router while the router asks it for the screens.
TEST_F(RoutersServiceTest, ARouterThatItsPluginReleasesAsItMakesAScreenOpensNothingMore) {
    // clang-format off
    maker.answers.makeScreen = [this](std::string_view route, const core::Variant&) {
        made.emplace_back(route);
        if (made.size() == 1) {
            routers.release(router);
        }

        return root.getClient();
    };
    // clang-format on
    getEngine().getEvents().emit(core::Engine::LinkOpened{.url = "music://artist/7/album/Blue%20Sea"});
    EXPECT_EQ(made, (std::vector<std::string>{"artist"}));
    EXPECT_THROW(routers.open(router, "artist/7", {}), core::ContractError);
}

TEST_F(RoutersServiceTest, AStateBuildsTheSameScreensAgain) {
    routers.open(router, "artist/7/album/Blue%20Sea", {.effect = "none"});
    const core::Json state = core::VariantJson::toJson(routers.save(router));
    navigation.popToRoot(stack, {.effect = "none"});
    frames(2);
    made.clear();

    routers.restore(router, core::VariantJson::fromJson(state));
    EXPECT_EQ(made, (std::vector<std::string>{std::string(kArtist), std::string(kAlbum)}));

    routers.release(router);
    EXPECT_THROW(routers.open(router, "artist/7", {}), core::ContractError);
}

} // namespace haylen::ui
