#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LoadingView.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneLoad.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "support/DrawingScene.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordingEffect.hpp"
#include "ui/GuiHost.hpp"

namespace haylen::lua::ui {

// A menu scene with a GUI of its own, which tests cover with another scene through transitions.
class SceneGuiTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    SceneGuiTest() {
        menu = std::make_shared<test::DrawingScene>([](haylen::core::Engine&) {});
        getEngine().getService<haylen::core::SceneManager>().push(menu);
        frames();
        gui = getUi().createGui(haylen::core::Json::parse(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "play", "text": "Play"}]})"), haylen::ui::Placement::Screen);
        getUi().mount(gui, 0, menu);
        frames(2);
    }

    // A loading view that runs a function as it draws.
    class DrawingView final : public haylen::core::LoadingView {
      public:
        explicit DrawingView(std::function<void()> function) : draw(std::move(function)) {}

        void render(haylen::core::Engine&, const haylen::core::SceneLoad::Progress&) override {
            draw();
        }

      private:
        std::function<void()> draw;
    };

    // A scene whose load never ends. It stays in the engine until the fixture ends, so it writes into nothing of the test.
    class LoadingScene final : public haylen::core::Scene {
      public:
        void load(haylen::core::Engine&, haylen::core::SceneLoad& context) override {
            deferral.emplace(context.defer());
        }

      private:
        std::optional<haylen::core::SceneLoad::Deferral> deferral;
    };

    // Whether the GUIs painted into a pane of the UI this frame.
    [[nodiscard]] bool hasDrawn(haylen::ui::Panes::Id id) {
        const haylen::ui::Panes::Pane* pane = getUi().getBackend().findPane(id);
        return pane != nullptr && !pane->commands.empty();
    }

    void push(float switchProgress, float exitProgress) {
        effect = std::make_shared<test::RecordingEffect>(switchProgress, exitProgress);
        getEngine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([](haylen::core::Engine&) {}), {.transition = {.duration = 1.0F, .effect = effect}});
    }

    std::shared_ptr<test::DrawingScene> menu;
    std::shared_ptr<haylen::ui::Gui> gui;
    std::shared_ptr<test::RecordingEffect> effect;
};

TEST_F(SceneGuiTest, LeavesWithItsSceneThroughAnEffectThatShowsBothScenes) {
    ASSERT_TRUE(hasDrawn(haylen::ui::GuiHost::kGuisPane));

    // The menu leaves into the outgoing image with its GUI, and the image of the scene that arrives never shows the GUI of the menu.
    push(0.0F, 1.0F);
    frames(10);
    ASSERT_TRUE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kLeavingPane));
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kGuisPane));

    // The GUI takes no input while it leaves.
    clearEvents();
    click(*gui, "play");
    EXPECT_TRUE(getEventNames().empty());

    frames(60);
    ASSERT_FALSE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kLeavingPane));
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
    EXPECT_TRUE(getUi().isMounted(*gui));
}

// The controls that a leaving GUI draws after a carousel stay out of navigation like the rest of the GUI.
TEST_F(SceneGuiTest, KeepsEveryControlOfALeavingGuiOutOfNavigation) {
    const std::shared_ptr<haylen::ui::Gui> pages = getUi().createGui(haylen::core::Json::parse(R"({"kind": "column", "children": [{"kind": "carousel", "height": 100, "children": [{"kind": "label", "text": "Page"}]}, {"kind": "playArea", "id": "game", "height": 200}]})"), haylen::ui::Placement::Screen);
    getUi().mount(pages, 0, menu);
    frames(2);
    push(0.0F, 1.0F);
    frames(10);
    ASSERT_TRUE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kLeavingPane));
    EXPECT_EQ(getUi().getFocus().getTargetCount(), 0U);
}

TEST_F(SceneGuiTest, HidesTheGuiOfACoveredSceneUntilItShowsAgain) {
    push(0.5F, 0.5F);
    frames(70);
    ASSERT_FALSE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
    clearEvents();
    click(*gui, "play");
    EXPECT_TRUE(getEventNames().empty());

    // Popped through an effect that covers the screen, the menu shows its GUI in the image the effect reveals.
    getEngine().getService<haylen::core::SceneManager>().pop({.duration = 1.0F, .effect = effect});
    frames(40);
    ASSERT_TRUE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
    frames(30);
    click(*gui, "play");
    EXPECT_EQ(findLastEvent("click").id, "play");
}

// A scene under a transparent scene keeps rendering, so its GUI keeps showing and taking clicks, such as the buttons that pop the panel on top.
TEST_F(SceneGuiTest, KeepsTheGuiOfASceneUnderATransparentSceneClickable) {
    class Panel final : public haylen::core::Scene {
      public:
        [[nodiscard]] bool isTransparent() const override {
            return true;
        }
    };
    getEngine().getService<haylen::core::SceneManager>().push(std::make_shared<Panel>());
    frames(3);
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
    clearEvents();
    click(*gui, "play");
    EXPECT_EQ(findLastEvent("click").id, "play");
}

TEST_F(SceneGuiTest, GivesTheFocusBackOnceItsSceneShowsAgain) {
    gui->command(getUi().getContext(), "play", "focus", haylen::core::Json::object());
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "play"));
    getEngine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([](haylen::core::Engine&) {}));
    frames(3);
    EXPECT_EQ(getUi().getFocus().getOwner(), haylen::ui::FocusNavigator::Owner::None);
    getEngine().getService<haylen::core::SceneManager>().pop();
    frames(3);
    EXPECT_TRUE(isFocused(*gui, "play"));

    // A GUI that leaves through an effect that shows both scenes comes back the same way.
    push(0.0F, 1.0F);
    frames(70);
    getEngine().getService<haylen::core::SceneManager>().pop({.duration = 1.0F, .effect = effect});
    frames(70);
    EXPECT_TRUE(isFocused(*gui, "play"));

    // A focus that moved elsewhere while the GUI was away stays there.
    auto other = getUi().createGui(haylen::core::Json::parse(R"({"kind": "button", "id": "other", "text": "Other"})"), haylen::ui::Placement::Screen);
    getUi().mount(other);
    getEngine().getService<haylen::core::SceneManager>().push(std::make_shared<test::DrawingScene>([](haylen::core::Engine&) {}));
    frames(3);
    other->command(getUi().getContext(), "other", "focus", haylen::core::Json::object());
    frames(2);
    getEngine().getService<haylen::core::SceneManager>().pop();
    frames(3);
    EXPECT_TRUE(isFocused(*other, "other"));
}

// A GUI of no scene stays on the screen above a transition, out of the images of the scenes, and takes input again once the transition ends.
TEST_F(SceneGuiTest, DrawsAGuiWithoutASceneOnTheScreenAboveATransition) {
    auto hud = getUi().createGui(haylen::core::Json::parse(R"({"kind": "button", "id": "coins", "text": "Coins 12"})"), haylen::ui::Placement::Screen);
    getUi().mount(hud);
    push(0.0F, 1.0F);
    frames(10);
    ASSERT_TRUE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kAbovePane));
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kLeavingPane));

    // The effect of the test draws nothing, so whatever the swapchain draws is the GUI above it.
    int screenDraws = 0;
    for (const haylen::gpu::NullDevice::PassRecord& pass : getFixture().device().getGpu().getLastFrame().passes) {
        if (pass.swapchain) {
            screenDraws += pass.draws;
        }
    }
    EXPECT_GT(screenDraws, 0);

    clearEvents();
    click(*hud, "coins");
    EXPECT_TRUE(getEventNames().empty());

    frames(60);
    ASSERT_FALSE(getEngine().getService<haylen::core::SceneManager>().isTransitioning());
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kAbovePane));
    click(*hud, "coins");
    EXPECT_EQ(findLastEvent("click").id, "coins");
}

// A loading view over scenes that keep running draws after their GUIs, which keep their input, and before the GUIs of no scene.
TEST_F(SceneGuiTest, DrawsALoadingViewOverTheGuisOfTheScenesThatItCovers) {
    auto hud = getUi().createGui(haylen::core::Json::parse(R"({"kind": "column", "padding": 200, "children": [{"kind": "button", "id": "coins", "text": "Coins 12"}]})"), haylen::ui::Placement::Screen);
    getUi().mount(hud);
    frames(2);

    std::size_t painted = 0;
    // clang-format off
    const auto view = std::make_shared<DrawingView>([&] {
        const haylen::ui::Panes::Pane* pane = getUi().getBackend().findPane(haylen::ui::GuiHost::kGuisPane);
        painted = pane != nullptr && pane->drawn ? pane->last : 0;
    });
    // clang-format on
    getEngine().getService<haylen::core::SceneManager>().replace(std::make_shared<LoadingScene>(), {.loading = view});
    frames(5);
    ASSERT_TRUE(getEngine().getService<haylen::core::SceneManager>().isLoadingViewShown());

    const haylen::ui::Panes::Pane* pane = getUi().getBackend().findPane(haylen::ui::GuiHost::kGuisPane);
    ASSERT_NE(pane, nullptr);
    EXPECT_GT(painted, 0U);
    EXPECT_GT(pane->last, painted);

    clearEvents();
    click(*gui, "play");
    EXPECT_EQ(findLastEvent("click").id, "play");
    click(*hud, "coins");
    EXPECT_EQ(findLastEvent("click").id, "coins");
}

// A GUI lays out as it draws for the first time, so the frame it first draws in is not the complete frame that a splash screen hands over to.
TEST_F(SceneGuiTest, CompletesTheFrameAfterTheOneThatLaidOutANewGui) {
    auto titleGui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "title", "text": "Island"}]})");
    EXPECT_FALSE(getEngine().isFrameComplete());
    frames(1);
    EXPECT_TRUE(getEngine().isFrameComplete());
}

// Frames that render nothing, such as those of an app in the background, leave the answer of the last frame that rendered, so a splash screen never ends over a frame that nobody saw drawn complete.
TEST_F(SceneGuiTest, KeepsTheFrameIncompleteWhileTheAppRendersNothing) {
    auto titleGui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "title", "text": "Island"}]})");
    getEngine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    frames(3);
    EXPECT_FALSE(getEngine().isFrameComplete());

    getEngine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    frames(1);
    EXPECT_TRUE(getEngine().isFrameComplete());
}

TEST_F(SceneGuiTest, BindsAGuiToTheSceneThatOwnsItInLua) {
    // clang-format off
    getFixture().runLua(R"(
        local scene = require('haylen.scene')
        local ui = require('haylen.ui')
        local Menu = {}
        function Menu:enter() self.gui = ui.mount(ui.button{id = 'start', text = 'Start'}, {owner = self}) end
        menuScene = setmetatable({}, {__index = Menu})
        scene.push(menuScene)
    )");
    // clang-format on
    frames(3);
    EXPECT_TRUE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
    getFixture().runLua("require('haylen.scene').push({})");
    frames(3);
    EXPECT_EQ(getFixture().lua("return tostring(menuScene.gui.mounted)"), "true");
    EXPECT_FALSE(hasDrawn(haylen::ui::GuiHost::kGuisPane));
}

} // namespace haylen::lua::ui
