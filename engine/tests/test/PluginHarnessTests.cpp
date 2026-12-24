#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/LogClient.hpp"
#include "haylen/test/FakeCoreLog.hpp"
#include "haylen/test/PluginHarness.hpp"

namespace haylen::test {

class PluginHarnessTest : public testing::Test {
  protected:
    // A plugin that requires the log, writes to it when it starts and in every update, and fails the update of the frame that `failingFrame` names with a sentence.
    class Plugin final {
      public:
        static inline HaylenObject log{};
        static inline std::uint64_t failingFrame = std::numeric_limits<std::uint64_t>::max();

        static HaylenResult entry(const HaylenKernel*, HaylenPluginDefinition* definition) {
            requirement = {.service = text(HAYLEN_CORE_LOG_SERVICE), .flags = 0, .resolved = &log};
            hook = {};
            hook.stage = text("haylen.stage.update");
            hook.run = &Plugin::update;

            *definition = {};
            definition->contractVersion = HAYLEN_CONTRACT_VERSION;
            definition->id = text("counter");
            definition->requirements = &requirement;
            definition->requirementCount = 1;
            definition->stages = &hook;
            definition->stageCount = 1;
            definition->start = &Plugin::start;
            return HAYLEN_RESULT_OK;
        }

      private:
        static inline HaylenServiceRequirement requirement{};
        static inline HaylenStageHook hook{};

        static HaylenString text(std::string_view value) {
            return {value.data(), value.size()};
        }

        static HaylenResult start(void*, const HaylenKernel*, HaylenError*) {
            core::LogClient(log).write({.message = "The counter started."});
            return HAYLEN_RESULT_OK;
        }

        static HaylenResult update(void*, const HaylenStageContext* context, HaylenError* error) {
            if (context->frame == failingFrame) {
                error->write(error->user, text("The counter lost its count."), {});
                return HAYLEN_RESULT_FAILED;
            }

            const std::string message = "The counter counted frame " + std::to_string(context->frame) + ".";
            core::LogClient(log).write({.message = message});
            return HAYLEN_RESULT_OK;
        }
    };

    // A plugin of the process that writes to the log as its process launches and as each engine starts, and hooks the launch phases out of their order.
    class ProcessPlugin final {
      public:
        static HaylenResult entry(const HaylenKernel*, HaylenPluginDefinition* definition) {
            requirement = {.service = text(HAYLEN_CORE_LOG_SERVICE), .flags = 0, .resolved = &log};
            hooks[0] = {.phase = text("haylen.launch.ready"), .before = {}, .after = {}, .run = &ProcessPlugin::ready};
            hooks[1] = {.phase = text("haylen.launch.early"), .before = {}, .after = {}, .run = &ProcessPlugin::early};

            *definition = {};
            definition->contractVersion = HAYLEN_CONTRACT_VERSION;
            definition->scope = HAYLEN_PLUGIN_SCOPE_PROCESS;
            definition->id = text("launcher");
            definition->requirements = &requirement;
            definition->requirementCount = 1;
            definition->launchHooks = hooks.data();
            definition->launchHookCount = hooks.size();
            definition->startProcess = &ProcessPlugin::startProcess;
            definition->start = &ProcessPlugin::start;
            return HAYLEN_RESULT_OK;
        }

      private:
        static inline HaylenObject log{};
        static inline HaylenServiceRequirement requirement{};
        static inline std::array<HaylenLaunchHook, 2> hooks{};

        static HaylenString text(std::string_view value) {
            return {value.data(), value.size()};
        }

        static HaylenResult write(std::string_view message) {
            core::LogClient(log).write({.message = message});
            return HAYLEN_RESULT_OK;
        }

        static HaylenResult startProcess(void*, const HaylenKernel*, HaylenError*) {
            return write("The process started.");
        }

        static HaylenResult early(void*, const HaylenKernel*, HaylenError*) {
            return write("The early phase ran.");
        }

        static HaylenResult ready(void*, const HaylenKernel*, HaylenError*) {
            return write("The ready phase ran.");
        }

        static HaylenResult start(void*, const HaylenKernel*, HaylenError*) {
            return write("The engine started.");
        }
    };

    void SetUp() override {
        Plugin::failingFrame = std::numeric_limits<std::uint64_t>::max();
        log.answers.write = [this](const core::LogClient::Record& record) { messages.emplace_back(record.message); };
    }

    static std::string failureOf(const std::function<void()>& action) {
        try {
            action();
        } catch (const std::runtime_error& error) {
            return error.what();
        }
        return {};
    }

    FakeCoreLog log;
    std::vector<std::string> messages;
};

// The harness hands the plugin the objects of its services, starts it and runs its hooks as the frames of an engine.
TEST_F(PluginHarnessTest, StartsAPluginWithTheObjectsOfItsServicesAndRunsItsHooks) {
    PluginHarness harness(&Plugin::entry);
    harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
    harness.start();
    harness.run("haylen.stage.update");
    harness.run("haylen.stage.update");

    EXPECT_EQ(messages, (std::vector<std::string>{"The counter started.", "The counter counted frame 0.", "The counter counted frame 1."}));
    EXPECT_EQ(failureOf([&harness] { harness.run("haylen.stage.render"); }), "The plugin \"counter\" adds no hook to the stage \"haylen.stage.render\".");
}

// A required service without an object and a hook that fails end the test with the sentence that names the service or that the plugin wrote.
TEST_F(PluginHarnessTest, ReportsAMissingServiceAndTheSentenceOfAFailure) {
    PluginHarness missing(&Plugin::entry);
    EXPECT_EQ(failureOf([&missing] { missing.start(); }), "The plugin \"counter\" requires the service \"haylen.core.Log\", which the test provides no object of. Hand it one with \"provide\".");

    Plugin::failingFrame = 1;
    PluginHarness harness(&Plugin::entry);
    harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
    harness.start();
    harness.run("haylen.stage.update");
    EXPECT_EQ(failureOf([&harness] { harness.run("haylen.stage.update"); }), "The plugin \"counter\" failed in \"haylen.stage.update\" with the code -10: The counter lost its count.");
}

// A plugin of the process launches as in a process, its part of the process first and once, then the phases in their order and then the part of the engine.
TEST_F(PluginHarnessTest, LaunchesAPluginOfTheProcessBeforeItsEngineStarts) {
    PluginHarness harness(&ProcessPlugin::entry);
    harness.provide(HAYLEN_CORE_LOG_SERVICE, log.getObject());
    harness.launch("haylen.launch.ready");
    harness.start();

    EXPECT_EQ(messages, (std::vector<std::string>{"The process started.", "The early phase ran.", "The ready phase ran.", "The engine started."}));
    EXPECT_EQ(failureOf([&harness] { harness.launch("haylen.launch.platform"); }), "The plugin \"launcher\" adds no hook to the launch phase \"haylen.launch.platform\".");
}

} // namespace haylen::test
