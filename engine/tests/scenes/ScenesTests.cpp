#include <gtest/gtest.h>

#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "CurtainPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/scenes/Direction.hpp"
#include "haylen/scenes/EffectFactoryProvider.hpp"
#include "haylen/scenes/EffectsClient.hpp"
#include "haylen/scenes/Outcome.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/SceneObject.hpp"
#include "haylen/scenes/SceneProvider.hpp"
#include "haylen/scenes/SceneTypeProvider.hpp"
#include "haylen/scenes/SceneTypesClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/State.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/scenes/TransitionObject.hpp"
#include "haylen/scenes/TransitionProvider.hpp"
#include "haylen/scenes/ViewsClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/RecordingEffect.hpp"
#include "support/RecordingScene.hpp"

namespace haylen::scenes {

// The scenes that plugins of every language put on the stack through `haylen.scenes.Scenes`, of the types they add through `haylen.scenes.SceneTypes`: a scene hears every hook of its life with its handle, owns what its owner holds until it unloads, and a change reports how it ended once and refuses what it cannot play.
class ScenesTest : public ::testing::Test {
  protected:
    // A type of scene that writes the hooks of its scenes in the journal, by the order of the handles, fails the loads that `failing` asks for, keeps those open that `continuing` asks for and answers the mode and whether its scenes are transparent.
    class Journal final : public SceneTypeProvider {
      public:
        [[nodiscard]] bool load(HaylenHandle scene, const core::Variant& parameters) override {
            entries.push_back(std::format("{} load {}", scene, parameters.isNil() ? 0.0 : parameters.getNumber()));
            if (failing) {
                throw std::runtime_error("The journal of the test has no page to load.");
            }

            return continuing;
        }
        void enter(HaylenHandle scene, const core::Variant& parameters) override {
            entries.push_back(std::format("{} enter {}", scene, parameters.isNil() ? 0.0 : parameters.getNumber()));
        }
        void enterTransitionFinished(HaylenHandle scene) override {
            entries.push_back(std::format("{} enterTransitionFinished", scene));
        }
        void exitTransitionStarted(HaylenHandle scene) override {
            entries.push_back(std::format("{} exitTransitionStarted", scene));
        }
        void exit(HaylenHandle scene) override {
            entries.push_back(std::format("{} exit", scene));
        }
        void unload(HaylenHandle scene) override {
            entries.push_back(std::format("{} unload", scene));
        }
        void covered(HaylenHandle scene) override {
            entries.push_back(std::format("{} covered", scene));
        }
        void uncovered(HaylenHandle scene) override {
            entries.push_back(std::format("{} uncovered", scene));
        }
        void paused(HaylenHandle scene) override {
            entries.push_back(std::format("{} paused", scene));
        }
        void unpaused(HaylenHandle scene) override {
            entries.push_back(std::format("{} unpaused", scene));
        }
        void fixedUpdate(HaylenHandle, float) override {
            ++steps;
        }
        void update(HaylenHandle, float) override {
            ++updates;
        }
        void lateUpdate(HaylenHandle, float) override {
            ++lateUpdates;
        }
        void render(HaylenHandle) override {
            ++renders;
        }
        void ui(HaylenHandle) override {
            ++interfaces;
        }
        [[nodiscard]] bool isTransparent(HaylenHandle) override {
            return transparent;
        }
        [[nodiscard]] core::ProcessMode getProcessMode(HaylenHandle) override {
            return mode;
        }

        std::vector<std::string> entries;
        bool failing = false;
        bool continuing = false;
        bool transparent = false;
        core::ProcessMode mode = core::ProcessMode::Inherit;
        int steps = 0;
        int updates = 0;
        int lateUpdates = 0;
        int renders = 0;
        int interfaces = 0;
    };

    // A scene of another implementation, which the service of the engine refuses and releases.
    class Foreign final : public SceneProvider {
      public:
        void release() noexcept override {
            ++releases;
        }

        int releases = 0;
    };

    // A transition of a plugin that covers the screen at a progress that no change reaches.
    class Endless final : public TransitionProvider {
      public:
        [[nodiscard]] TransitionClient::Needs getNeeds() override {
            return {.switchProgress = 2.0F, .exitProgress = 1.0F};
        }
        [[nodiscard]] float ease(float progress) override {
            return progress;
        }
        void render(const TransitionClient::Frames&) override {}
        void release() noexcept override {
            ++releases;
        }

        int releases = 0;
    };

    // A factory of an effect of a plugin, which lends the same recording effect for every change and keeps the directions it was asked for.
    class Factory final : public EffectFactoryProvider {
      public:
        explicit Factory(core::Engine& engineOfEffect) noexcept : engine(engineOfEffect) {}

        TransitionClient make(const ScenesClient::EffectOptions& options) override {
            directions.push_back(options.direction);
            return TransitionObject::lend(engine, effect, {});
        }

        std::shared_ptr<test::RecordingEffect> effect = std::make_shared<test::RecordingEffect>(0.5F, 1.0F);
        std::vector<Direction> directions;

      private:
        core::Engine& engine;
    };

    // Counts the releases of the callbacks that hold it.
    class Witness final {
      public:
        explicit Witness(int& counter) noexcept : releases(counter) {}
        Witness(const Witness&) = delete;
        Witness& operator=(const Witness&) = delete;
        ~Witness() {
            ++releases;
        }

      private:
        int& releases;
    };

    void SetUp() override {
        engine = &fixture.engine();
        scenes = ScenesClient(engine->findObject(core::Names::intern(ScenesClient::kName)));
        types = SceneTypesClient(engine->findObject(core::Names::intern(SceneTypesClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
        type = types.add("test.Journal", journal.getClient(), owner);
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    [[nodiscard]] static ScenesClient::Change change() {
        return {.parameters = core::Variant(), .transition = "", .seconds = 0.0F, .ease = "", .custom = {}, .inputDuringChange = false, .motionReduction = core::MotionReduction::Keep, .owner = 0, .ended = {}, .next = nullptr};
    }

    [[nodiscard]] ScenesClient::Change recorded() {
        ScenesClient::Change options = change();
        options.ended = record();
        return options;
    }

    [[nodiscard]] HaylenCallback record() {
        auto witness = std::make_shared<Witness>(releases);
        return core::ContractCallback::make<ScenesClient::Ended>([this, witness](const ScenesClient::Ended& ended) { endings.push_back(std::format("{} {}", core::EnumNames<Outcome>::name(ended.outcome), ended.message)); });
    }

    // A loading that chains no view and unloads nothing before the load.
    [[nodiscard]] static ScenesClient::Loading quickLoading() {
        return {.view = {}, .delay = 0.0F, .minTime = 0.0F, .fadeOut = 0.0F, .unloadBeforeLoad = false, .next = nullptr};
    }

    // Returns what the service tells about a scene of a type of a plugin, with the texts of its own.
    struct Told {
        State state = State::Created;
        std::string name;
        float progress = 0.0F;
        std::string message;
        bool takingInput = false;
    };
    [[nodiscard]] Told tell(HaylenHandle scene) const {
        const SceneClient lent = scenes.lendScene(scene);
        const ScenesClient::Description description = scenes.describe(lent);
        Told told{.state = description.state, .name = std::string(description.name), .progress = description.progress, .message = std::string(description.message), .takingInput = description.takingInput};
        lent.release();
        return told;
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // The journals and the records outlive the engine, whose stop still calls the scenes that the stack holds.
    Journal journal;
    Journal menus;
    std::vector<std::string> endings;
    int releases = 0;

    // The app redraws on change, so a change that plays asks for its frames, and a change that did not would not end.
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Scenes", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}, nullptr, {.appPlugins = {{.id = "c-curtains", .entry = &haylen_plugin_c_curtains}}}};
    core::Engine* engine = nullptr;
    ScenesClient scenes;
    SceneTypesClient types;
    core::LifetimesClient lifetimes;
    HaylenOwner owner = 0;
    HaylenHandle type = 0;
};

TEST_F(ScenesTest, RunsTheHooksOfASceneThroughItsLife) {
    ASSERT_TRUE(scenes.isPresent());
    ScenesClient::Change options = recorded();
    options.parameters = core::Variant::fromNumber(7.0);
    const HaylenHandle first = scenes.push("test.Journal", options);
    fixture.frames(2);
    EXPECT_EQ(scenes.getDepth(), 1U);
    EXPECT_EQ(journal.entries, (std::vector<std::string>{std::format("{} load 7", first), std::format("{} enter 7", first), std::format("{} enterTransitionFinished", first)}));
    EXPECT_GT(journal.updates, 0);
    EXPECT_GT(journal.lateUpdates, 0);
    EXPECT_GT(journal.renders, 0);
    EXPECT_GT(journal.interfaces, 0);

    const HaylenOwner firstOwner = scenes.getOwner(first);
    EXPECT_FALSE(lifetimes.isEnded(firstOwner));
    const HaylenHandle second = scenes.push("test.Journal", recorded());
    fixture.frames(1);
    const HaylenOwner secondOwner = scenes.getOwner(second);
    scenes.pop(recorded());
    fixture.frames(2);

    // clang-format off
    const std::vector<std::string> expected{
        std::format("{} load 7", first), std::format("{} enter 7", first), std::format("{} enterTransitionFinished", first),
        std::format("{} load 0", second), std::format("{} exitTransitionStarted", first), std::format("{} covered", first), std::format("{} enter 0", second), std::format("{} enterTransitionFinished", second),
        std::format("{} exitTransitionStarted", second), std::format("{} exit", second), std::format("{} unload", second), std::format("{} uncovered", first), std::format("{} enterTransitionFinished", first),
    };
    // clang-format on
    EXPECT_EQ(journal.entries, expected);
    EXPECT_EQ(endings, (std::vector<std::string>{"completed ", "completed ", "completed "}));
    EXPECT_EQ(releases, 3);
    EXPECT_TRUE(lifetimes.isEnded(secondOwner));
    EXPECT_FALSE(lifetimes.isEnded(firstOwner));
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.getOwner(second)); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(scenes.getDepth(), 1U);
}

// A scene that the caller kept and puts on the stack again owns what it registers until it unloads again.
TEST_F(ScenesTest, GivesASceneThatLoadsAgainANewOwner) {
    const HaylenHandle scene = scenes.push("test.Journal", change());
    fixture.frames(1);
    const HaylenOwner first = scenes.getOwner(scene);
    const SceneClient kept = scenes.getScene(0);
    scenes.pop(change());
    fixture.frames(1);
    EXPECT_TRUE(lifetimes.isEnded(first));
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.getOwner(scene)); }), HAYLEN_RESULT_STALE);

    scenes.pushScene(kept, change());
    fixture.frames(1);
    ASSERT_EQ(scenes.getDepth(), 1U);
    EXPECT_FALSE(lifetimes.isEnded(scenes.getOwner(scene)));
}

// A load that fails ends its change with the sentence of its error, which also reaches the error screen, and the scene still unloads.
TEST_F(ScenesTest, ReportsALoadThatFails) {
    journal.failing = true;
    const HaylenHandle scene = scenes.push("test.Journal", recorded());
    fixture.frames(2);
    EXPECT_EQ(journal.entries, (std::vector<std::string>{std::format("{} load 0", scene), std::format("{} unload", scene)}));
    ASSERT_EQ(endings.size(), 1U);
    EXPECT_NE(endings.front().find("failed "), std::string::npos);
    EXPECT_NE(endings.front().find("The journal of the test has no page to load."), std::string::npos);
    EXPECT_NE(engine->getError(), nullptr);
    EXPECT_EQ(scenes.getDepth(), 0U);
}

// A scene of a plugin that loads over frames keeps its load open until its handle ends it, tells how far it is, and enters from a preload or fails with the sentence of the plugin.
TEST_F(ScenesTest, EndsALoadThatGoesOnThroughTheHandleOfItsScene) {
    journal.continuing = true;
    const SceneClient made = scenes.makeScene("test.Journal");
    const HaylenHandle scene = scenes.describe(made).scene;
    EXPECT_EQ(tell(scene).state, State::Created);
    EXPECT_EQ(resultOf([&] { scenes.completeLoad(scene); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { scenes.setLoadProgress(scene, 0.5F, ""); }), HAYLEN_RESULT_INVALID);

    scenes.preload(made, recorded());
    fixture.frames(3);
    scenes.setLoadProgress(scene, 0.5F, "Turning the pages");
    EXPECT_EQ(resultOf([&] { scenes.setLoadProgress(scene, 2.0F, ""); }), HAYLEN_RESULT_INVALID);
    const Told loading = tell(scene);
    EXPECT_EQ(loading.state, State::Loading);
    EXPECT_EQ(loading.name, "test.Journal");
    EXPECT_EQ(loading.progress, 0.5F);
    EXPECT_EQ(loading.message, "Turning the pages");
    EXPECT_FALSE(loading.takingInput);
    EXPECT_TRUE(endings.empty());

    scenes.completeLoad(scene);
    engine->requestRedraw();
    fixture.frames(1);
    EXPECT_EQ(endings, std::vector<std::string>{"completed "});
    EXPECT_EQ(tell(scene).state, State::Loaded);
    EXPECT_EQ(resultOf([&] { scenes.completeLoad(scene); }), HAYLEN_RESULT_INVALID);
    scenes.pushScene(scenes.lendScene(scene), change());
    fixture.frames(1);
    EXPECT_EQ(tell(scene).state, State::Active);
    EXPECT_TRUE(tell(scene).takingInput);

    endings.clear();
    const HaylenHandle torn = scenes.push("test.Journal", recorded());
    fixture.frames(1);
    scenes.failLoad(torn, "The page is torn.");
    fixture.frames(2);
    EXPECT_EQ(endings, std::vector<std::string>{"failed The page is torn."});
    EXPECT_EQ(journal.entries.back(), std::format("{} unload", torn));
    EXPECT_EQ(scenes.getDepth(), 1U);
}

// A menu of a plugin that runs in the pause and lets the scene below it show draws over that scene, which hears that the pause stops it.
TEST_F(ScenesTest, AsksASceneWhenItRunsAndWhatShowsBelowIt) {
    menus.transparent = true;
    menus.mode = core::ProcessMode::WhenPaused;
    types.add("test.Menu", menus.getClient(), owner);
    const HaylenHandle level = scenes.push("test.Journal", change());
    fixture.frames(1);
    engine->setPaused(true);
    fixture.frames(1);
    EXPECT_EQ(journal.entries.back(), std::format("{} paused", level));

    const HaylenHandle menu = scenes.push("test.Menu", change());
    fixture.frames(1);
    const int updates = journal.updates;
    const int renders = journal.renders;
    engine->requestRedraw();
    fixture.frames(1);
    EXPECT_GT(menus.updates, 0);
    EXPECT_GT(menus.renders, 0);
    EXPECT_EQ(journal.updates, updates);
    EXPECT_GT(journal.renders, renders);

    engine->setPaused(false);
    fixture.frames(1);
    EXPECT_EQ(menus.entries.back(), std::format("{} paused", menu));
}

// The theater of C opens a show that loads over frames behind its own curtain, which draws the images of the scenes and cuts what lies over them at its hem, with a poster of its own that hears the progress, and the engine lets go of the curtain and the poster once the change ended.
TEST_F(ScenesTest, PlaysTheTransitionAndTheLoadingViewOfAPlugin) {
    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);
    const HaylenObject object = engine->findObject(core::Names::intern(TEST_CURTAINS_SERVICE));
    ASSERT_NE(object.table, nullptr);
    const auto& curtains = *static_cast<const TestCurtainsTable*>(object.table);
    ASSERT_EQ(curtains.open(object.self, 0.4F, nullptr), HAYLEN_RESULT_OK);
    fixture.frames(5, 0.1);
    const TestCurtainsRecord& record = *curtains.tell(object.self);
    const Told loading = tell(record.show);
    EXPECT_EQ(loading.state, State::Loading);
    EXPECT_GT(loading.progress, 0.0F);
    EXPECT_EQ(loading.message, "Lighting the lamps");
    EXPECT_TRUE(scenes.isTransitioning());
    EXPECT_EQ(record.held, 2U);
    EXPECT_EQ(record.finished, 0U);

    std::uint32_t cut = 0;
    std::uint32_t hidden = 0;
    const core::SceneManager& manager = engine->getService<core::SceneManager>();
    for (int frame = 0; frame < 24; ++frame) {
        fixture.frames(1, 0.05);
        for (const core::SceneView& view : manager.getViews()) {
            const std::optional<core::TransitionEffect::Placement> placement = manager.getPlacement(view);
            cut += placement && placement->shown.y > 0.0F && placement->shown.y < 1.0F ? 1U : 0U;
            hidden += placement ? 0U : 1U;
        }
    }

    EXPECT_GT(cut, 0U);
    EXPECT_GT(hidden, 0U);
    EXPECT_EQ(engine->getError(), nullptr);
    EXPECT_EQ(tell(record.show).state, State::Active);
    EXPECT_FALSE(scenes.isTransitioning());
    EXPECT_EQ(record.finished, 1U);
    EXPECT_GT(record.leaving, 0U);
    EXPECT_GT(record.coming, 0U);
    EXPECT_GT(record.posters, 0U);
    EXPECT_EQ(record.progress, static_cast<float>(TEST_CURTAINS_STEPS - 1) / static_cast<float>(TEST_CURTAINS_STEPS));
    EXPECT_EQ(record.held, 0U);
}

// A transition plays on real time with the effect and the curve of its name, and asks for the frames of an app that redraws on change until it ends.
TEST_F(ScenesTest, PlaysATransitionByTheNameOfItsEffect) {
    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);

    ScenesClient::Change options = recorded();
    options.transition = "fade";
    options.seconds = 0.5F;
    options.ease = "quadOut";
    static_cast<void>(scenes.replace("test.Journal", options));
    fixture.frames(1, 0.1);
    EXPECT_TRUE(scenes.isTransitioning());
    fixture.frames(8, 0.1);
    EXPECT_FALSE(scenes.isTransitioning());
    EXPECT_EQ(endings, std::vector<std::string>{"completed "});
    EXPECT_EQ(scenes.getDepth(), 1U);
}

// A change of scenes goes on in frames that nobody sees, such as those of a dedicated server.
TEST_F(ScenesTest, PlaysATransitionInFramesThatDrawNothing) {
    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);
    fixture.device().setTakingFrames(false);

    ScenesClient::Change options = recorded();
    options.transition = "fade";
    options.seconds = 0.5F;
    static_cast<void>(scenes.replace("test.Journal", options));
    fixture.frames(9, 0.1);
    EXPECT_FALSE(fixture.engine().isDrawing());
    EXPECT_FALSE(scenes.isTransitioning());
    EXPECT_EQ(endings, std::vector<std::string>{"completed "});
}

TEST_F(ScenesTest, RefusesWhatItCannotPlay) {
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.push("test.Missing", recorded())); }), HAYLEN_RESULT_NOT_FOUND);

    ScenesClient::Change options = recorded();
    options.seconds = -1.0F;
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.push("test.Journal", options)); }), HAYLEN_RESULT_INVALID);

    options = recorded();
    options.seconds = 0.5F;
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.push("test.Journal", options)); }), HAYLEN_RESULT_INVALID);

    options = recorded();
    options.transition = "wobble";
    options.seconds = 0.5F;
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.push("test.Journal", options)); }), HAYLEN_RESULT_NOT_FOUND);

    options = recorded();
    options.transition = "fade";
    options.seconds = 0.5F;
    options.ease = "wobble";
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.replace("test.Journal", options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(releases, 5);
    EXPECT_TRUE(endings.empty());
    EXPECT_EQ(scenes.getDepth(), 0U);
}

// The scenes, the custom transitions and the loading views that the engine lends play on the stack as they are, so the scripts reach the scenes through the contract alone.
TEST_F(ScenesTest, PlaysTheScenesThatTheEngineLends) {
    std::vector<std::string> log;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    auto level = std::make_shared<test::RecordingScene>("level", log);
    scenes.pushScene(SceneObject::lend(menu), recorded());
    fixture.frames(2);
    ASSERT_EQ(scenes.getDepth(), 1U);
    const SceneClient bottom = scenes.getScene(0);
    const SceneObject* lent = SceneObject::find(bottom);
    ASSERT_NE(lent, nullptr);
    EXPECT_EQ(lent->getScene(), menu);
    bottom.release();
    EXPECT_FALSE(scenes.getScene(1).isPresent());

    scenes.preload(SceneObject::lend(level), recorded());
    fixture.frames(1);
    const std::unique_ptr<SceneObject> asked = SceneObject::make(level);
    EXPECT_TRUE(scenes.isPreloaded(asked->getClient()));

    auto effect = std::make_shared<test::RecordingEffect>(0.5F, 1.0F);
    ScenesClient::Change options = recorded();
    options.seconds = 0.5F;
    options.custom = TransitionObject::lend(*engine, effect, {});
    const HaylenScenesScenesLoading loading = ScenesClient::Loading::toC(quickLoading());
    options.next = &loading.header;
    scenes.replaceScene(SceneObject::lend(level), options);
    fixture.frames(8, 0.1);
    EXPECT_FALSE(effect->progresses.empty());
    EXPECT_FALSE(scenes.isPreloaded(asked->getClient()));
    EXPECT_EQ(scenes.getDepth(), 1U);

    scenes.popTo(0, recorded());
    fixture.frames(2);
    EXPECT_EQ(scenes.getDepth(), 0U);
    EXPECT_EQ(endings, (std::vector<std::string>{"completed ", "completed ", "completed ", "completed "}));
    EXPECT_EQ(releases, 4);
}

// The service of the engine refuses the scenes of other implementations, which it cannot run, and a transition that no change can play, and releases those of a change with its callback, while a question about a scene leaves it with the caller.
TEST_F(ScenesTest, RefusesTheObjectsThatItCannotPlay) {
    std::vector<std::string> log;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    Foreign foreign;
    Endless endless;
    EXPECT_EQ(resultOf([&] { scenes.pushScene(foreign.getClient(), recorded()); }), HAYLEN_RESULT_UNSUPPORTED);

    ScenesClient::Change options = recorded();
    options.seconds = 0.5F;
    options.custom = endless.getClient();
    EXPECT_EQ(resultOf([&] { scenes.pushScene(SceneObject::lend(menu), options); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.isPreloaded(foreign.getClient())); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(resultOf([&] { scenes.cancelPreload(SceneObject::make(menu)->getClient()); }), HAYLEN_RESULT_INVALID);

    options = recorded();
    options.transition = "fade";
    options.custom = TransitionObject::lend(*engine, std::make_shared<test::RecordingEffect>(0.5F, 1.0F), {});
    EXPECT_EQ(resultOf([&] { scenes.pushScene(SceneObject::lend(menu), options); }), HAYLEN_RESULT_INVALID);

    EXPECT_EQ(foreign.releases, 1);
    EXPECT_EQ(endless.releases, 1);
    EXPECT_EQ(releases, 3);
    EXPECT_TRUE(endings.empty());
    EXPECT_TRUE(log.empty());
    EXPECT_EQ(scenes.getDepth(), 0U);
}

// A plugin names an effect in `haylen.scenes.Effects`, which a change asks for by its name and `makeEffect` makes with the options of the change, until the plugin removes it.
TEST_F(ScenesTest, AddsTheEffectsOfPluginsByName) {
    Factory factory(*engine);
    const EffectsClient effects(engine->findObject(core::Names::intern(EffectsClient::kName)));
    const HaylenHandle added = effects.add("test.band", factory.getClient(), owner);
    EXPECT_EQ(resultOf([&] { effects.add("test.band", factory.getClient(), test::Owners::make(*engine)); }), HAYLEN_RESULT_INVALID);

    const TransitionClient made = scenes.makeEffect("test.band", {.direction = Direction::UpRight, .color = math::Color::white(), .next = nullptr});
    const TransitionObject* lent = TransitionObject::find(made);
    ASSERT_NE(lent, nullptr);
    EXPECT_EQ(lent->getEffect(), factory.effect);

    // A plugin that plays its own changes draws the effect of the engine with images of its own.
    const auto targets = engine->getClient<graphics::RenderTargetsClient>();
    const HaylenHandle image = targets.create(owner, {.width = 8, .height = 4});
    EXPECT_EQ(made.getNeeds().switchProgress, 0.5F);
    made.render({.outgoing = image, .incoming = 0, .progress = made.ease(0.25F), .next = nullptr});
    EXPECT_EQ(factory.effect->progresses, std::vector<float>{0.25F});
    EXPECT_EQ(factory.effect->last.outgoing.getWidth(), 8);
    EXPECT_FALSE(factory.effect->last.incoming.isValid());
    factory.effect->progresses.clear();
    factory.effect->last = {};
    made.release();
    EXPECT_EQ(factory.directions, std::vector<Direction>{Direction::UpRight});

    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);
    ScenesClient::Change options = recorded();
    options.transition = "test.band";
    options.seconds = 0.3F;
    static_cast<void>(scenes.replace("test.Journal", options));
    fixture.frames(6, 0.1);
    EXPECT_FALSE(factory.effect->progresses.empty());
    EXPECT_EQ(endings, std::vector<std::string>{"completed "});

    effects.remove(added);
    EXPECT_FALSE(scenes.makeEffect("test.band", {.direction = Direction::Left, .color = math::Color::black(), .next = nullptr}).isPresent());
    EXPECT_EQ(resultOf([&] { effects.remove(added); }), HAYLEN_RESULT_STALE);
}

// A type needs a name of its plugin that no other type holds, and goes with its owner or its removal, while the scenes of the type keep their hooks.
TEST_F(ScenesTest, AddsAndRemovesTypesOfScenes) {
    EXPECT_EQ(resultOf([&] { types.add("Journal", journal.getClient(), owner); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { types.add("test.Journal", journal.getClient(), owner); }), HAYLEN_RESULT_INVALID);

    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);
    types.remove(type);
    EXPECT_EQ(resultOf([&] { types.remove(type); }), HAYLEN_RESULT_STALE);
    const HaylenHandle other = types.add("test.Other", journal.getClient(), owner);
    EXPECT_NE(other, type);
    EXPECT_EQ(resultOf([&] { types.remove(type); }), HAYLEN_RESULT_STALE);
    types.remove(other);
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.push("test.Journal", change())); }), HAYLEN_RESULT_NOT_FOUND);
    const int updates = journal.updates;
    fixture.frames(1);
    EXPECT_GT(journal.updates, updates);

    const HaylenOwner typeOwner = lifetimes.create({.parent = 0, .next = nullptr});
    types.add("test.Journal", journal.getClient(), typeOwner);
    lifetimes.end(typeOwner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.push("test.Journal", change())); }), HAYLEN_RESULT_NOT_FOUND);
}

// The frame reads its views through `haylen.scenes.Views`: one view of the current scenes on the screen, and during a transition the views that its effect draws, the last one being the view of the effect.
TEST_F(ScenesTest, HandsTheFrameTheViewsOfItsScenes) {
    const ViewsClient views(engine->findObject(core::Names::intern(ViewsClient::kName)));
    ASSERT_TRUE(views.isPresent());
    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);
    ASSERT_EQ(views.getCount(), 1U);
    const ViewsClient::View only = views.beginView(0);
    views.endView(0);
    EXPECT_TRUE(only.current);
    EXPECT_FALSE(only.effect);
    EXPECT_EQ(resultOf([&] { static_cast<void>(views.beginView(1)); }), HAYLEN_RESULT_INVALID);

    ScenesClient::Change options = change();
    options.transition = "fade";
    options.seconds = 0.5F;
    static_cast<void>(scenes.replace("test.Journal", options));
    fixture.frames(1, 0.1);
    const std::uint32_t count = views.getCount();
    ASSERT_GT(count, 1U);
    const ViewsClient::View last = views.beginView(count - 1);
    views.endView(count - 1);
    EXPECT_TRUE(last.effect);
    fixture.frames(8, 0.1);
    EXPECT_EQ(views.getCount(), 1U);
}

} // namespace haylen::scenes
