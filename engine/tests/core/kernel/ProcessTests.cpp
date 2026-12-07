#include <gtest/gtest.h>

#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "support/DefinedPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// A plugin of the process starts once and outlives every engine of the process, while its part of the engine starts with each engine, and what it publishes before any engine runs reaches the first one.
class ProcessTest : public ::testing::Test {
  protected:
    // The event that the plugin of the process publishes when it starts, with the number of its starts.
    struct ClockStarted {
        int starts = 0;

        static void describe(TypeBuilder<ClockStarted>& type) {
            type.name("ClockStarted").category(TypeDescriptor::Category::Event).field<&ClockStarted::starts>("starts");
        }
    };

    // A plugin of the process that provides a service of its own and counts the starts of its two parts.
    class Clock final : public Plugin {
      public:
        static constexpr std::string_view kClockService = "test.Clock";

        void define(PluginDefinition& definition) override {
            definition.setId("test.clock");
            definition.setScope(PluginDefinition::Scope::Process);
            definition.provide(kClockService, {&kTable, this});
        }

        void startProcess(Kernel& kernel) override {
            ++processStarts;
            kernel.publish(ClockStarted{.starts = processStarts});
        }

        void start(Engine& engine) override {
            ++engineStarts;
            engine.getTypes().add<ClockStarted>();
        }

        void stop(Engine&) override {
            ++engineStops;
        }

        int processStarts = 0;
        int engineStarts = 0;
        int engineStops = 0;

      private:
        static constexpr int kTable = 0;
    };

    // The options of a fixture whose process runs the clock, which the test then reaches through `clock`.
    [[nodiscard]] test::EngineFixture::Options withClock() {
        // clang-format off
        return {.processPlugins = [this](PluginSet& set) {
            auto plugin = std::make_unique<Clock>();
            clock = plugin.get();
            set.add(std::move(plugin));
        }};
        // clang-format on
    }

    // A plugin of the engine that requires the service of the clock.
    [[nodiscard]] static std::unique_ptr<Plugin> makeWatcher(HaylenObject& resolved) {
        // clang-format off
        return std::make_unique<test::DefinedPlugin>([&resolved](PluginDefinition& definition) {
            definition.setId("test.watch");
            definition.require(Clock::kClockService, resolved);
        });
        // clang-format on
    }

    Clock* clock = nullptr;
};

TEST_F(ProcessTest, StartsAPluginOfTheProcessOnceAcrossRestarts) {
    test::EngineFixture fixture({}, nullptr, withClock());
    ASSERT_NE(clock, nullptr);

    fixture.restart();
    fixture.restart();
    fixture.restart();

    EXPECT_EQ(clock->processStarts, 1);
    EXPECT_EQ(clock->engineStarts, 4);
    EXPECT_EQ(clock->engineStops, 3);
}

TEST_F(ProcessTest, DeliversWhatThePluginPublishedBeforeAnyEngineToTheFirstEngine) {
    test::EngineFixture fixture({}, nullptr, withClock());
    std::vector<int> heard;
    const Connection listener = fixture.engine().getEvents().on<ClockStarted>([&heard](const ClockStarted& started, EventBus::Event&) { heard.push_back(started.starts); });

    fixture.frames(2);

    EXPECT_EQ(heard, std::vector<int>{1});
}

TEST_F(ProcessTest, GivesAPluginOfTheEngineTheServiceOfAPluginOfTheProcess) {
    HaylenObject resolved{};
    auto application = std::make_unique<test::TestApplication>(nullptr, [&resolved](PluginSet& set) { set.add(makeWatcher(resolved)); });

    test::EngineFixture fixture({}, std::move(application), withClock());

    EXPECT_EQ(resolved.self, clock);
}

} // namespace haylen::core
