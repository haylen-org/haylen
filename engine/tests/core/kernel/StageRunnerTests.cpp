#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <format>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHookProvider.hpp"
#include "haylen/core/StageHooksClient.hpp"
#include "haylen/core/StageHooksProvider.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// The hooks of a stage run in the order that their `before` and `after` give among the plugins of the engine, built-in or not, and otherwise in the order of the plugin set, and a stage that a plugin adds runs in its place with the hooks that other plugins give it.
class StageRunnerTest : public ::testing::Test {
  protected:
    // Writes its id into the log of the test in every stage it hooks, and adds the stages it declares.
    class Logger final : public Plugin {
      public:
        struct Hook {
            std::string stage;
            PluginDefinition::Order order;
        };
        struct Declared {
            std::string stage;
            std::string parent;
            PluginDefinition::Order order;
        };

        Logger(std::string name, std::vector<Hook> stageHooks, std::vector<std::string>& entries, std::vector<Declared> stages = {}) : id(std::move(name)), hooks(std::move(stageHooks)), declared(std::move(stages)), log(entries) {}

        void define(PluginDefinition& definition) override {
            definition.setId(id);
            definition.setName(id);
            for (const Declared& stage : declared) {
                definition.addStage(stage.stage, stage.parent, stage.order);
            }

            for (const Hook& hook : hooks) {
                definition.hook<&Logger::run>(hook.stage, hook.order);
            }
        }
        void run(Engine&, const StageContext&) {
            log.push_back(id);
        }

      private:
        std::string id;
        std::vector<Hook> hooks;
        std::vector<Declared> declared;
        std::vector<std::string>& log;
    };

    // Wraps the service that adds hooks and writes each hook that goes through it into the log of the test.
    class HooksWrapper final : public Plugin, public StageHooksProvider {
      public:
        explicit HooksWrapper(std::vector<std::string>& entries) : log(entries) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.wrapper");
            definition.wrap(StageHooksClient::kName, StageHooksProvider::getObject(), wrapped);
        }

        HaylenHandle add(std::string_view stage, const StageHooksClient::Placement& placement, StageHookClient hook, HaylenOwner owner) override {
            log.push_back(std::format("test.wrapper adds a hook of {}", placement.plugin));
            return StageHooksClient(wrapped).add(stage, placement, hook, owner);
        }

        void remove(HaylenHandle hook) override {
            StageHooksClient(wrapped).remove(hook);
        }

      private:
        std::vector<std::string>& log;
        HaylenObject wrapped{};
    };

    // A hook that the test adds while the app runs, which writes its name into the log of the test and then runs what the test gives it.
    class AddedLogger final : public StageHookProvider {
      public:
        AddedLogger(std::string name, std::vector<std::string>& entries, std::function<void()> then = {}) : id(std::move(name)), log(entries), after(std::move(then)) {}

        void run(const StageHookClient::Context&) override {
            log.push_back(id);
            if (after) {
                after();
            }
        }

      private:
        std::string id;
        std::vector<std::string>& log;
        std::function<void()> after;
    };

    // Chooses another language in the stage `preUpdate` of the frame that the test names, where the order of the test places it among the hooks of the localization plugin, which announces a change of the language in that stage.
    class Speaker final : public Plugin {
      public:
        explicit Speaker(PluginDefinition::Order value) : order(std::move(value)) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.speaker");
            definition.setName("Speaker");
            definition.hook<&Speaker::speak>(Stages::kPreUpdate, order);
        }
        void speak(Engine& engine, const StageContext& context) {
            if (!speaking || context.frame != *speaking) {
                return;
            }

            localization::Catalog& catalog = engine.getService<localization::Catalog>();
            catalog.add("pt", JsonReader(Json{{"hello", "Olá"}}, "locale/texts.json"));
            catalog.setLanguage("pt");
        }

        std::optional<std::uint64_t> speaking;

      private:
        PluginDefinition::Order order;
    };

    // Starts an engine whose app adds the plugins after the built-in plugins, in their order.
    [[nodiscard]] static std::unique_ptr<test::EngineFixture> start(std::vector<std::unique_ptr<Plugin>> added) {
        auto plugins = std::make_shared<std::vector<std::unique_ptr<Plugin>>>(std::move(added));
        // clang-format off
        return std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, std::make_unique<test::TestApplication>(nullptr, [plugins](PluginSet& set) {
            for (std::unique_ptr<Plugin>& plugin : *plugins) {
                set.add(std::move(plugin));
            }
        }));
        // clang-format on
    }

    // The frame in which the localization plugin announced the language that the speaker chose in the frame after the first, by the order that the speaker takes.
    [[nodiscard]] static std::uint64_t findAnnouncedFrame(PluginDefinition::Order order) {
        auto made = std::make_unique<Speaker>(std::move(order));
        Speaker& speaker = *made;
        test::EngineFixture app({}, std::make_unique<test::TestApplication>(nullptr, [&made](PluginSet& set) { set.add(std::move(made)); }));
        std::optional<std::uint64_t> announced;
        Engine& engine = app.engine();
        const TypeDescriptor* changed = engine.getTypes().find(localization::CatalogsClient::LanguageChanged::kName);
        EXPECT_NE(changed, nullptr);
        if (changed == nullptr) {
            return 0;
        }

        const ScopedConnection listening(engine.getEvents().on(*changed, [&announced, &engine](EventBus::Event&) { announced = engine.getClock().getFrameIndex(); }));
        app.frames(1);
        speaker.speaking = engine.getClock().getFrameIndex() + 1;
        app.frames(3);
        EXPECT_TRUE(announced.has_value());
        return announced.value_or(0) - *speaker.speaking;
    }

    // Expects the check of a set of the engine to fail with the problem, with a sentence that holds every text that the test names.
    static void expectProblem(const PluginSet& set, PluginSet::Error::Problem problem, std::initializer_list<std::string_view> texts) {
        try {
            set.check(PluginDefinition::Scope::Engine);
            FAIL() << "The set passed its check.";
        } catch (const PluginSet::Error& error) {
            EXPECT_EQ(error.getProblem(), problem) << error.what();
            for (const std::string_view text : texts) {
                EXPECT_NE(std::string_view(error.what()).find(text), std::string_view::npos) << error.what();
            }
        }
    }

    // Returns the result that a call of the contract failed with, or success.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static HaylenResult runNothing(void*, const HaylenStageContext*, HaylenError*) {
        return HAYLEN_RESULT_OK;
    }

    std::vector<std::string> log;
};

TEST_F(StageRunnerTest, RunsTheHooksOfAStageByTheirBeforeAndAfterAndThenByTheSet) {
    std::vector<std::unique_ptr<Plugin>> added;
    added.push_back(std::make_unique<Logger>("test.a", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {.before = {}, .after = {"test.b"}}}}, log));
    added.push_back(std::make_unique<Logger>("test.b", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log));
    added.push_back(std::make_unique<Logger>("test.c", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {.before = {"test.a"}, .after = {}}}}, log));
    added.push_back(std::make_unique<Logger>("test.d", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log));
    const std::unique_ptr<test::EngineFixture> app = start(std::move(added));

    app->frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"test.b", "test.c", "test.a", "test.d"}));
}

// The plugins of the app join the set after the built-in plugins, and a hook that names a built-in in its `before` runs ahead of it in the same frame.
TEST_F(StageRunnerTest, RunsAHookOfAPluginBeforeABuiltInThatItNames) {
    EXPECT_EQ(findAnnouncedFrame({}), 1U);
    EXPECT_EQ(findAnnouncedFrame({.before = {"haylen.localization"}, .after = {}}), 0U);
}

TEST_F(StageRunnerTest, RunsAStageThatAPluginAddsWithTheHooksOfOtherPlugins) {
    const std::vector<Logger::Declared> step{{.stage = "test.step", .parent = std::string(Stages::kUpdate), .order = {.before = {"test.late"}, .after = {}}}};
    std::vector<std::unique_ptr<Plugin>> added;
    added.push_back(std::make_unique<Logger>("test.late", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log));
    added.push_back(std::make_unique<Logger>("test.stepper", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log, step));
    added.push_back(std::make_unique<Logger>("test.listener", std::vector<Logger::Hook>{{.stage = "test.step", .order = {}}}, log));
    const std::unique_ptr<test::EngineFixture> app = start(std::move(added));

    app->frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"test.stepper", "test.listener", "test.late"}));
}

// A hook that a plugin adds while the app runs follows the other hooks of its plugin unless its `before` and `after` place it elsewhere, which moves only the hooks that its order needs, and it leaves with its owner, and a hook that leaves runs no more, also within the run of its stage.
TEST_F(StageRunnerTest, PlacesTheHooksAddedWhileTheAppRunsAmongTheHooksOfThePlugins) {
    std::vector<std::unique_ptr<Plugin>> added;
    added.push_back(std::make_unique<Logger>("test.a", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log));
    added.push_back(std::make_unique<Logger>("test.b", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log));
    const std::unique_ptr<test::EngineFixture> app = start(std::move(added));
    Engine& engine = app->engine();
    const StageHooksClient hooks(engine.findObject(Names::intern(StageHooksClient::kName)));
    const LifetimesClient lifetimes(engine.findObject(Names::intern(LifetimesClient::kName)));
    ASSERT_TRUE(hooks.isPresent());
    ASSERT_TRUE(lifetimes.isPresent());

    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const std::array<HaylenString, 1> beforeA{ContractValues::toC("test.a")};
    AddedLogger early("test.early", log);
    AddedLogger late("test.a.late", log);
    hooks.add(Stages::kUpdate, {.plugin = "test.early", .before = beforeA, .after = {}, .next = nullptr}, early.getClient(), owner);
    HaylenHandle lateHandle = hooks.add(Stages::kUpdate, {.plugin = "test.a", .before = {}, .after = {}, .next = nullptr}, late.getClient(), test::Owners::make(engine));
    app->frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"test.early", "test.a", "test.a.late", "test.b"}));

    log.clear();
    lifetimes.end(owner);
    // clang-format off
    AddedLogger remover("test.remover", log, [&hooks, &lateHandle] {
        if (lateHandle != 0) {
            hooks.remove(std::exchange(lateHandle, 0));
        }
    });
    // clang-format on
    hooks.add(Stages::kUpdate, {.plugin = "test.remover", .before = beforeA, .after = {}, .next = nullptr}, remover.getClient(), test::Owners::make(engine));
    app->frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{"test.remover", "test.a", "test.b", "test.remover", "test.a", "test.b"}));
}

// The scope stacks the wrappers over the services that each engine itself provides too, so the hooks that plugins add go through the wrapper.
TEST_F(StageRunnerTest, AddsHooksThroughAPluginThatWrapsTheServiceOfTheEngine) {
    std::vector<std::unique_ptr<Plugin>> added;
    added.push_back(std::make_unique<HooksWrapper>(log));
    const std::unique_ptr<test::EngineFixture> app = start(std::move(added));
    const StageHooksClient hooks(app->engine().findObject(Names::intern(StageHooksClient::kName)));
    ASSERT_TRUE(hooks.isPresent());

    AddedLogger wrapped("test.added", log);
    hooks.add(Stages::kUpdate, {.plugin = "test.added", .before = {}, .after = {}, .next = nullptr}, wrapped.getClient(), test::Owners::make(app->engine()));
    app->frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"test.wrapper adds a hook of test.added", "test.added"}));
}

TEST_F(StageRunnerTest, RefusesAHookAddedToAStageThatDoesNotExistOrAgainstTheOrder) {
    std::vector<std::unique_ptr<Plugin>> added;
    added.push_back(std::make_unique<Logger>("test.a", std::vector<Logger::Hook>{{.stage = std::string(Stages::kUpdate), .order = {}}}, log));
    const std::unique_ptr<test::EngineFixture> app = start(std::move(added));
    const StageHooksClient hooks(app->engine().findObject(Names::intern(StageHooksClient::kName)));
    ASSERT_TRUE(hooks.isPresent());

    AddedLogger refused("test.refused", log);
    const std::array<HaylenString, 1> aroundA{ContractValues::toC("test.a")};
    EXPECT_EQ(resultOf([&] { hooks.add("test.missing", {.plugin = "test.refused", .before = {}, .after = {}, .next = nullptr}, refused.getClient(), test::Owners::make(app->engine())); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { hooks.add(Stages::kUpdate, {.plugin = "test.refused", .before = aroundA, .after = aroundA, .next = nullptr}, refused.getClient(), test::Owners::make(app->engine())); }), HAYLEN_RESULT_INVALID);

    app->frames(1);
    EXPECT_EQ(log, std::vector<std::string>{"test.a"});
}

TEST_F(StageRunnerTest, RefusesAnOrderThatContradictsItself) {
    Kernel kernel;
    PluginSet set(kernel);
    // clang-format off
    set.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.first");
        definition.hook(Stages::kUpdate, &StageRunnerTest::runNothing, {.before = {"test.second"}, .after = {}});
    }));
    set.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.second");
        definition.hook(Stages::kUpdate, &StageRunnerTest::runNothing, {.before = {"test.first"}, .after = {}});
    }));
    // clang-format on
    expectProblem(set, PluginSet::Error::Problem::Cycle, {"\"test.first\"", "\"test.second\"", "\"haylen.stage.update\""});
}

TEST_F(StageRunnerTest, RefusesAStageAddedTwiceOrInsideAStageThatDoesNotExist) {
    Kernel kernel;
    PluginSet twice(kernel);
    // clang-format off
    twice.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.first");
        definition.addStage("test.step", Stages::kFixedUpdate);
    }));
    twice.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.second");
        definition.addStage("test.step", Stages::kUpdate);
    }));
    // clang-format on
    expectProblem(twice, PluginSet::Error::Problem::Stage, {"\"test.first\"", "\"test.second\"", "\"test.step\""});

    PluginSet orphan(kernel);
    // clang-format off
    orphan.add(std::make_unique<test::DefinedPlugin>([](PluginDefinition& definition) {
        definition.setId("test.orphan");
        definition.addStage("test.step", "test.missing");
    }));
    // clang-format on
    expectProblem(orphan, PluginSet::Error::Problem::Stage, {"\"test.orphan\"", "\"test.step\"", "\"test.missing\""});
}

} // namespace haylen::core
