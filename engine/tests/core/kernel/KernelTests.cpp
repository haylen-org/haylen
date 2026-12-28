#include <gtest/gtest.h>

#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/LogClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginParametersClient.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/ProcessClient.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The kernel starts the plugins of the process once, runs each launch phase once and in order, lets a plugin end the process only while it launches, and stops the plugins in reverse order.
class KernelTest : public ::testing::Test {
  protected:
    // A plugin of the process that writes each of its steps into the record of the test, and asks to end the process in the step that the test names.
    class Recorder final : public Plugin {
      public:
        Recorder(std::string pluginId, std::vector<std::string>& record, PluginDefinition::Order order) : id(std::move(pluginId)), steps(record), earlyOrder(std::move(order)) {}

        void define(PluginDefinition& definition) override {
            definition.setId(id);
            definition.setScope(PluginDefinition::Scope::Process);
            definition.require(ProcessClient::kName, process);
            definition.hookLaunch<&Recorder::early>(PluginDefinition::kEarly, earlyOrder);
            definition.hookLaunch<&Recorder::platform>(PluginDefinition::kPlatform);
            definition.hookLaunch<&Recorder::ready>(PluginDefinition::kReady);
        }

        void startProcess(Kernel&) override {
            record("startProcess");
        }
        void stopProcess(Kernel&) override {
            record("stopProcess");
        }
        void early(Kernel&) {
            record("early");
        }
        void platform(Kernel&) {
            record("platform");
        }
        void ready(Kernel&) {
            record("ready");
        }

        // The step that asks to end the process through the service `haylen.core.Process`, as a plugin of any language does.
        std::string exitIn;

      private:
        void record(std::string_view step) {
            steps.push_back(std::format("{} {}", id, step));
            if (step == exitIn) {
                ProcessClient(process).exit(3, "The test ends the process.");
            }
        }

        std::string id;
        std::vector<std::string>& steps;
        PluginDefinition::Order earlyOrder;
        HaylenObject process{};
    };

    // Adds a recorder whose hook of the early phase takes the order.
    Recorder& add(std::string id, PluginDefinition::Order early = {}) {
        auto plugin = std::make_unique<Recorder>(std::move(id), steps, std::move(early));
        Recorder& added = *plugin;
        set.add(std::move(plugin));
        return added;
    }

    std::vector<std::string> steps;
    Kernel kernel;
    PluginSet set{kernel};
};

// The hooks of a phase run by their before and after, and otherwise in the order of the plugins.
TEST_F(KernelTest, RunsEachLaunchPhaseOnceAndInOrder) {
    add("test.first");
    add("test.second", {.before = {"test.first"}, .after = {}});
    kernel.configure(std::move(set));

    kernel.launch(Kernel::Phase::Platform);
    kernel.launch(Kernel::Phase::Early);

    EXPECT_EQ(steps, (std::vector<std::string>{"test.first startProcess", "test.second startProcess", "test.second early", "test.first early", "test.first platform", "test.second platform"}));
    EXPECT_TRUE(kernel.isLaunched(Kernel::Phase::Platform));
    EXPECT_FALSE(kernel.isLaunched(Kernel::Phase::Ready));

    steps.clear();
    kernel.launch(Kernel::Phase::Ready);
    kernel.launch(Kernel::Phase::Ready);

    EXPECT_EQ(steps, (std::vector<std::string>{"test.first ready", "test.second ready"}));
}

TEST_F(KernelTest, EndsTheProcessThatAPluginEndsWhileItLaunches) {
    add("test.first").exitIn = "early";
    add("test.second");
    kernel.configure(std::move(set));

    kernel.launch(Kernel::Phase::Ready);

    ASSERT_TRUE(kernel.getExit().has_value());
    EXPECT_EQ(kernel.getExit()->status, 3);
    EXPECT_EQ(kernel.getExit()->reason, "The test ends the process.");
    EXPECT_EQ(steps, (std::vector<std::string>{"test.first startProcess", "test.second startProcess", "test.first early"}));
    EXPECT_FALSE(kernel.isLaunched(Kernel::Phase::Platform));
}

TEST_F(KernelTest, RefusesAnEndOfTheProcessOnceItLaunched) {
    add("test.first");
    kernel.configure(std::move(set));
    kernel.launch(Kernel::Phase::Ready);

    try {
        kernel.exit(1, "Too late.");
        FAIL() << "The kernel ended a process that launched.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "A plugin of the process ends the process only while the process launches, before its first engine.");
    }

    EXPECT_FALSE(kernel.getExit().has_value());
}

TEST_F(KernelTest, AnswersUnsupportedWhereTheSystemForbidsAnAppToEndItself) {
    add("test.first").exitIn = "platform";
    kernel.configure(std::move(set));
    kernel.refuseExit("The system of the test ends apps itself.");

    try {
        kernel.launch(Kernel::Phase::Ready);
        FAIL() << "The plugin ended the process.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_STREQ(error.what(), "The system of the test ends apps itself.");
    }

    EXPECT_FALSE(kernel.getExit().has_value());
}

// What an engine keeps for the process goes after the plugins of the process stopped, which may use it until then.
TEST_F(KernelTest, StopsThePluginsOfTheProcessInReverseOrderOnceBeforeItsLifetimeEnds) {
    add("test.first");
    add("test.second");
    kernel.configure(std::move(set));
    kernel.launch(Kernel::Phase::Ready);
    kernel.getLifetime().onEnd([this] { steps.emplace_back("lifetime"); });
    steps.clear();

    kernel.shutdown();
    kernel.shutdown();

    EXPECT_EQ(steps, (std::vector<std::string>{"test.second stopProcess", "test.first stopProcess", "lifetime"}));
}

// A plugin holds the engine through the service `haylen.core.Process` with a reason and an owner, the hold wakes the platform runtime on the thread of the call, the oldest hold that lasts names why the engine runs, and a hold ends with its owner.
TEST_F(KernelTest, HoldsTheEngineUntilTheOwnerOfTheHoldEnds) {
    const ProcessClient process(*kernel.getServices().find(ProcessClient::kName));
    const LifetimesClient lifetimes(*kernel.getServices().find(LifetimesClient::kName));
    EngineHolds& holds = kernel.getEngineHolds();
    int wakes = 0;
    holds.setWake([&wakes] { ++wakes; });
    EXPECT_FALSE(holds.isHeld());

    const HaylenOwner car = lifetimes.create({});
    const HaylenOwner companion = lifetimes.create({});
    process.holdEngine("car", car);
    process.holdEngine("companion", companion);
    EXPECT_EQ(wakes, 2);
    EXPECT_TRUE(holds.isHeld());
    EXPECT_EQ(holds.getReason(), "car");

    lifetimes.end(car);
    EXPECT_EQ(holds.getReason(), "companion");
    lifetimes.end(companion);
    EXPECT_FALSE(holds.isHeld());
    EXPECT_EQ(holds.getReason(), "");
}

TEST_F(KernelTest, RefusesAHoldOfTheEngineThatNothingWouldEnd) {
    const ProcessClient process(*kernel.getServices().find(ProcessClient::kName));
    const LifetimesClient lifetimes(*kernel.getServices().find(LifetimesClient::kName));
    try {
        process.holdEngine("car", 0);
        FAIL() << "A hold without an owner was taken.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "A hold of the engine needs an owner, whose end lets the engine stop. Make one with \"Lifetimes.create\".");
    }

    const HaylenOwner owner = lifetimes.create({});
    try {
        process.holdEngine("", owner);
        FAIL() << "A hold without a reason was taken.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), "A hold of the engine needs a reason, the word that tells the app why it runs, such as \"car\".");
    }

    lifetimes.end(owner);
    try {
        process.holdEngine("car", owner);
        FAIL() << "A hold of an owner that ended was taken.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }

    EXPECT_FALSE(kernel.getEngineHolds().isHeld());
}

// An owner that nobody ended, such as the one that a failed start left, ends with the kernel, once the log let go of its sinks.
TEST_F(KernelTest, ReleasesASinkOfTheLogOnceWhenItsOwnerOutlivesTheLog) {
    int released = 0;
    {
        Kernel ending;
        const LifetimesClient lifetimes(*ending.getServices().find(LifetimesClient::kName));
        const LogClient log(*ending.getServices().find(LogClient::kName));
        const HaylenCallback sink{.invoke = [](void*, const HaylenStruct*, HaylenError*) noexcept -> HaylenResult { return HAYLEN_RESULT_OK; }, .user = &released, .release = [](void* user) noexcept { ++*static_cast<int*>(user); }};
        log.addSink(sink, {.owner = lifetimes.create({}), .next = nullptr});
    }

    EXPECT_EQ(released, 1);
}

TEST_F(KernelTest, HandsEveryEnginePartTheValuesOfItsParametersBeforeAnyPackageOpens) {
    kernel.getProgram().processPlugins = {AppPlugins::Entry{.id = "studio", .scope = PluginDefinition::Scope::Process, .parameters = R"({"region": "eu", "zoom": 2.5})"}};
    kernel.getProgram().appPlugins = {AppPlugins::Entry{.id = "maps"}};
    const std::optional<HaylenObject> object = kernel.getServices().find(PluginParametersClient::kName);
    ASSERT_TRUE(object.has_value());
    const PluginParametersClient parameters(*object);

    const Variant studio = parameters.get("studio");
    const Variant* region = studio.find("region");
    const Variant* zoom = studio.find("zoom");
    ASSERT_NE(region, nullptr);
    ASSERT_NE(zoom, nullptr);
    EXPECT_EQ(region->getString(), "eu");
    EXPECT_EQ(zoom->getNumber(), 2.5);
    EXPECT_TRUE(parameters.get("maps").getKeys().empty());

    try {
        static_cast<void>(parameters.get("camera"));
        FAIL() << "A plugin without an engine part had parameters.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_NOT_FOUND);
    }
}

} // namespace haylen::core
