#include <gtest/gtest.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/storage/ResumeStoreProvider.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTabs.hpp"
#include "haylen/ui/Router.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingScreen.hpp"
#include "support/TestApplication.hpp"

namespace haylen::ui {

// Every app of the fixture adds a plugin that replaces the resume store of the engine with one that keeps its sections in memory of the test, so they outlive every engine as a store in the cloud outlives the app.
class NavigationResumeTest : public ::testing::Test {
  protected:
    using Sections = std::map<std::string, std::string, std::less<>>;

    class MemoryResumeStore final : public storage::ResumeStoreProvider {
      public:
        explicit MemoryResumeStore(Sections& value) : sections(value) {}

        void keep(std::string_view section, std::string_view value) override {
            sections.insert_or_assign(std::string(section), std::string(value));
        }

        [[nodiscard]] storage::ResumeStoreClient::Restored getRestored(std::string_view section) override {
            const auto found = sections.find(section);
            if (found == sections.end()) {
                return {};
            }

            return {.value = found->second, .age = 0.0, .next = nullptr};
        }

      private:
        Sections& sections;
    };

    class MemoryResumePlugin final : public core::Plugin {
      public:
        static constexpr std::string_view kId = "test.memory-resume";

        explicit MemoryResumePlugin(Sections& value) : store(value) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId(kId);
            definition.setName("Memory resume store");
            definition.provide(storage::ResumeStoreClient::kName, store.getObject());
        }

      private:
        MemoryResumeStore store;
    };

    // Makes the application of every start of the app, which the first start and the restarts share.
    class Fixture final : public test::EngineFixture {
      public:
        explicit Fixture(ApplicationMaker maker) : EngineFixture({}, nullptr, {}, std::move(maker)) {}
    };

    // clang-format off
    NavigationResumeTest() : fixture([this] {
        return std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
            set.add(std::make_unique<MemoryResumePlugin>(kept));
            set.choose(storage::ResumeStoreClient::kName, MemoryResumePlugin::kId);
        });
    }) {}
    // clang-format on

    [[nodiscard]] Ui& getUi() {
        return fixture.engine().getService<Ui>();
    }

    // Mounts a frame with tabs for the home and the search and a router of their routes that restores its state.
    void open() {
        Ui& ui = getUi();
        frame = ui.createGui(core::Json::parse(R"({"kind": "column", "children": [{"kind": "column", "id": "middle", "grow": 1, "align": "stretch"}]})"));
        ui.mount(frame);
        // clang-format off
        tabs = ui.getNavigation().createTabs({.region = {.gui = frame, .node = "middle"}, .tabs = {
            {.id = "home", .root = [this] { return make("home"); }},
            {.id = "search", .root = [this] { return make("search"); }},
        }, .selected = "home"});
        const Router::Factory artist = [this](const core::Json& parameters) { return make("artist " + parameters.at("artist").get<std::string>()); };
        // clang-format on
        router = ui.getNavigation().createRouter({.routes = {{.name = "home", .path = "home", .tab = "home"}, {.name = "artist", .path = "artist/{artist}", .tab = "search", .screen = artist}}, .tabs = tabs, .restores = true});
    }

    std::shared_ptr<Screen> make(const std::string& name) {
        return std::make_shared<test::RecordingScreen>(getUi(), name, log);
    }

    // The names of the screens of the stack of the selected tab, from the root to the top.
    [[nodiscard]] std::string describe() {
        std::string names = tabs->getSelected() + ":";
        for (const std::shared_ptr<Screen>& screen : tabs->getCurrent()->getScreens()) {
            names += " " + std::static_pointer_cast<test::RecordingScreen>(screen)->getName();
        }

        return names;
    }

    Sections kept;
    Fixture fixture;
    std::vector<std::string> log;
    std::shared_ptr<Gui> frame;
    std::shared_ptr<NavigationTabs> tabs;
    std::shared_ptr<Router> router;
};

// The navigation keeps its locations in the resume store that a plugin chose over the store of the engine, and the next start builds the same screens from them.
TEST_F(NavigationResumeTest, KeepsTheNavigationInTheResumeStoreOfAPlugin) {
    open();
    router->open("artist/42");
    fixture.frames(30);
    ASSERT_EQ(describe(), "search: search artist 42");

    // The navigation holds its router and tabs until the app stops, when the router keeps its state.
    router.reset();
    tabs.reset();
    frame.reset();
    fixture.engine().requestRestart();
    fixture.restart();
    ASSERT_TRUE(kept.contains(Navigation::kResumeSection));
    EXPECT_NE(kept.at(std::string(Navigation::kResumeSection)).find("artist/42"), std::string::npos);

    open();
    fixture.frames(30);
    EXPECT_EQ(describe(), "search: search artist 42");
}

} // namespace haylen::ui
