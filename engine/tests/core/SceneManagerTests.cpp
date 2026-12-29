#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LoadingView.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/scenes/Direction.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/RecordingEffect.hpp"
#include "support/RecordingScene.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"

namespace haylen::core {

// The completions of the changes take the owner of a lifetime source that each test declares after its engine fixture, so a change that stopping the engine settles writes nothing once the test ended.
class SceneManagerTest : public ::testing::Test {
  protected:
    // Writes the scene events of the engine to a log next to the hooks of the scenes, as the event name followed by the scenes it carries.
    class EventRecorder final {
      public:
        EventRecorder(Engine& engine, std::vector<std::string>& entries) : log(entries) {
            const TypeRegistry& types = engine.getTypes();
            for (const std::string_view name : {"sceneLoading", "sceneLoaded", "sceneEntered", "sceneExited", "sceneUnloaded", "sceneCovered", "sceneUncovered", "sceneExitTransitionStarted", "sceneEnterTransitionFinished"}) {
                const TypeDescriptor* type = types.findEvent(name);
                if (type == nullptr) {
                    throw std::logic_error("The engine has no such scene event.");
                }

                // clang-format off
                connections.add(engine.getEvents().on(*type, [this, name](EventBus::Event& event) {
                    log.push_back(std::string(name) + " " + describe(readScene(event, "scene")));
                }));
                // clang-format on
            }

            for (const std::string_view name : {"transitionOutStarted", "transitionOutFinished", "transitionInStarted", "transitionInFinished"}) {
                const TypeDescriptor* type = types.findEvent(name);
                if (type == nullptr) {
                    throw std::logic_error("The engine has no such transition event.");
                }

                // clang-format off
                connections.add(engine.getEvents().on(*type, [this, name](EventBus::Event& event) {
                    log.push_back(std::string(name) + " " + describe(readScene(event, "from")) + ">" + describe(readScene(event, "to")));
                }));
                // clang-format on
            }

            // clang-format off
            connections.add(engine.getEvents().on<SceneManager::SceneLoadFailed>([this](const SceneManager::SceneLoadFailed& failure, EventBus::Event&) {
                ASSERT_NE(failure.error, nullptr);
                log.push_back("sceneLoadFailed " + describe(failure.scene) + " " + failure.error->what());
            }));
            // clang-format on
        }

      private:
        // Reads a scene field of the event through its registered property, as every tool that does not know the event type reads it.
        [[nodiscard]] static const Scene* readScene(const EventBus::Event& event, std::string_view field) {
            const TypeDescriptor& type = event.getType();
            const TypeDescriptor::Property* property = type.findProperty(field);
            if (property == nullptr) {
                throw std::logic_error("The scene event has no such field.");
            }

            return type.read(event.getValue(), *property).to<const Scene*>();
        }

        [[nodiscard]] static std::string describe(const Scene* scene) {
            const auto* recorded = dynamic_cast<const test::RecordingScene*>(scene);
            return recorded != nullptr ? recorded->getName() : "none";
        }

        std::vector<std::string>& log;
        ConnectionScope connections;
    };

    // Scene whose load runs a function of the test with the load context.
    class LoadScene final : public Scene {
      public:
        explicit LoadScene(std::function<void(SceneLoad&)> body) : run(std::move(body)) {}

        void load(Engine&, SceneLoad& context) override {
            run(context);
        }
        void unload(Engine&) override {
            if (!unloadFailure.empty()) {
                throw core::AppError(unloadFailure);
            }
        }

        std::string unloadFailure;

      private:
        std::function<void(SceneLoad&)> run;
    };

    // Scene that runs a function of the test in each of its updates, as a level that looks at its player in every frame does.
    class UpdatingScene final : public Scene {
      public:
        explicit UpdatingScene(std::function<void()> body) : run(std::move(body)) {}

        void update(Engine&, float) override {
            run();
        }

      private:
        std::function<void()> run;
    };

    // Loading view that writes its hooks to a log and keeps the last progress it received.
    class RecordingView final : public LoadingView {
      public:
        explicit RecordingView(std::vector<std::string>& entries) : log(entries) {}

        void enter(Engine&) override {
            log.emplace_back("view:enter");
        }
        void exit(Engine&) override {
            log.emplace_back("view:exit");
        }
        void update(Engine&, float, const SceneLoad::Progress& progress) override {
            ++updates;
            last = progress;
        }
        void render(Engine&, const SceneLoad::Progress&) override {
            ++renders;
        }
        void ui(Engine&, const SceneLoad::Progress&) override {
            ++uiRenders;
        }

        int updates = 0;
        int renders = 0;
        int uiRenders = 0;
        SceneLoad::Progress last;

      private:
        std::vector<std::string>& log;
    };
};

TEST_F(SceneManagerTest, FinishesOnceTheHookAndEveryDeferralReleasedIt) {
    std::optional<SceneManager::Result> result;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    std::optional<SceneLoad::Deferral> first;
    std::optional<SceneLoad::Deferral> second;
    SceneLoad* context = nullptr;
    // clang-format off
    auto scene = std::make_shared<LoadScene>([&](SceneLoad& load) {
        context = &load;
        load.setProgress(0.25F, "reading");
        first.emplace(load.defer());
        second.emplace(load.defer());
    });
    // clang-format on

    scenes.preload(scene, Variant::fromString("parameters"));
    ASSERT_NE(context, nullptr);
    EXPECT_EQ(context->getParameters().getString(), "parameters");
    EXPECT_EQ(scene->getLoadProgress().value, 0.25F);
    EXPECT_EQ(scene->getLoadProgress().message, "reading");
    EXPECT_THROW(context->setProgress(1.5F), std::invalid_argument);

    // The load waits for every deferral, whichever object holds it by then.
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    first->complete();
    first->complete();
    fixture.frames(1);
    EXPECT_EQ(scene->getState(), Scene::State::Loading);
    SceneLoad::Deferral moved;
    moved = std::move(*second);
    moved.complete();
    fixture.frames(1);
    EXPECT_EQ(scene->getState(), Scene::State::Loaded);
    EXPECT_EQ(scene->getLoadProgress().value, 1.0F);
    EXPECT_THROW(static_cast<void>(context->defer()), std::logic_error);

    // A load that is over keeps the progress it ended with.
    context->setProgress(0.5F, "late");
    EXPECT_EQ(scene->getLoadProgress().value, 1.0F);
    EXPECT_EQ(scene->getLoadProgress().message, "reading");

    // A deferral that goes away before it completed fails the load, so a load never waits for dropped work.
    scenes.preload(std::make_shared<LoadScene>([](SceneLoad& load) { const SceneLoad::Deferral forgotten = load.defer(); }), {}, [&](const SceneManager::Result& value) { result = value; }, owner.getLifetime());
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->outcome, scenes::Outcome::Failed);
    ASSERT_TRUE(result->error.has_value());
    EXPECT_STREQ(result->error->what(), "The scene load was dropped before it finished.");

    // A hook that throws while it holds a deferral fails the load with its own error, which explains why the deferral went away.
    result.reset();
    // clang-format off
    auto throwing = std::make_shared<LoadScene>([](SceneLoad& load) {
        const SceneLoad::Deferral reading = load.defer();
        throw std::runtime_error("The level file is damaged.");
    });
    // clang-format on

    scenes.preload(throwing, {}, [&](const SceneManager::Result& value) { result = value; }, owner.getLifetime());
    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(result->error.has_value());
    EXPECT_STREQ(result->error->what(), "The level file is damaged.");

    // A load fails with its first failure, and the failures and drops after it change nothing.
    result.reset();
    std::optional<SceneLoad::Deferral> early;
    std::optional<SceneLoad::Deferral> late;
    std::optional<SceneLoad::Deferral> dropped;
    // clang-format off
    auto twice = std::make_shared<LoadScene>([&](SceneLoad& load) {
        early.emplace(load.defer());
        late.emplace(load.defer());
        dropped.emplace(load.defer());
    });
    // clang-format on

    scenes.preload(twice, {}, [&](const SceneManager::Result& value) { result = value; }, owner.getLifetime());
    ASSERT_TRUE(early.has_value());
    ASSERT_TRUE(late.has_value());
    early->fail(core::AppError("the first failure"));
    dropped.reset();
    late->fail(core::AppError("the second failure"));
    fixture.frames(1);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->outcome, scenes::Outcome::Failed);
    ASSERT_TRUE(result->error.has_value());
    EXPECT_STREQ(result->error->what(), "the first failure");

    // A group the asset manager does not know fails the load with the reason of the manager.
    result.reset();
    scenes.preload(std::make_shared<LoadScene>([](SceneLoad& load) { load.preload("missing"); }), {}, [&](const SceneManager::Result& value) { result = value; }, owner.getLifetime());
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->outcome, scenes::Outcome::Failed);
    ASSERT_TRUE(result->error.has_value());
    EXPECT_STREQ(result->error->what(), "The asset group \"missing\" is not defined.");
}

TEST_F(SceneManagerTest, UsesTheDefaultHooksOfALoadingView) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto slow = std::make_shared<test::RecordingScene>("slow", log);
    slow->loadMode = test::RecordingScene::Load::Deferred;
    scenes.push(slow, {.transition = graphics2d::SceneTransition2D::fade(0.2F), .loading = std::make_shared<LoadingView>()});
    fixture.frames(5, 0.1);
    EXPECT_TRUE(scenes.isLoadingViewShown());
    slow->completeLoad();
    fixture.frames(7, 0.1);
    EXPECT_EQ(slow->getState(), Scene::State::Active);
}

TEST_F(SceneManagerTest, PushesReplacesAndPopsThroughTheLifecycle) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto first = std::make_shared<test::RecordingScene>("first", log);
    auto overlay = std::make_shared<test::RecordingScene>("overlay", log, true);
    auto second = std::make_shared<test::RecordingScene>("second", log);
    EXPECT_EQ(first->getState(), Scene::State::Created);

    scenes.push(first);
    fixture.frames(1);
    EXPECT_EQ(first->getState(), Scene::State::Active);
    scenes.push(overlay);
    fixture.frames(1);
    EXPECT_EQ(first->getState(), Scene::State::Covered);
    EXPECT_EQ(scenes.size(), 2U);
    EXPECT_EQ(scenes.getTop(), overlay.get());

    // A covered scene keeps rendering and drawing its interface below a transparent scene, but only the top scene updates.
    fixture.frames(1);
    EXPECT_EQ(first->updates, 1);
    EXPECT_EQ(first->lateUpdates, 1);
    EXPECT_EQ(first->renders, 3);
    EXPECT_EQ(first->uiRenders, 3);

    // The lifetime of a scene ends when it unloads, and a scene that loads again gives a new one.
    const Lifetime covering = overlay->getLifetime();
    scenes.pop();
    fixture.frames(1);
    EXPECT_EQ(overlay->getState(), Scene::State::Unloaded);
    EXPECT_TRUE(covering.isEnded());
    EXPECT_FALSE(overlay->getLifetime().isEnded());
    EXPECT_FALSE(overlay->getLifetime() == covering);
    scenes.replace(second);
    fixture.frames(1);

    EXPECT_EQ(log, (std::vector<std::string>{"first:load", "first:enter", "first:enterTransitionFinished", "overlay:load", "first:exitTransitionStarted", "first:covered", "overlay:enter", "overlay:enterTransitionFinished", "overlay:exitTransitionStarted", "overlay:exit", "overlay:unload", "first:uncovered", "first:enterTransitionFinished", "second:load", "first:exitTransitionStarted", "first:exit", "first:unload", "second:enter", "second:enterTransitionFinished"}));

    scenes.clear();
    EXPECT_TRUE(scenes.empty());
    EXPECT_EQ(scenes.getTop(), nullptr);
    EXPECT_EQ(log.back(), "second:unload");
    EXPECT_EQ(second->getState(), Scene::State::Unloaded);

    // A scene that unloaded can come back, and it loads again.
    log.clear();
    scenes.push(overlay);
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"overlay:load", "overlay:enter", "overlay:enterTransitionFinished"}));

    scenes.popTo(3);
    scenes.pop();
    scenes.pop();
    fixture.frames(1);
    EXPECT_TRUE(scenes.empty());
    EXPECT_THROW(scenes.push(nullptr), std::invalid_argument);
    EXPECT_THROW(scenes.replace(nullptr), std::invalid_argument);
    EXPECT_THROW(scenes.preload(nullptr), std::invalid_argument);
}

TEST_F(SceneManagerTest, CoversHoldsWhileTheNextSceneLoadsAndReveals) {
    std::vector<std::string> log;
    std::vector<scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    scenes.push(menu);
    fixture.frames(1);

    const EventRecorder events(fixture.engine(), log);
    auto effect = std::make_shared<test::RecordingEffect>(0.5F, 0.5F);
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(game, {.transition = {.duration = 1.0F, .effect = effect}, .parameters = Variant::fromString("level 3"), .completion = [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, .owner = owner.getLifetime()});
    log.clear();

    // The cover takes the menu off the screen while it still updates.
    const int updates = menu->updates;
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:exitTransitionStarted", "sceneExitTransitionStarted menu", "transitionOutStarted menu>game"}));
    EXPECT_EQ(menu->getState(), Scene::State::Exiting);
    EXPECT_EQ(menu->updates, updates + 1);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 3U);

    // At full cover the menu leaves before the game loads, and the hold draws the covered frame alone.
    log.clear();
    fixture.frames(2, 0.25);
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.25F);
    const int renders = menu->renders;
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"transitionOutFinished menu>game", "menu:exit", "sceneExited menu", "menu:unload", "sceneUnloaded menu", "sceneLoading game", "game:load"}));
    EXPECT_EQ(menu->getState(), Scene::State::Unloaded);
    EXPECT_EQ(game->getState(), Scene::State::Loading);
    EXPECT_TRUE(scenes.empty());
    EXPECT_EQ(menu->renders, renders);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 1U);
    fixture.frames(3, 0.25);
    EXPECT_EQ(effect->progresses.back(), 0.5F);
    EXPECT_EQ(game->loadParameters.getString(), "level 3");

    // Once loaded, the game enters and the reveal plays the rest of the effect.
    log.clear();
    game->completeLoad();
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"sceneLoaded game", "game:enter", "sceneEntered game", "transitionInStarted none>game"}));
    EXPECT_EQ(game->getState(), Scene::State::Entering);
    EXPECT_EQ(game->enterParameters.getString(), "level 3");
    EXPECT_EQ(effect->progresses.back(), 0.5F);
    fixture.frames(2, 0.25);
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.75F);
    EXPECT_TRUE(outcomes.empty());

    log.clear();
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"transitionInFinished none>game", "game:enterTransitionFinished", "sceneEnterTransitionFinished game"}));
    EXPECT_EQ(game->getState(), Scene::State::Active);
    EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Completed});
    EXPECT_FALSE(scenes.isTransitioning());
}

// The hooks of a scene build a whole level in one frame, and the time of that frame never eats the start of the effect, in both of its halves, nor the start of the tweens that the scene starts.
TEST_F(SceneManagerTest, PlaysEachHalfOfAnEffectFromItsStartAfterAFrameThatTookLong) {
    std::vector<std::string> log;
    float shown = 0.0F;
    const LifetimeSource target;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    SceneManager& scenes = engine.getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    // clang-format off
    const ScopedConnection entering(engine.getEvents().on<SceneManager::SceneEntered>([&](const SceneManager::SceneEntered&, EventBus::Event&) {
        auto tween = std::make_shared<PropertyTween>(1.0F);
        tween->addTrack(std::make_unique<PropertyTrack>(target.getLifetime(), std::vector<std::string>{"shown"}, [&shown] { return Variant::fromNumber(shown); }, [&shown](const Variant& value) {
            shown = static_cast<float>(value.getNumber());
            return true;
        }, TweenProperty::to(Variant::fromNumber(1.0))));
        engine.getService<TweenManager>().add(std::move(tween));
    }));
    // clang-format on
    auto effect = std::make_shared<test::RecordingEffect>(0.5F, 0.5F);
    scenes.replace(std::make_shared<test::RecordingScene>("game", log), {.transition = {.duration = 1.0F, .effect = effect}});
    fixture.frames(1);
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.0F);
    fixture.frames(1, 0.25);
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.0F);
    fixture.frames(2, 0.25);
    ASSERT_EQ(log.back(), "game:enter");
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.5F);
    fixture.frames(1, 0.25);
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.5F);
    EXPECT_FLOAT_EQ(shown, 0.0F);
    fixture.frames(1, 0.25);
    EXPECT_FLOAT_EQ(effect->progresses.back(), 0.75F);
    EXPECT_GT(shown, 0.0F);
}

TEST_F(SceneManagerTest, KeepsTheReplacedSceneUntilTheNextOneLoadedWhenAsked) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    // The load starts with the cover, and the menu waits to exit until the game loaded.
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(game, {.transition = graphics2d::SceneTransition2D::fade(1.0F), .unloadBeforeLoad = false});
    log.clear();
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:exitTransitionStarted", "game:load"}));
    fixture.frames(4, 0.25);
    EXPECT_EQ(log.size(), 2U);
    EXPECT_EQ(scenes.getTop(), nullptr);

    game->completeLoad();
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:exitTransitionStarted", "game:load", "menu:exit", "menu:unload", "game:enter"}));

    // A pushed-over scene only pauses at full cover and comes back when the pushed scene pops.
    fixture.frames(3, 0.25);
    log.clear();
    scenes.push(std::make_shared<test::RecordingScene>("map", log), {.transition = graphics2d::SceneTransition2D::fade(0.5F)});
    fixture.frames(7, 0.125);
    scenes.pop(graphics2d::SceneTransition2D::fade(0.5F));
    fixture.frames(7, 0.125);
    EXPECT_EQ(log, (std::vector<std::string>{"game:exitTransitionStarted", "map:load", "game:covered", "map:enter", "map:enterTransitionFinished", "map:exitTransitionStarted", "map:exit", "map:unload", "game:uncovered", "game:enterTransitionFinished"}));
}

TEST_F(SceneManagerTest, LoadsFirstForEffectsThatShowBothScenes) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    scenes.push(menu);
    fixture.frames(1);

    // While the game loads, the menu stays on the screen and keeps running, and the effect has not started.
    auto effect = std::make_shared<test::RecordingEffect>(0.0F, 1.0F);
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(game, {.transition = {.duration = 1.0F, .effect = effect}});
    log.clear();
    const int updates = menu->updates;
    fixture.frames(3, 0.25);
    EXPECT_EQ(log, std::vector<std::string>{"game:load"});
    EXPECT_EQ(menu->getState(), Scene::State::Active);
    EXPECT_EQ(menu->updates, updates + 3);
    EXPECT_TRUE(effect->progresses.empty());
    EXPECT_TRUE(scenes.isInputBlocked());
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 1U);

    // Then both scenes play the effect alive, each in its image, and the menu exits at the exit point.
    game->completeLoad();
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"game:load", "menu:exitTransitionStarted", "game:enter"}));
    EXPECT_EQ(menu->getState(), Scene::State::Exiting);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 3U);
    ASSERT_TRUE(effect->last.outgoing.isValid());
    EXPECT_NE(effect->last.outgoing, effect->last.incoming);
    const int renders = menu->renders;
    fixture.frames(4, 0.25);
    EXPECT_EQ(menu->renders, renders + 4);
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"game:load", "menu:exitTransitionStarted", "game:enter", "menu:exit", "menu:unload", "game:enterTransitionFinished"}));
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 1U);
}

// An effect that shows both scenes hides the current scenes while it shows the next ones, so its two halves start together, and the out half ends at its exit point.
TEST_F(SceneManagerTest, ReportsBothHalvesOfAnEffectThatShowsBothScenes) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);
    const EventRecorder events(fixture.engine(), log);
    scenes.replace(std::make_shared<test::RecordingScene>("game", log), {.transition = {.duration = 1.0F, .effect = std::make_shared<test::RecordingEffect>(0.0F, 0.5F)}});
    // clang-format off
    const auto transitions = [&log] {
        std::vector<std::string> found;
        std::ranges::copy_if(log, std::back_inserter(found), [](const std::string& entry) { return entry.starts_with("transition"); });
        return found;
    };
    // clang-format on

    fixture.frames(1, 0.25);
    EXPECT_EQ(transitions(), (std::vector<std::string>{"transitionOutStarted menu>game", "transitionInStarted menu>game"}));
    fixture.frames(3, 0.25);
    EXPECT_EQ(transitions().back(), "transitionOutFinished menu>game");
    fixture.frames(3, 0.25);
    EXPECT_EQ(transitions(), (std::vector<std::string>{"transitionOutStarted menu>game", "transitionInStarted menu>game", "transitionOutFinished menu>game", "transitionInFinished none>game"}));
}

TEST_F(SceneManagerTest, LoadsBeforeSwitchingWithoutATransition) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    scenes.push(menu);
    fixture.frames(1);

    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(game);
    log.clear();
    fixture.frames(5);
    EXPECT_EQ(log, std::vector<std::string>{"game:load"});
    EXPECT_EQ(scenes.getTop(), menu.get());
    EXPECT_TRUE(scenes.isInputBlocked());

    game->completeLoad();
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"game:load", "menu:exitTransitionStarted", "menu:exit", "menu:unload", "game:enter", "game:enterTransitionFinished"}));
    EXPECT_FALSE(scenes.isTransitioning());
}

TEST_F(SceneManagerTest, ShowsTheLoadingViewAfterItsDelayForItsMinimumTime) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    // A slow load shows the view over the covered screen once the delay passed.
    auto view = std::make_shared<RecordingView>(log);
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(game, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .loading = view, .loadingDelay = 0.2F, .minimumLoadingTime = 0.5F});
    fixture.frames(4, 0.125);
    fixture.frames(1, 0.125);
    EXPECT_FALSE(scenes.isLoadingViewShown());
    fixture.frames(1, 0.125);
    EXPECT_TRUE(scenes.isLoadingViewShown());
    EXPECT_EQ(log.back(), "view:enter");

    // The view draws above the covered frame, before the plugins, and receives the progress of the load.
    fixture.frames(2, 0.125);
    EXPECT_EQ(view->renders, 3);
    EXPECT_EQ(view->uiRenders, 3);
    EXPECT_EQ(view->updates, 3);
    EXPECT_EQ(view->last.value, 0.0F);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 1U);

    // A load that finished early still shows the view for its minimum time.
    game->completeLoad();
    fixture.frames(1, 0.125);
    EXPECT_TRUE(scenes.isLoadingViewShown());
    EXPECT_EQ(view->last.value, 1.0F);

    // Then the view fades out into the covered frame, rendering into an image of its own that blends over it.
    fixture.frames(1, 0.125);
    EXPECT_EQ(scenes.getLoadingViewOpacity(), 1.0F);
    fixture.frames(2, 0.125);
    EXPECT_EQ(scenes.getLoadingViewOpacity(), 0.5F);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 2U);
    fixture.frames(1, 0.125);
    EXPECT_FALSE(scenes.isLoadingViewShown());
    EXPECT_EQ(scenes.getLoadingViewOpacity(), 0.0F);
    EXPECT_EQ(log.back(), "game:enter");
    EXPECT_EQ(log[log.size() - 2], "view:exit");

    // Without a fade-out the view goes away as soon as the load is done.
    auto cave = std::make_shared<test::RecordingScene>("cave", log);
    cave->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(cave, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .loading = view, .loadingFadeOut = 0.0F});
    ASSERT_TRUE(fixture.frameUntil([&scenes] { return scenes.isLoadingViewShown(); }));
    cave->completeLoad();
    fixture.frames(1, 0.125);
    EXPECT_FALSE(scenes.isLoadingViewShown());
    EXPECT_EQ(log.back(), "cave:enter");
    EXPECT_THROW(scenes.push(std::make_shared<test::RecordingScene>("late", log), {.loadingFadeOut = -1.0F}), std::invalid_argument);

    // A quick load never shows the view, and without an effect the view shows over the current scenes.
    auto quick = std::make_shared<test::RecordingScene>("quick", log);
    scenes.replace(quick, {.loading = view, .loadingDelay = 0.2F});
    auto slow = std::make_shared<test::RecordingScene>("slow", log);
    slow->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(slow, {.loading = view});
    fixture.frames(4, 0.125);
    EXPECT_EQ(scenes.getTop(), quick.get());
    EXPECT_TRUE(scenes.isLoadingViewShown());
    const int quickRenders = quick->renders;
    fixture.frames(1);
    EXPECT_EQ(quick->renders, quickRenders + 1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "view:enter"), 3);
    slow->completeLoad();
    fixture.frames(1);
    EXPECT_EQ(scenes.getTop(), slow.get());
    EXPECT_FALSE(scenes.isLoadingViewShown());
}

TEST_F(SceneManagerTest, PreloadsAssetGroupsIntoTheProgressOfTheLoad) {
    std::vector<std::string> log;
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
    std::optional<SceneManager::Result> result;
    test::EngineFixture fixture({{"content/world/grass.png", std::string(image.begin(), image.end())}, {"content/world/stone.png", std::string(image.begin(), image.end())}});
    assets::Manager& assets = fixture.engine().getAssets();
    assets.defineGroup("world", {{.path = "world/"}});
    assets.defineGroup("broken", {{.path = "world/missing.png", .type = "texture"}, {.path = "world/lost.png", .type = "texture"}});
    assets.setUploadBudget(0.0);
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;

    // Each upload of the group moves the progress of the load, which ends once the group loaded.
    auto level = std::make_shared<test::RecordingScene>("level", log);
    level->groups = {"world"};
    scenes.push(level);
    ASSERT_TRUE(fixture.frameUntil([&] { return level->getLoadProgress().value > 0.0F; }));
    EXPECT_FLOAT_EQ(level->getLoadProgress().value, 0.5F);
    EXPECT_EQ(level->getState(), Scene::State::Loading);
    ASSERT_TRUE(fixture.frameUntil([&] { return level->getState() == Scene::State::Active; }));
    EXPECT_TRUE(assets.isGroupLoaded("world"));
    EXPECT_FLOAT_EQ(level->getLoadProgress().value, 1.0F);

    // The assets of a group that cannot load fail the load, which names every one of them.
    auto broken = std::make_shared<test::RecordingScene>("broken", log);
    broken->groups = {"broken"};
    scenes.push(broken, {.completion = [&](const SceneManager::Result& value) { result = value; }, .owner = owner.getLifetime()});
    ASSERT_TRUE(fixture.frameUntil([&] { return result.has_value(); }));
    EXPECT_EQ(result->outcome, scenes::Outcome::Failed);
    ASSERT_TRUE(result->error.has_value());
    const std::string failure = result->error->what();
    EXPECT_TRUE(failure.starts_with("The asset group \"broken\" could not load: world/")) << failure;
    EXPECT_NE(failure.find("world/missing.png"), std::string::npos) << failure;
    EXPECT_NE(failure.find(". world/"), std::string::npos) << failure;
    EXPECT_NE(failure.find("world/lost.png"), std::string::npos) << failure;
    EXPECT_EQ(scenes.getTop(), level.get());
    EXPECT_EQ(broken->getState(), Scene::State::Unloaded);
}

TEST_F(SceneManagerTest, FailedLoadsKeepTheCurrentSceneAndRejectTheChange) {
    std::vector<std::string> log;
    std::vector<SceneManager::Result> results;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    scenes.push(menu);
    fixture.frames(1);
    const EventRecorder events(fixture.engine(), log);
    std::vector<std::string> lines;
    test::LogListener listener([&lines](Log::Level, std::string_view line) { lines.emplace_back(line); });

    // A load that fails while the cover plays lets the cover finish and reveals the menu again.
    auto broken = std::make_shared<test::RecordingScene>("broken", log);
    broken->loadMode = test::RecordingScene::Load::Failing;
    scenes.push(broken, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .completion = [&](const SceneManager::Result& result) { results.push_back(result); }, .owner = owner.getLifetime()});
    log.clear();
    fixture.frames(7, 0.125);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:exitTransitionStarted", "sceneExitTransitionStarted menu", "transitionOutStarted menu>broken", "sceneLoading broken", "broken:load", "sceneLoadFailed broken broken cannot load", "broken:unload", "sceneUnloaded broken", "transitionOutFinished menu>broken", "transitionInStarted menu>menu", "transitionInFinished menu>menu", "menu:enterTransitionFinished", "sceneEnterTransitionFinished menu"}));
    ASSERT_EQ(results.size(), 1U);
    EXPECT_EQ(results[0].outcome, scenes::Outcome::Failed);
    ASSERT_TRUE(results[0].error.has_value());
    EXPECT_STREQ(results[0].error->what(), "broken cannot load");
    EXPECT_EQ(broken->getState(), Scene::State::Unloaded);
    EXPECT_EQ(menu->getState(), Scene::State::Active);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::find_if(lines.begin(), lines.end(), [](const std::string& line) { return line.find("A scene could not load: broken cannot load") != std::string::npos; }), lines.end());
    listener.stop();

    // A load that fails during the hold brings back the menu, which waited to exit.
    auto late = std::make_shared<test::RecordingScene>("late", log);
    late->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(late, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .unloadBeforeLoad = false});
    fixture.frames(4, 0.125);
    EXPECT_EQ(menu->getState(), Scene::State::Exiting);
    log.clear();
    late->failLoad(core::AppError("late failed"));
    fixture.frames(4, 0.125);
    EXPECT_EQ(log, (std::vector<std::string>{"sceneLoadFailed late late failed", "late:unload", "sceneUnloaded late", "transitionInStarted menu>menu", "transitionInFinished menu>menu", "menu:enterTransitionFinished", "sceneEnterTransitionFinished menu"}));
    EXPECT_EQ(scenes.getTop(), menu.get());
    EXPECT_EQ(menu->getState(), Scene::State::Active);
}

TEST_F(SceneManagerTest, FailedLoadsRestoreWhatIsLeftOnTheStack) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto base = std::make_shared<test::RecordingScene>("base", log);
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    scenes.push(base);
    scenes.push(menu);
    fixture.frames(1);

    // A push that fails during the hold hides its loading view at once and uncovers the menu, which it had covered.
    auto view = std::make_shared<RecordingView>(log);
    auto shop = std::make_shared<test::RecordingScene>("shop", log);
    shop->loadMode = test::RecordingScene::Load::Deferred;
    // clang-format off
    ScopedConnection taking(fixture.engine().getEvents().on<SceneManager::SceneLoadFailed>([&log](const SceneManager::SceneLoadFailed& failed, EventBus::Event& event) {
        log.push_back(std::string("error ") + failed.error->what());
        event.consume();
    }));
    // clang-format on
    scenes.push(shop, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .loading = view, .minimumLoadingTime = 5.0F});
    fixture.frames(5, 0.125);
    EXPECT_EQ(menu->getState(), Scene::State::Covered);
    EXPECT_TRUE(scenes.isLoadingViewShown());
    log.clear();
    shop->failLoad(core::AppError("closed"));
    fixture.frames(4, 0.125);
    EXPECT_EQ(log, (std::vector<std::string>{"error closed", "shop:unload", "view:exit", "menu:uncovered", "menu:enterTransitionFinished"}));
    EXPECT_EQ(menu->getState(), Scene::State::Active);
    taking.disconnect();

    // A replace that fails after the menu unloaded uncovers the scene below it, while the failure that no listener takes reaches the error screen.
    auto cave = std::make_shared<test::RecordingScene>("cave", log);
    cave->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(cave, {.transition = graphics2d::SceneTransition2D::fade(0.5F)});
    fixture.frames(4, 0.125);
    log.clear();
    cave->failLoad(core::AppError("flooded"));
    fixture.frames(1, 0.125);
    EXPECT_EQ(log, (std::vector<std::string>{"cave:unload", "base:uncovered"}));
    EXPECT_EQ(scenes.getTop(), base.get());
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "flooded");
}

TEST_F(SceneManagerTest, FailedLoadsAfterTheCurrentSceneLeftGoToAListenerThatTakesThem) {
    std::vector<std::string> log;
    {
        // Without a listener that takes it, a failure after the menu unloaded leaves nothing to show but the error screen.
        test::EngineFixture fixture;
        SceneManager& scenes = fixture.engine().getService<SceneManager>();
        scenes.push(std::make_shared<test::RecordingScene>("menu", log));
        fixture.frames(1);
        auto broken = std::make_shared<test::RecordingScene>("broken", log);
        broken->loadMode = test::RecordingScene::Load::Deferred;
        scenes.replace(broken, {.transition = graphics2d::SceneTransition2D::fade(0.5F)});
        fixture.frames(4, 0.125);
        broken->failLoad(core::AppError("no map"));
        fixture.frames(1, 0.125);
        ASSERT_NE(fixture.engine().getError(), nullptr);
        EXPECT_STREQ(fixture.engine().getError()->what(), "no map");
    }
    {
        // The first scene has nothing to fall back to either.
        test::EngineFixture fixture;
        auto broken = std::make_shared<test::RecordingScene>("broken", log);
        broken->loadMode = test::RecordingScene::Load::Failing;
        fixture.engine().getService<SceneManager>().push(broken);
        fixture.frames(1);
        ASSERT_NE(fixture.engine().getError(), nullptr);
        EXPECT_STREQ(fixture.engine().getError()->what(), "broken cannot load");
    }

    // A listener that consumes the event of the failed load takes the failure instead and routes the app to another scene, which comes after the reveal.
    std::vector<scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);
    auto broken = std::make_shared<test::RecordingScene>("broken", log);
    broken->loadMode = test::RecordingScene::Load::Deferred;
    auto fallback = std::make_shared<test::RecordingScene>("fallback", log);
    std::vector<std::string> errors;
    // clang-format off
    const ScopedConnection taking(fixture.engine().getEvents().on<SceneManager::SceneLoadFailed>([&](const SceneManager::SceneLoadFailed& failed, EventBus::Event& event) {
        errors.emplace_back(failed.error->what());
        event.consume();
        scenes.replace(fallback);
    }));
    // clang-format on
    scenes.replace(broken, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .completion = [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, .owner = owner.getLifetime()});

    fixture.frames(4, 0.125);
    broken->failLoad(core::AppError("no map"));
    fixture.frames(1, 0.125);
    EXPECT_EQ(errors, std::vector<std::string>{"no map"});
    EXPECT_TRUE(scenes.empty());
    fixture.frames(3, 0.125);
    EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Failed});
    EXPECT_EQ(scenes.getTop(), fallback.get());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A load whose failure a listener of its event takes is no failure of the app, so an error later in the frame resumes once a fix reloads, like any error of frame code.
TEST_F(SceneManagerTest, LeavesLaterErrorsResumableWhenTheAppHandlesAFailedLoad) {
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    std::vector<std::string> errors;
    // clang-format off
    const ScopedConnection taking(fixture.engine().getEvents().on<SceneManager::SceneLoadFailed>([&errors](const SceneManager::SceneLoadFailed& failed, EventBus::Event& event) {
        errors.emplace_back(failed.error->what());
        event.consume();
    }));
    // clang-format on
    auto broken = std::make_shared<LoadScene>([](SceneLoad&) { throw core::AppError("no map"); });
    scenes.push(broken);
    fixture.frames(1);
    EXPECT_EQ(errors, std::vector<std::string>{"no map"});
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    fixture.engine().reportError("a later failure");
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_TRUE(fixture.engine().isErrorResumable());
}

// The first scene that loads without a loading view leaves nothing of the app on the screen, so a splash screen stays over those frames until it entered.
TEST_F(SceneManagerTest, LeavesTheFrameIncompleteWhileTheFirstSceneLoads) {
    std::optional<SceneLoad::Deferral> reading;
    auto first = std::make_shared<LoadScene>([&](SceneLoad& load) { reading.emplace(load.defer()); });
    test::EngineFixture fixture({}, std::make_unique<test::TestApplication>([&](Engine& engine) { engine.getService<SceneManager>().push(first); }));
    fixture.frames(2);
    EXPECT_EQ(first->getState(), Scene::State::Loading);
    EXPECT_FALSE(fixture.engine().isFrameComplete());

    ASSERT_TRUE(reading.has_value());
    reading->complete();
    fixture.frames(1);
    EXPECT_EQ(first->getState(), Scene::State::Active);
    EXPECT_TRUE(fixture.engine().isFrameComplete());
}

TEST_F(SceneManagerTest, QueuesChangesInRequestOrder) {
    std::vector<std::string> log;
    std::vector<std::string> order;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    auto first = std::make_shared<test::RecordingScene>("first", log);
    first->loadMode = test::RecordingScene::Load::Deferred;
    auto second = std::make_shared<test::RecordingScene>("second", log);
    scenes.replace(first, {.completion = [&](const SceneManager::Result&) { order.emplace_back("replace"); }, .owner = owner.getLifetime()});
    scenes.push(second, {.completion = [&](const SceneManager::Result&) { order.emplace_back("push"); }, .owner = owner.getLifetime()});
    scenes.pop({}, [&](const SceneManager::Result&) { order.emplace_back("pop"); }, owner.getLifetime());
    log.clear();
    fixture.frames(3);
    EXPECT_EQ(log, std::vector<std::string>{"first:load"});
    EXPECT_TRUE(order.empty());

    first->completeLoad();
    fixture.frames(1);
    EXPECT_EQ(order, (std::vector<std::string>{"replace", "push", "pop"}));
    EXPECT_EQ(log, (std::vector<std::string>{"first:load", "menu:exitTransitionStarted", "menu:exit", "menu:unload", "first:enter", "first:enterTransitionFinished", "second:load", "first:exitTransitionStarted", "first:covered", "second:enter", "second:enterTransitionFinished", "second:exitTransitionStarted", "second:exit", "second:unload", "first:uncovered", "first:enterTransitionFinished"}));
    EXPECT_EQ(scenes.getTop(), first.get());
}

// The player of a level stays dead while the level fades out, so its update asks for the next scene in every frame of the fade and gets it once.
TEST_F(SceneManagerTest, AChangeThatAnUpdateAsksForInEveryFrameRunsOnce) {
    std::vector<std::string> log;
    std::vector<haylen::scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    int asked = 0;
    // clang-format off
    auto level = std::make_shared<UpdatingScene>([&] {
        ++asked;
        scenes.replace(std::make_shared<test::RecordingScene>("over", log), {.transition = {.duration = 0.2F, .effect = std::make_shared<test::RecordingEffect>(0.5F, 0.0F)}, .completion = [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, .owner = owner.getLifetime()});
    });
    // clang-format on
    scenes.push(level);
    ASSERT_TRUE(fixture.frameUntil([&] { return !log.empty() && !scenes.isTransitioning(); }));
    fixture.frames(3);
    EXPECT_GT(asked, 3);
    EXPECT_EQ(std::ranges::count(log, "over:load"), 1);
    EXPECT_EQ(scenes.size(), 1U);
    EXPECT_FALSE(scenes.isTransitioning());

    // Whoever asked for the others hears that they were dropped.
    EXPECT_EQ(std::ranges::count(outcomes, haylen::scenes::Outcome::Completed), 1);
    EXPECT_EQ(std::ranges::count(outcomes, haylen::scenes::Outcome::Dropped), asked - 1);
}

// A level that opens the pause menu while its button is down opens one menu, the death of the player while the menu opens still counts, and one call may ask for several changes in a row.
TEST_F(SceneManagerTest, AnUpdateAsksForDifferentChangesInOrder) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const auto fade = [] { return SceneManager::Transition{.duration = 0.2F, .effect = std::make_shared<test::RecordingEffect>(0.5F, 0.0F)}; };
    int updates = 0;
    // clang-format off
    auto level = std::make_shared<UpdatingScene>([&] {
        ++updates;
        if (updates < 4) {
            scenes.push(std::make_shared<test::RecordingScene>("menu", log), {.transition = fade()});
        } else {
            scenes.replace(std::make_shared<test::RecordingScene>("over", log), {.transition = fade()});
            scenes.push(std::make_shared<test::RecordingScene>("score", log));
        }
    });
    // clang-format on
    scenes.push(level);
    ASSERT_TRUE(fixture.frameUntil([&] { return updates > 4 && !scenes.isTransitioning(); }));
    EXPECT_EQ(std::ranges::count(log, "menu:load"), 1);
    EXPECT_EQ(std::ranges::count(log, "over:load"), 1);
    EXPECT_EQ(std::ranges::count(log, "score:load"), 1);
}

// A change whose hook fails ends there, so once the app recovers no step runs again and pops one scene more.
TEST_F(SceneManagerTest, ChangesWhoseHookFailsEndWhereTheyFailed) {
    std::vector<std::string> log;
    std::optional<SceneManager::Result> popped;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    auto pause = std::make_shared<test::RecordingScene>("pause", log);
    // clang-format off
    pause->onHook = [](const std::string& entry) {
        if (entry == "pause:exit") {
            throw core::AppError("the exit broke");
        }
    };
    // clang-format on

    scenes.push(menu);
    scenes.push(pause);
    fixture.frames(1);
    scenes.pop(graphics2d::SceneTransition2D::fade(0.2F), [&](const SceneManager::Result& result) { popped = result; }, owner.getLifetime());
    fixture.frames(10, 0.05);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the exit broke");
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->outcome, scenes::Outcome::Failed);

    fixture.engine().recover();
    fixture.frames(10, 0.05);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_FALSE(scenes.isTransitioning());
    EXPECT_EQ(scenes.getTop(), menu.get());
    EXPECT_EQ(std::count(log.begin(), log.end(), "menu:exit"), 0);

    // The change is done once the transition finished, so a last hook that fails takes no completion away.
    // clang-format off
    menu->onHook = [](const std::string& entry) {
        if (entry == "menu:enterTransitionFinished") {
            throw core::AppError("the arrival broke");
        }
    };
    // clang-format on
    auto shop = std::make_shared<test::RecordingScene>("shop", log);
    scenes.push(shop);
    fixture.frames(1);
    popped.reset();
    scenes.pop({}, [&](const SceneManager::Result& result) { popped = result; }, owner.getLifetime());
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the arrival broke");
    ASSERT_TRUE(popped.has_value());
    EXPECT_EQ(popped->outcome, scenes::Outcome::Completed);
}

// An effect that shows both scenes keeps the replaced scene until its exit point, which a change that failed never reaches.
TEST_F(SceneManagerTest, ChangesThatFailLetGoOfTheScenesThatOnlyTheyHeld) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    auto game = std::make_shared<test::RecordingScene>("game", log);
    // clang-format off
    game->onHook = [](const std::string& entry) {
        if (entry == "game:enter") {
            throw core::AppError("the enter broke");
        }
    };
    // clang-format on

    scenes.push(menu);
    fixture.frames(1);
    scenes.replace(game, {.transition = {.duration = 1.0F, .effect = std::make_shared<test::RecordingEffect>(0.0F, 1.0F)}});
    fixture.frames(2, 0.05);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the enter broke");
    EXPECT_EQ(menu->getState(), Scene::State::Unloaded);

    // The next scene loads while the replaced one still waits to exit, whose failure leaves the next one without a way in, so it unloads as well.
    auto map = std::make_shared<test::RecordingScene>("map", log);
    fixture.engine().recover();
    fixture.frames(1);
    // clang-format off
    game->onHook = [](const std::string& entry) {
        if (entry == "game:exit") {
            throw core::AppError("the exit broke");
        }
    };
    // clang-format on

    scenes.replace(map, {.transition = graphics2d::SceneTransition2D::fade(0.2F), .unloadBeforeLoad = false});
    fixture.frames(10, 0.05);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the exit broke");
    EXPECT_EQ(map->getState(), Scene::State::Unloaded);
}

TEST_F(SceneManagerTest, ChangesThatCannotStartFailWithoutHoldingTheQueue) {
    std::vector<std::string> log;
    std::optional<SceneManager::Result> rejected;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    auto game = std::make_shared<test::RecordingScene>("game", log);
    scenes.push(menu);
    scenes.push(menu, {.completion = [&](const SceneManager::Result& result) { rejected = result; }, .owner = owner.getLifetime()});
    scenes.push(game);
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The scene is already on the stack.");
    ASSERT_TRUE(rejected.has_value());
    EXPECT_EQ(rejected->outcome, scenes::Outcome::Failed);
    ASSERT_TRUE(rejected->error.has_value());
    EXPECT_STREQ(rejected->error->what(), "The scene is already on the stack.");

    // Once the app recovers, the change queued behind the rejected one runs.
    fixture.engine().recover();
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(scenes.getTop(), game.get());
    EXPECT_FALSE(scenes.isTransitioning());
}

TEST_F(SceneManagerTest, PreloadsScenesInTheBackground) {
    std::vector<std::string> log;
    std::vector<scenes::Outcome> preloads;
    std::vector<scenes::Outcome> others;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    scenes.push(menu);
    fixture.frames(1);

    // The game loads while the menu runs, without any change.
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.preload(game, Variant::fromString("save 2"), [&](const SceneManager::Result& result) { preloads.push_back(result.outcome); }, owner.getLifetime());
    EXPECT_EQ(game->getState(), Scene::State::Loading);
    EXPECT_FALSE(scenes.isTransitioning());
    const int updates = menu->updates;
    fixture.frames(2);
    EXPECT_EQ(menu->updates, updates + 2);
    EXPECT_THROW(scenes.preload(game), std::invalid_argument);
    game->completeLoad();
    fixture.frames(1);
    EXPECT_EQ(game->getState(), Scene::State::Loaded);
    EXPECT_EQ(preloads, std::vector<scenes::Outcome>{scenes::Outcome::Completed});

    // A change takes the loaded scene at once, with the `parameters` of its preload.
    log.clear();
    scenes.replace(game);
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:exitTransitionStarted", "menu:exit", "menu:unload", "game:enter", "game:enterTransitionFinished"}));
    EXPECT_EQ(game->enterParameters.getString(), "save 2");

    // A change that takes a scene still loading waits only for the rest of its load.
    auto next = std::make_shared<test::RecordingScene>("next", log);
    next->loadMode = test::RecordingScene::Load::Deferred;
    scenes.preload(next);
    scenes.replace(next, {.transition = graphics2d::SceneTransition2D::fade(0.5F)});
    fixture.frames(3, 0.125);
    EXPECT_EQ(next->getState(), Scene::State::Loading);
    EXPECT_EQ(std::count(log.begin(), log.end(), "next:load"), 1);
    next->completeLoad();
    fixture.frames(1, 0.125);
    EXPECT_EQ(log.back(), "next:enter");

    // A cancelled preload stops the load, unloads the scene and drops its completion, while the completions of other preloads wait for their own scenes.
    auto spare = std::make_shared<test::RecordingScene>("spare", log);
    spare->loadMode = test::RecordingScene::Load::Deferred;
    auto other = std::make_shared<test::RecordingScene>("other", log);
    other->loadMode = test::RecordingScene::Load::Deferred;
    scenes.preload(spare, {}, [&](const SceneManager::Result& result) { preloads.push_back(result.outcome); }, owner.getLifetime());
    scenes.preload(other, {}, [&](const SceneManager::Result& result) { others.push_back(result.outcome); }, owner.getLifetime());
    scenes.cancelPreload(*spare);
    EXPECT_EQ(log.back(), "spare:unload");
    EXPECT_EQ(spare->getState(), Scene::State::Unloaded);
    EXPECT_EQ(preloads.back(), scenes::Outcome::Dropped);
    EXPECT_TRUE(others.empty());
    EXPECT_THROW(scenes.cancelPreload(*spare), std::invalid_argument);
    other->completeLoad();
    fixture.frames(1);
    EXPECT_EQ(others, std::vector<scenes::Outcome>{scenes::Outcome::Completed});

    // A preloaded scene keeps the `parameters` of its preload.
    auto keyed = std::make_shared<test::RecordingScene>("keyed", log);
    scenes.preload(keyed);
    scenes.push(keyed, {.parameters = Variant::fromInteger(3)});
    fixture.frames(4, 0.125);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "A preloaded scene keeps the \"parameters\" of its preload.");
}

// A change that takes a scene while it still loads takes the preload along, which hears that the scene unloaded when the change fails first.
TEST_F(SceneManagerTest, SettlesThePreloadOfASceneThatAFailedChangeLetGo) {
    std::vector<std::string> log;
    std::vector<scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto menu = std::make_shared<test::RecordingScene>("menu", log);
    // clang-format off
    menu->onHook = [](const std::string& entry) {
        if (entry == "menu:exitTransitionStarted") {
            throw core::AppError("the leave broke");
        }
    };
    // clang-format on
    scenes.push(menu);
    fixture.frames(1);

    std::optional<SceneLoad::Deferral> deferral;
    auto level = std::make_shared<LoadScene>([&](SceneLoad& context) { deferral.emplace(context.defer()); });
    scenes.preload(level, {}, [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, owner.getLifetime());
    scenes.push(level, {.transition = graphics2d::SceneTransition2D::fade(0.2F)});
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the leave broke");
    EXPECT_EQ(level->getState(), Scene::State::Unloaded);
    EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Dropped});
}

TEST_F(SceneManagerTest, SettlesPreloadsWhoseSceneFailsToUnload) {
    std::vector<scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    std::optional<SceneLoad::Deferral> deferral;
    auto broken = std::make_shared<LoadScene>([&](SceneLoad& context) { deferral.emplace(context.defer()); });
    broken->unloadFailure = "the unload broke";
    scenes.preload(broken, {}, [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, owner.getLifetime());
    EXPECT_THROW(scenes.cancelPreload(*broken), core::AppError);
    EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Dropped});

    // A load that fails settles its preload with the failure, even when the unload that follows fails too.
    auto failing = std::make_shared<LoadScene>([&](SceneLoad& context) { deferral.emplace(context.defer()); });
    failing->unloadFailure = "the unload broke";
    scenes.preload(failing, {}, [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, owner.getLifetime());
    ASSERT_TRUE(deferral.has_value());
    deferral->fail(core::AppError("the load broke"));
    fixture.frames(1);
    EXPECT_EQ(outcomes, (std::vector<scenes::Outcome>{scenes::Outcome::Dropped, scenes::Outcome::Failed}));
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the unload broke");
}

TEST_F(SceneManagerTest, UnloadsAFailedPreloadOnceWhenAListenerCancelsIt) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto broken = std::make_shared<test::RecordingScene>("broken", log);
    broken->loadMode = test::RecordingScene::Load::Deferred;
    scenes.preload(broken);
    const Connection listener = fixture.engine().getEvents().on<SceneManager::SceneLoadFailed>([&](const SceneManager::SceneLoadFailed&, EventBus::Event&) { scenes.cancelPreload(*broken); });

    broken->failLoad(core::AppError("broken cannot load"));
    fixture.frames(1);
    EXPECT_EQ(std::count(log.begin(), log.end(), "broken:unload"), 1);
    EXPECT_EQ(broken->getState(), Scene::State::Unloaded);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The change that takes the preloaded scene waits for the next update, so the clear finds the scene in both places.
TEST_F(SceneManagerTest, UnloadsAPreloadedSceneOnceWhenAClearDropsTheChangeThatTakesIt) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto level = std::make_shared<test::RecordingScene>("level", log);
    scenes.preload(level);
    ASSERT_EQ(level->getState(), Scene::State::Loaded);

    scenes.push(level);
    scenes.clear();
    EXPECT_EQ(log, (std::vector<std::string>{"level:load", "level:unload"}));
}

TEST_F(SceneManagerTest, LoadsThroughThePauseAndHaltsWithTheApp) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    SceneManager& scenes = engine.getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    // The game pause stops neither the transition nor the loading view, which run on real time.
    auto view = std::make_shared<RecordingView>(log);
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(game, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .loading = view});
    engine.setPaused(true);
    fixture.frames(4, 0.125);
    EXPECT_EQ(game->getState(), Scene::State::Loading);
    EXPECT_TRUE(scenes.isLoadingViewShown());

    // A halted app lets no time pass for the change, and its load settles once the app runs again.
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    ASSERT_TRUE(engine.isHalted());
    game->completeLoad();
    const int updates = view->updates;
    fixture.frames(3, 0.125);
    EXPECT_EQ(game->getState(), Scene::State::Loading);
    EXPECT_EQ(view->updates, updates);
    engine.handleEvent({.type = platform::Event::Type::Resumed});
    fixture.frames(4, 0.125);
    EXPECT_EQ(game->getState(), Scene::State::Entering);
    EXPECT_FALSE(scenes.isLoadingViewShown());
    fixture.frames(3, 0.125);
    EXPECT_EQ(game->getState(), Scene::State::Active);
    EXPECT_EQ(game->updates, 0);
}

TEST_F(SceneManagerTest, FocusLossHaltsTheCoverAndTheLoadingDelay) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    engine.setLifecycle({.halt = AppConfig::Lifecycle::Halt::Inactive});
    SceneManager& scenes = engine.getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    // The cover stands still while the app is halted, and the first frame back takes no time.
    auto effect = std::make_shared<test::RecordingEffect>(0.5F, 0.5F);
    scenes.replace(std::make_shared<test::RecordingScene>("game", log), {.transition = {.duration = 1.0F, .effect = effect}});
    fixture.frames(3, 0.25);
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    fixture.frames(4, 0.25);
    EXPECT_EQ(effect->progresses.back(), 0.25F);
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    fixture.frames(1, 0.25);
    EXPECT_EQ(effect->progresses.back(), 0.25F);
    fixture.frames(4, 0.25);
    EXPECT_FALSE(scenes.isTransitioning());

    // The delay of a loading view counts real time only while the app runs.
    auto view = std::make_shared<RecordingView>(log);
    auto slow = std::make_shared<test::RecordingScene>("slow", log);
    slow->loadMode = test::RecordingScene::Load::Deferred;
    scenes.replace(slow, {.transition = {.duration = 0.5F, .effect = std::make_shared<test::RecordingEffect>(0.0F, 1.0F)}, .loading = view, .loadingDelay = 0.3F});
    fixture.frames(1, 0.2);
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    fixture.frames(5, 0.2);
    EXPECT_FALSE(scenes.isLoadingViewShown());
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    fixture.frames(2, 0.2);
    EXPECT_TRUE(scenes.isLoadingViewShown());
}

TEST_F(SceneManagerTest, StoppingTheEngineDuringALoadUnloadsEveryScene) {
    std::vector<std::string> log;
    auto game = std::make_shared<test::RecordingScene>("game", log);
    game->loadMode = test::RecordingScene::Load::Deferred;
    auto spare = std::make_shared<test::RecordingScene>("spare", log);
    spare->loadMode = test::RecordingScene::Load::Deferred;
    {
        test::EngineFixture fixture;
        SceneManager& scenes = fixture.engine().getService<SceneManager>();
        scenes.push(std::make_shared<test::RecordingScene>("menu", log));
        fixture.frames(1);
        scenes.replace(game, {.transition = graphics2d::SceneTransition2D::fade(0.5F), .loading = std::make_shared<RecordingView>(log)});
        scenes.preload(spare);
        fixture.frames(4, 0.125);
        log.clear();
    }

    EXPECT_EQ(log, (std::vector<std::string>{"view:exit", "spare:unload", "game:unload"}));
    EXPECT_EQ(game->getState(), Scene::State::Unloaded);

    // A deferral that finishes after the engine is gone changes nothing.
    game->completeLoad();
    spare->failLoad(core::AppError("too late"));
    EXPECT_EQ(game->getState(), Scene::State::Unloaded);
}

// A change and a preload whose owner ended run no completion, whether they end on their own or the engine drops them, while the completion of an owner that lives runs.
TEST_F(SceneManagerTest, RunsNoCompletionOfAnOwnerThatEnded) {
    std::vector<std::string> log;
    std::vector<std::string> completed;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    LifetimeSource ended;
    const LifetimeSource kept;
    auto spare = std::make_shared<test::RecordingScene>("spare", log);
    spare->loadMode = test::RecordingScene::Load::Deferred;
    scenes.preload(spare, {}, [&](const SceneManager::Result&) { completed.emplace_back("preload"); }, ended.getLifetime());
    scenes.push(std::make_shared<test::RecordingScene>("menu", log), {.completion = [&](const SceneManager::Result&) { completed.emplace_back("ended push"); }, .owner = ended.getLifetime()});
    scenes.push(std::make_shared<test::RecordingScene>("game", log), {.completion = [&](const SceneManager::Result&) { completed.emplace_back("kept push"); }, .owner = kept.getLifetime()});
    scenes.pop({}, [&](const SceneManager::Result&) { completed.emplace_back("ended pop"); }, ended.getLifetime());
    ended.end();

    fixture.frames(3);
    scenes.clear();
    EXPECT_EQ(completed, std::vector<std::string>{"kept push"});
}

TEST_F(SceneManagerTest, ClearingDropsPendingChangesAndEndsConnections) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    SceneManager& scenes = engine.getService<SceneManager>();
    const LifetimeSource owner;
    auto scene = std::make_shared<test::RecordingScene>("scene", log);
    scenes.push(scene);
    fixture.frames(1);

    Signal<> signal;
    int calls = 0;
    const Connection listened = scene->listen(signal, [&] { ++calls; });
    std::vector<std::string> events;
    engine.getEvents().on<SceneManager::SceneExited>([&events](const SceneManager::SceneExited& exited, EventBus::Event&) { events.push_back(std::string("sceneExited") + (exited.scene != nullptr ? " scene" : "")); });
    engine.getEvents().on<SceneManager::SceneUnloaded>([&events](const SceneManager::SceneUnloaded& unloaded, EventBus::Event&) { events.push_back(std::string("sceneUnloaded") + (unloaded.scene != nullptr ? " scene" : "")); });
    engine.getEvents().on<SceneManager::SceneEntered>([&events](const SceneManager::SceneEntered& entered, EventBus::Event&) { events.push_back(std::string("sceneEntered") + (entered.scene != nullptr ? " scene" : "")); });

    std::vector<scenes::Outcome> outcomes;
    auto spare = std::make_shared<test::RecordingScene>("spare", log);
    spare->loadMode = test::RecordingScene::Load::Deferred;
    scenes.preload(spare, {}, [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, owner.getLifetime());
    scenes.push(std::make_shared<test::RecordingScene>("dropped", log), {.transition = graphics2d::SceneTransition2D::fade(1.0F), .completion = [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, .owner = owner.getLifetime()});
    scenes.pop({}, [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, owner.getLifetime());
    signal.emit();
    scenes.clear();
    signal.emit();
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(listened.isConnected());
    EXPECT_EQ(spare->getState(), Scene::State::Unloaded);
    EXPECT_EQ(outcomes, (std::vector<scenes::Outcome>{scenes::Outcome::Dropped, scenes::Outcome::Dropped, scenes::Outcome::Dropped}));
    EXPECT_EQ(events, (std::vector<std::string>{"sceneExited scene", "sceneUnloaded scene", "sceneUnloaded scene"}));
}

TEST_F(SceneManagerTest, ProcessModesInheritDownTheStack) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    SceneManager& scenes = engine.getService<SceneManager>();
    auto game = std::make_shared<test::RecordingScene>("game", log);
    auto menu = std::make_shared<test::RecordingScene>("menu", log, true, ProcessMode::WhenPaused);
    auto settings = std::make_shared<test::RecordingScene>("settings", log);
    scenes.push(game);
    scenes.push(menu);
    scenes.push(settings);
    fixture.frames(1);
    EXPECT_EQ(scenes.getProcessMode(0), ProcessMode::Pausable);
    EXPECT_EQ(scenes.getProcessMode(1), ProcessMode::WhenPaused);
    EXPECT_EQ(scenes.getProcessMode(2), ProcessMode::WhenPaused);

    // The settings scene inherits the mode of the menu, so it only runs and takes input while the game is paused.
    const int before = settings->updates;
    fixture.frames(1);
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A});
    EXPECT_EQ(settings->updates, before);
    EXPECT_EQ(std::ranges::count(log, "settings:event"), 0);
    log.clear();
    engine.setPaused(true);
    fixture.frames(1);
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::B});
    EXPECT_EQ(settings->updates, before + 1);
    EXPECT_EQ(log, (std::vector<std::string>{"game:paused", "menu:unpaused", "settings:unpaused", "settings:event"}));

    // Scenes that run in both pause states, or in neither, hear nothing when the pause changes.
    scenes.push(std::make_shared<test::RecordingScene>("overlay", log, true, ProcessMode::Always));
    scenes.push(std::make_shared<test::RecordingScene>("frozen", log, true, ProcessMode::Disabled));
    fixture.frames(1);
    log.clear();
    engine.setPaused(false);
    EXPECT_EQ(log, (std::vector<std::string>{"game:unpaused", "menu:paused", "settings:paused"}));
}

// A scene that fades in is on the screen already, so a press reaches it before the effect ends.
TEST_F(SceneManagerTest, ASceneHearsTheInputWhileACoveringEffectRevealsIt) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    engine.getService<input::ActionMaps>().getDefault()->load(Json::parse(R"({"actions": [{"name": "jump", "type": "button", "bindings": ["key:space"]}]})"));
    SceneManager& scenes = engine.getService<SceneManager>();
    scenes.push(std::make_shared<test::RecordingScene>("menu", log));
    fixture.frames(1);

    scenes.push(std::make_shared<test::RecordingScene>("game", log), {.transition = graphics2d::SceneTransition2D::fade(1.0F)});
    fixture.frames(1, 0.25);
    EXPECT_TRUE(scenes.isInputBlocked());
    fixture.frames(3, 0.25);
    ASSERT_TRUE(scenes.isTransitioning());
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Space});
    fixture.frames(1, 0.01);
    EXPECT_TRUE(scenes.isTransitioning());
    EXPECT_TRUE(engine.getService<input::ActionMaps>().getDefault()->isPressed("jump"));
}

TEST_F(SceneManagerTest, ChangesHoldInputBack) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    engine.getService<input::ActionMaps>().getDefault()->load(Json::parse(R"({"actions": [{"name": "jump", "type": "button", "bindings": ["key:space"]}]})"));
    engine.getService<SceneManager>().push(std::make_shared<test::RecordingScene>("scene", log));
    fixture.frames(1);

    SceneManager::Transition transition = graphics2d::SceneTransition2D::fade(1.0F);
    engine.getService<SceneManager>().push(std::make_shared<test::RecordingScene>("next", log), {.transition = transition});
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Space});
    fixture.frames(1);
    EXPECT_FALSE(engine.getService<input::ActionMaps>().getDefault()->isDown("jump"));
    EXPECT_EQ(std::count(log.begin(), log.end(), "scene:event"), 0);

    // A key still held when the change ends counts as pressed only after it is released and pressed again.
    fixture.frames(60);
    ASSERT_FALSE(engine.getService<SceneManager>().isInputBlocked());
    fixture.frames(1);
    EXPECT_FALSE(engine.getService<input::ActionMaps>().getDefault()->isDown("jump"));
    engine.handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::Space});
    fixture.frames(1);

    transition.blockInput = false;
    engine.getService<SceneManager>().pop(transition);
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::Space});
    fixture.frames(1);
    EXPECT_TRUE(engine.getService<input::ActionMaps>().getDefault()->isPressed("jump"));
}

TEST_F(SceneManagerTest, EasesTransitionsOnRealTime) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    engine.getClock().setTimeScale(0.0);
    engine.setPaused(true);
    SceneManager::Transition transition = graphics2d::SceneTransition2D::fade(1.0F);
    transition.ease = math::EasingCurve(math::Easing::Type::QuadIn);
    engine.getService<SceneManager>().push(std::make_shared<test::RecordingScene>("menu", log), {.transition = transition});

    // With quad in, the eased progress reaches the halfway switch at about 0.71 of the time.
    fixture.frames(4, 0.25);
    fixture.frames(1, 0.2);
    EXPECT_EQ(log, std::vector<std::string>{"menu:load"});
    fixture.frames(1, 0.05);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:load", "menu:enter"}));
    fixture.frames(2, 0.25);
    EXPECT_FALSE(engine.getService<SceneManager>().isTransitioning());
}

TEST_F(SceneManagerTest, ShortensOrSkipsTransitionsUnderReducedMotion) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    fixture.device().setAccessibilitySettings({.reducedMotion = true});
    fixture.frames(1);
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    SceneManager::Transition skipped = graphics2d::SceneTransition2D::fade(1.0F);
    skipped.motionReduction = MotionReduction::Skip;
    scenes.push(std::make_shared<test::RecordingScene>("menu", log), {.transition = skipped});
    fixture.frames(1, 0.01);
    EXPECT_EQ(log, (std::vector<std::string>{"menu:load", "menu:enter", "menu:enterTransitionFinished"}));
    EXPECT_FALSE(scenes.isTransitioning());

    // A shortened fade of a second switches at the middle of its quarter of a second.
    SceneManager::Transition shortened = graphics2d::SceneTransition2D::fade(1.0F);
    shortened.motionReduction = MotionReduction::Shorten;
    scenes.push(std::make_shared<test::RecordingScene>("map", log), {.transition = shortened});
    fixture.frames(3, 0.1);
    EXPECT_EQ(log.back(), "map:load");
    fixture.frames(1, 0.05);
    EXPECT_EQ(log.back(), "map:enter");
    fixture.frames(2, 0.15);
    EXPECT_FALSE(scenes.isTransitioning());

    // Transitions that keep their motion play as they are.
    scenes.push(std::make_shared<test::RecordingScene>("shop", log), {.transition = graphics2d::SceneTransition2D::fade(1.0F)});
    fixture.frames(2, 0.2);
    EXPECT_EQ(log.back(), "shop:load");
    EXPECT_TRUE(scenes.isTransitioning());
}

TEST_F(SceneManagerTest, CustomEffectsChooseWhereTheyCoverTheScreen) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    auto effect = std::make_shared<test::RecordingEffect>(0.25F, 0.25F);
    fixture.engine().getService<SceneManager>().push(std::make_shared<test::RecordingScene>("level", log), {.transition = {.duration = 1.0F, .effect = effect}});

    fixture.frames(3, 0.2);
    EXPECT_EQ(log, std::vector<std::string>{"level:load"});
    fixture.frames(1, 0.2);
    EXPECT_EQ(log.back(), "level:enter");
    fixture.frames(5, 0.2);
    EXPECT_EQ(log.back(), "level:enterTransitionFinished");
    ASSERT_EQ(effect->progresses.size(), 7U);
    EXPECT_NEAR(effect->progresses.front(), 0.0F, 1e-5F);
    EXPECT_NEAR(effect->progresses.back(), 0.8F, 1e-5F);
    EXPECT_THROW(fixture.engine().getService<SceneManager>().push(std::make_shared<test::RecordingScene>("other", log), {.transition = {.duration = 1.0F}}), std::invalid_argument);
    EXPECT_THROW(fixture.engine().getService<SceneManager>().push(std::make_shared<test::RecordingScene>("other", log), {.loadingDelay = -1.0F}), std::invalid_argument);
}

TEST_F(SceneManagerTest, PopsToLevelsAndListsTheStack) {
    std::vector<std::string> log;
    std::vector<scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    auto root = std::make_shared<test::RecordingScene>("root", log);
    scenes.push(root);
    scenes.push(std::make_shared<test::RecordingScene>("a", log));
    scenes.push(std::make_shared<test::RecordingScene>("b", log));
    scenes.push(std::make_shared<test::RecordingScene>("c", log));
    fixture.frames(1);
    EXPECT_EQ(scenes.size(), 4U);
    EXPECT_EQ(&scenes.at(0), root.get());
    EXPECT_EQ(scenes.find(*root), 0U);
    EXPECT_THROW(static_cast<void>(scenes.at(4)), std::out_of_range);
    std::size_t visited = 0;
    for (const std::shared_ptr<Scene>& scene : scenes) {
        visited += scene ? 1U : 0U;
    }

    EXPECT_EQ(visited, 4U);

    log.clear();
    scenes.popTo(2);
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"c:exitTransitionStarted", "c:exit", "c:unload", "b:exit", "b:unload", "a:uncovered", "a:enterTransitionFinished"}));

    // A pop that changes nothing ends without hooks.
    log.clear();
    scenes.popTo(5, {}, [&](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, owner.getLifetime());
    scenes.popToRoot();
    fixture.frames(1);
    EXPECT_EQ(scenes.size(), 1U);
    EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Completed});
    EXPECT_EQ(log, (std::vector<std::string>{"a:exitTransitionStarted", "a:exit", "a:unload", "root:uncovered", "root:enterTransitionFinished"}));
    EXPECT_FALSE(scenes.find(*std::make_shared<test::RecordingScene>("other", log)).has_value());

    // A scene can be on the stack only once.
    scenes.push(root);
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The scene is already on the stack.");
}

TEST_F(SceneManagerTest, PopsWithLeavingScenesAndClearsThem) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    auto base = std::make_shared<test::RecordingScene>("base", log);
    auto overlay = std::make_shared<test::RecordingScene>("overlay", log, true);
    scenes.push(base);
    scenes.push(overlay);
    fixture.frames(1);
    const int rendered = base->renders;

    // The base shows in both images while the overlay leaves on top of it in the outgoing one.
    scenes.pop({.duration = 1.0F, .effect = std::make_shared<test::RecordingEffect>(0.0F, 1.0F)});
    log.clear();
    fixture.frames(1, 0.25);
    EXPECT_EQ(log, (std::vector<std::string>{"overlay:exitTransitionStarted", "base:uncovered"}));
    EXPECT_EQ(base->renders, rendered + 2);
    EXPECT_EQ(overlay->renders, rendered + 1);

    scenes.clear();
    EXPECT_EQ(log, (std::vector<std::string>{"overlay:exitTransitionStarted", "base:uncovered", "base:exit", "base:unload", "overlay:exit", "overlay:unload"}));
    fixture.frames(1);
    EXPECT_EQ(overlay->renders, rendered + 1);
    EXPECT_EQ(fixture.engine().getFrameComposer().getStats().passes, 1U);
}

// Every step of a change runs hooks and listeners that may clear the stack, which drops the change, so no step goes on with a change that is gone.
TEST_F(SceneManagerTest, DropsAChangeWhoseHookOrListenerClearedTheStack) {
    struct Case {
        std::string_view trigger;
        bool push = false;
        bool covering = true;
        bool keepCurrent = false;
        bool failing = false;
    };
    // clang-format off
    const std::vector<Case> cases{
        {.trigger = "sceneLoading"},
        {.trigger = "menu:exitTransitionStarted"},
        {.trigger = "sceneExitTransitionStarted"},
        {.trigger = "transitionOutFinished"},
        {.trigger = "menu:exit"},
        {.trigger = "menu:exit", .keepCurrent = true},
        {.trigger = "sceneLoaded"},
        {.trigger = "game:enter"},
        {.trigger = "transitionInFinished"},
        {.trigger = "sceneLoadFailed", .failing = true},
        {.trigger = "menu:uncovered", .push = true, .failing = true},
        {.trigger = "sceneLoadFailed", .push = true, .failing = true},
        {.trigger = "menu:exitTransitionStarted", .covering = false},
        {.trigger = "sceneExitTransitionStarted", .covering = false},
    };
    // clang-format on

    for (const Case& entry : cases) {
        const std::string label = std::string(entry.trigger) + (entry.push ? " of a push" : " of a replace") + (entry.covering ? "" : " without a transition") + (entry.keepCurrent ? " that keeps the current scene" : "") + (entry.failing ? " that fails to load" : "");
        std::vector<std::string> log;
        bool cleared = false;
        std::vector<scenes::Outcome> outcomes;
        test::EngineFixture fixture;
        SceneManager& scenes = fixture.engine().getService<SceneManager>();
        const LifetimeSource owner;
        auto menu = std::make_shared<test::RecordingScene>("menu", log);
        auto game = std::make_shared<test::RecordingScene>("game", log);
        game->loadMode = test::RecordingScene::Load::Deferred;
        scenes.push(menu);
        fixture.frames(1);

        // clang-format off
        const auto clearOn = [&cleared, &scenes, &entry](std::string_view trigger) {
            if (trigger == entry.trigger && !cleared) {
                cleared = true;
                scenes.clear();
            }
        };
        // clang-format on

        menu->onHook = clearOn;
        game->onHook = clearOn;
        ScopedConnection listener;
        if (const TypeDescriptor* type = fixture.engine().getTypes().findEvent(entry.trigger)) {
            listener = ScopedConnection(fixture.engine().getEvents().on(*type, [&clearOn, &entry](EventBus::Event&) { clearOn(entry.trigger); }));
        }

        const SceneManager::Options options{.transition = entry.covering ? graphics2d::SceneTransition2D::fade(0.5F) : SceneManager::Transition{}, .unloadBeforeLoad = !entry.keepCurrent, .completion = [&outcomes](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, .owner = owner.getLifetime()};
        if (entry.push) {
            scenes.push(game, options);
        } else {
            scenes.replace(game, options);
        }

        // The cover takes two frames after the two that start it, and the load of the game ends during the hold.
        fixture.frames(4, 0.125);

        if (game->deferral && entry.failing) {
            game->failLoad(core::AppError("the game cannot load"));
        } else if (game->deferral) {
            game->completeLoad();
        }

        fixture.frames(6, 0.125);
        EXPECT_TRUE(cleared) << label;
        EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Dropped}) << label;
        EXPECT_TRUE(scenes.empty()) << label;
        EXPECT_EQ(menu->getState(), Scene::State::Unloaded) << label;
        EXPECT_NE(game->getState(), Scene::State::Active) << label;
        EXPECT_EQ(fixture.engine().getError(), nullptr) << label;

        // Nothing of the dropped change holds the queue back.
        auto next = std::make_shared<test::RecordingScene>("next", log);
        scenes.push(next);
        fixture.frames(1);
        EXPECT_EQ(next->getState(), Scene::State::Active) << label;
    }
}

TEST_F(SceneManagerTest, TellsThePauseOnlyToScenesStillOnTheStack) {
    std::vector<std::string> log;
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    SceneManager& scenes = engine.getService<SceneManager>();
    auto game = std::make_shared<test::RecordingScene>("game", log);
    auto hud = std::make_shared<test::RecordingScene>("hud", log, true);
    scenes.push(game);
    scenes.push(hud);
    fixture.frames(1);

    // clang-format off
    game->onHook = [&scenes](const std::string& entry) {
        if (entry == "game:paused") {
            scenes.clear();
        }
    };
    // clang-format on

    log.clear();
    engine.setPaused(true);
    EXPECT_EQ(log, (std::vector<std::string>{"game:paused", "hud:exit", "hud:unload", "game:exit", "game:unload"}));
    EXPECT_TRUE(scenes.empty());
}

TEST_F(SceneManagerTest, ScenesThatFailToLeaveStillUnloadAndRaiseTheFirstFailure) {
    struct Case {
        std::vector<std::string> failing;
        bool keepCurrent = false;
        std::string_view error;
    };
    // clang-format off
    const std::vector<Case> cases{
        {.failing = {"menu:exit", "menu:unload"}, .error = "menu:exit failed"},
        {.failing = {"menu:unload"}, .error = "menu:unload failed"},
        {.failing = {"menu:exit"}, .keepCurrent = true, .error = "menu:exit failed"},
    };
    // clang-format on

    for (const Case& entry : cases) {
        std::vector<std::string> log;
        test::EngineFixture fixture;
        SceneManager& scenes = fixture.engine().getService<SceneManager>();
        auto menu = std::make_shared<test::RecordingScene>("menu", log);
        scenes.push(menu);
        fixture.frames(1);
        Signal<> signal;
        const Connection listened = menu->listen(signal, [] {});

        // clang-format off
        menu->onHook = [&entry](const std::string& hook) {
            if (std::find(entry.failing.begin(), entry.failing.end(), hook) != entry.failing.end()) {
                throw core::AppError(hook + " failed");
            }
        };
        // clang-format on

        scenes.replace(std::make_shared<test::RecordingScene>("game", log), {.transition = graphics2d::SceneTransition2D::fade(0.5F), .unloadBeforeLoad = !entry.keepCurrent});
        fixture.frames(4, 0.125);
        ASSERT_NE(fixture.engine().getError(), nullptr) << entry.error;
        EXPECT_EQ(std::string_view(fixture.engine().getError()->what()), entry.error);
        EXPECT_EQ(menu->getState(), Scene::State::Unloaded) << entry.error;
        EXPECT_FALSE(listened.isConnected()) << entry.error;
    }
}

TEST_F(SceneManagerTest, ASceneThatClearsTheStackWhileItRendersEndsTheTransition) {
    std::vector<std::string> log;
    std::vector<scenes::Outcome> outcomes;
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    const LifetimeSource owner;
    bool clearing = false;
    // clang-format off
    scenes.push(std::make_shared<test::DrawingScene>([&clearing](Engine& engine) {
        if (clearing) {
            engine.getService<SceneManager>().clear();
        }
    }));
    // clang-format on

    fixture.frames(1);

    // The effect would draw after the scene in the frame of the cover, when the change is already gone.
    auto effect = std::make_shared<test::RecordingEffect>(0.5F, 0.5F);
    scenes.replace(std::make_shared<test::RecordingScene>("game", log), {.transition = {.duration = 1.0F, .effect = effect}, .completion = [&outcomes](const SceneManager::Result& result) { outcomes.push_back(result.outcome); }, .owner = owner.getLifetime()});
    clearing = true;
    fixture.frames(1, 0.25);
    EXPECT_TRUE(effect->progresses.empty());
    EXPECT_EQ(outcomes, std::vector<scenes::Outcome>{scenes::Outcome::Dropped});
    EXPECT_TRUE(scenes.empty());
    EXPECT_FALSE(scenes.isTransitioning());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A scene overrides only the hooks it needs, and the connections added to its scope end when it unloads.
TEST_F(SceneManagerTest, EndsTheConnectionsInTheScopeOfASceneWhenItUnloads) {
    test::EngineFixture fixture;
    Engine& engine = fixture.engine();
    auto scene = std::make_shared<LoadScene>([](SceneLoad&) {});
    engine.getService<SceneManager>().push(scene);
    fixture.frames(1);
    Signal<> signal;
    int calls = 0;
    scene->getConnections().add(signal.connect([&calls] { ++calls; }));
    engine.setPaused(true);
    fixture.frames(1);
    engine.setPaused(false);
    fixture.frames(1);
    signal.emit();
    EXPECT_EQ(calls, 1);

    engine.getService<SceneManager>().pop();
    fixture.frames(1);
    signal.emit();
    EXPECT_EQ(calls, 1);
    EXPECT_TRUE(scene->getConnections().empty());
}

// A renderer names its effects, and the scene manager makes them by name until their connection or their owner ends, which frees the name for another effect.
TEST_F(SceneManagerTest, MakesTheEffectsThatRenderersNameUntilTheirConnectionOrOwnerEnds) {
    test::EngineFixture fixture;
    SceneManager& scenes = fixture.engine().getService<SceneManager>();
    std::vector<scenes::Direction> directions;
    // clang-format off
    const SceneManager::EffectFactory factory = [&directions](const TransitionEffect::Options& options) {
        directions.push_back(options.direction);
        return std::make_shared<test::RecordingEffect>(0.5F, 0.5F);
    };
    // clang-format on
    LifetimeSource owner;
    Connection band = scenes.addEffect("band", factory, owner.getLifetime());
    EXPECT_NE(scenes.makeEffect("band", {.direction = scenes::Direction::UpRight}), nullptr);
    EXPECT_EQ(directions, std::vector{scenes::Direction::UpRight});
    EXPECT_THROW(static_cast<void>(scenes.addEffect("band", factory)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(scenes.addEffect("", factory)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(scenes.addEffect("empty", {})), std::invalid_argument);

    band.setBlocked(true);
    EXPECT_EQ(scenes.makeEffect("band", {}), nullptr);
    band.setBlocked(false);

    owner.end();
    EXPECT_FALSE(band.isConnected());
    EXPECT_EQ(scenes.makeEffect("band", {}), nullptr);
    Connection again = scenes.addEffect("band", factory);
    EXPECT_NE(scenes.makeEffect("band", {}), nullptr);

    again.disconnect();
    EXPECT_EQ(scenes.makeEffect("band", {}), nullptr);
    EXPECT_EQ(directions.size(), 2U);
}

} // namespace haylen::core
