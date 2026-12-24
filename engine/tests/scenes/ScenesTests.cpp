#include <gtest/gtest.h>

#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/scenes/Direction.hpp"
#include "haylen/scenes/EffectFactoryProvider.hpp"
#include "haylen/scenes/EffectsClient.hpp"
#include "haylen/scenes/LoadingViewProvider.hpp"
#include "haylen/scenes/Outcome.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/SceneObject.hpp"
#include "haylen/scenes/SceneProvider.hpp"
#include "haylen/scenes/SceneTypeProvider.hpp"
#include "haylen/scenes/SceneTypesClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/scenes/TransitionObject.hpp"
#include "haylen/scenes/TransitionProvider.hpp"
#include "haylen/scenes/ViewsClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingEffect.hpp"
#include "support/RecordingScene.hpp"

namespace haylen::scenes {

// The scenes that plugins of every language put on the stack through `haylen.scenes.Scenes`, of the types they add through `haylen.scenes.SceneTypes`: a scene hears every hook of its life with its handle, owns what its owner holds until it unloads, and a change reports how it ended once and refuses what it cannot play.
class ScenesTest : public ::testing::Test {
  protected:
    // A type of scene that writes the hooks of its scenes in the journal, by the order of the handles, and fails the loads that `failing` asks for.
    class Journal final : public SceneTypeProvider {
      public:
        void load(HaylenHandle scene, const core::Variant& parameters) override {
            entries.push_back(std::format("{} load {}", scene, parameters.isNil() ? 0.0 : parameters.getNumber()));
            if (failing) {
                throw std::runtime_error("The journal of the test has no page to load.");
            }
        }
        void enter(HaylenHandle scene, const core::Variant& parameters) override {
            entries.push_back(std::format("{} enter {}", scene, parameters.isNil() ? 0.0 : parameters.getNumber()));
        }
        void exit(HaylenHandle scene) override {
            entries.push_back(std::format("{} exit", scene));
        }
        void unload(HaylenHandle scene) override {
            entries.push_back(std::format("{} unload", scene));
        }
        void pause(HaylenHandle scene) override {
            entries.push_back(std::format("{} pause", scene));
        }
        void resume(HaylenHandle scene) override {
            entries.push_back(std::format("{} resume", scene));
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

        std::vector<std::string> entries;
        bool failing = false;
        int steps = 0;
        int updates = 0;
        int lateUpdates = 0;
        int renders = 0;
        int interfaces = 0;
    };

    // A scene, a transition and a loading view of another implementation, which the service of the engine refuses and releases.
    class Foreign final : public SceneProvider, public TransitionProvider, public LoadingViewProvider {
      public:
        void release() noexcept override {
            ++releases;
        }

        int releases = 0;
    };

    // A factory of an effect of a plugin, which lends the same recording effect for every change and keeps the directions it was asked for.
    class Factory final : public EffectFactoryProvider {
      public:
        TransitionClient make(const ScenesClient::EffectOptions& options) override {
            directions.push_back(options.direction);
            return TransitionObject::lend(effect, {});
        }

        std::shared_ptr<test::RecordingEffect> effect = std::make_shared<test::RecordingEffect>(0.5F, 1.0F);
        std::vector<Direction> directions;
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
        return {.parameters = core::Variant(), .transition = "", .seconds = 0.0F, .easing = "", .custom = {}, .inputDuringChange = false, .motionReduction = core::MotionReduction::Keep, .owner = 0, .ended = {}, .next = nullptr};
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
        return {.view = {}, .delay = 0.0F, .minimumTime = 0.0F, .fadeOut = 0.0F, .unloadBeforeLoad = false, .next = nullptr};
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // The journal and the records outlive the engine, whose stop still calls the scenes that the stack holds.
    Journal journal;
    std::vector<std::string> endings;
    int releases = 0;

    // The app redraws on change, so a change that plays asks for its frames, and a change that did not would not end.
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Scenes", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}};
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
    EXPECT_EQ(journal.entries, (std::vector<std::string>{std::format("{} load 7", first), std::format("{} enter 7", first)}));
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

    const std::vector<std::string> expected{std::format("{} load 7", first), std::format("{} enter 7", first), std::format("{} load 0", second), std::format("{} pause", first), std::format("{} enter 0", second), std::format("{} exit", second), std::format("{} unload", second), std::format("{} resume", first)};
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

// A transition plays on real time with the effect and the curve of its name, and asks for the frames of an app that redraws on change until it ends.
TEST_F(ScenesTest, PlaysATransitionByTheNameOfItsEffect) {
    static_cast<void>(scenes.push("test.Journal", change()));
    fixture.frames(1);

    ScenesClient::Change options = recorded();
    options.transition = "fade";
    options.seconds = 0.5F;
    options.easing = "quadOut";
    static_cast<void>(scenes.replace("test.Journal", options));
    fixture.frames(1, 0.1);
    EXPECT_TRUE(scenes.isTransitioning());
    fixture.frames(6, 0.1);
    EXPECT_FALSE(scenes.isTransitioning());
    EXPECT_EQ(endings, std::vector<std::string>{"completed "});
    EXPECT_EQ(scenes.getDepth(), 1U);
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
    options.easing = "wobble";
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
    options.custom = TransitionObject::lend(effect, {});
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

// The service of the engine refuses the scenes, transitions and views of other implementations, which it cannot run, and releases those of a change with its callback, while a question about a scene leaves it with the caller.
TEST_F(ScenesTest, RefusesTheObjectsOfOtherImplementations) {
    std::vector<std::string> log;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    Foreign foreign;
    EXPECT_EQ(resultOf([&] { scenes.pushScene(foreign.SceneProvider::getClient(), recorded()); }), HAYLEN_RESULT_UNSUPPORTED);

    ScenesClient::Change options = recorded();
    options.custom = foreign.TransitionProvider::getClient();
    EXPECT_EQ(resultOf([&] { scenes.pushScene(SceneObject::lend(menu), options); }), HAYLEN_RESULT_UNSUPPORTED);

    ScenesClient::Loading viewed = quickLoading();
    viewed.view = foreign.LoadingViewProvider::getClient();
    const HaylenScenesScenesLoading loading = ScenesClient::Loading::toC(viewed);
    options = recorded();
    options.next = &loading.header;
    EXPECT_EQ(resultOf([&] { scenes.replaceScene(SceneObject::lend(menu), options); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(resultOf([&] { static_cast<void>(scenes.isPreloaded(foreign.SceneProvider::getClient())); }), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(resultOf([&] { scenes.cancelPreload(SceneObject::make(menu)->getClient()); }), HAYLEN_RESULT_INVALID);

    options = recorded();
    options.transition = "fade";
    options.custom = TransitionObject::lend(std::make_shared<test::RecordingEffect>(0.5F, 1.0F), {});
    EXPECT_EQ(resultOf([&] { scenes.pushScene(SceneObject::lend(menu), options); }), HAYLEN_RESULT_INVALID);

    EXPECT_EQ(foreign.releases, 3);
    EXPECT_EQ(releases, 4);
    EXPECT_TRUE(endings.empty());
    EXPECT_TRUE(log.empty());
    EXPECT_EQ(scenes.getDepth(), 0U);
}

// A plugin names an effect in `haylen.scenes.Effects`, which a change asks for by its name and `makeEffect` makes with the options of the change, until the plugin removes it.
TEST_F(ScenesTest, AddsTheEffectsOfPluginsByName) {
    Factory factory;
    const EffectsClient effects(engine->findObject(core::Names::intern(EffectsClient::kName)));
    const HaylenHandle added = effects.add("test.band", factory.getClient(), owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(effects.add("test.band", factory.getClient(), 0)); }), HAYLEN_RESULT_INVALID);

    const TransitionClient made = scenes.makeEffect("test.band", {.direction = Direction::UpRight, .color = math::Color::white(), .next = nullptr});
    const TransitionObject* lent = TransitionObject::find(made);
    ASSERT_NE(lent, nullptr);
    EXPECT_EQ(lent->getEffect(), factory.effect);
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
    EXPECT_EQ(resultOf([&] { static_cast<void>(types.add("Journal", journal.getClient(), owner)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(types.add("test.Journal", journal.getClient(), owner)); }), HAYLEN_RESULT_INVALID);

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
    static_cast<void>(types.add("test.Journal", journal.getClient(), typeOwner));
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
    fixture.frames(6, 0.1);
    EXPECT_EQ(views.getCount(), 1U);
}

} // namespace haylen::scenes
