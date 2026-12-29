#include <gtest/gtest.h>

#include <cstdint>
#include <format>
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
#include "haylen/core/SceneManager.hpp"
#include "haylen/scenes/ViewsClient.hpp"
#include "haylen/scenes/ViewsProvider.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingScene.hpp"
#include "support/TestApplication.hpp"

namespace haylen::scenes {

// The frame of an app whose views come from a plugin in place of the scene manager of the engine.
class ViewsTest : public ::testing::Test {
  protected:
    // Renders a view of its own, such as a mirror, before the view of what the app runs.
    class TwoViews final : public core::Plugin, public ViewsProvider {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.views");
            definition.provide(ViewsClient::kName, ViewsProvider::getObject());
        }

        [[nodiscard]] std::uint32_t getCount() noexcept override {
            return 2;
        }
        [[nodiscard]] ViewsClient::View beginView(std::uint32_t index) override {
            return {.index = index, .current = index == 1, .effect = false, .next = nullptr};
        }
        void endView(std::uint32_t) override {}
    };

    [[nodiscard]] static std::unique_ptr<core::Application> createApplication() {
        return std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) { set.add(std::make_unique<TwoViews>()); });
    }

    [[nodiscard]] static std::map<std::string, std::string> createPackage(std::string_view engineSection) {
        return {{"haylen.json", std::format(R"({{"name": "Views", "identifier": "com.haylen.app.tests", "engine": {}}})", engineSection)}};
    }

    [[nodiscard]] static std::shared_ptr<ui::Gui> createLabel(ui::Ui& ui) {
        return ui.createGui(core::Json::parse(R"({"kind": "label", "text": "Views"})"));
    }
};

// The scene of the app and its GUI, and the GUI of no scene, each draw once in a frame of two views.
TEST_F(ViewsTest, DrawsTheScenesAndTheirGuisInTheCurrentViewOfAPlugin) {
    std::vector<std::string> log;
    test::EngineFixture fixture(createPackage(R"({"choose": {"haylen.scenes.Views": "test.views"}})"), createApplication());
    ui::Ui& ui = fixture.engine().getService<ui::Ui>();
    const auto scene = std::make_shared<test::RecordingScene>("menu", log);
    fixture.engine().getService<core::SceneManager>().push(scene);
    const std::shared_ptr<ui::Gui> page = createLabel(ui);
    const std::shared_ptr<ui::Gui> bar = createLabel(ui);
    ui.mount(page, {.scene = scene});
    ui.mount(bar);
    fixture.frames(2);

    const int renders = scene->renders;
    const int interfaces = scene->uiRenders;
    const std::uint64_t pageDrawn = page->getRoot().getDrawnFrame();
    const std::uint64_t barDrawn = bar->getRoot().getDrawnFrame();
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(scene->renders, renders + 1);
    EXPECT_EQ(scene->uiRenders, interfaces + 1);
    EXPECT_GT(page->getRoot().getDrawnFrame(), pageDrawn);
    EXPECT_GT(bar->getRoot().getDrawnFrame(), barDrawn);
}

// A plugin that runs the scenes of an app itself takes the place of the scenes of the engine.
TEST_F(ViewsTest, DrawsTheGuisOfAnAppWithoutTheScenesOfTheEngine) {
    test::EngineFixture fixture(createPackage(R"({"remove": ["haylen.scenes"]})"), createApplication());
    ui::Ui& ui = fixture.engine().getService<ui::Ui>();
    const std::shared_ptr<ui::Gui> bar = createLabel(ui);
    ui.mount(bar);
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_GT(bar->getRoot().getDrawnFrame(), 0U);
}

} // namespace haylen::scenes
