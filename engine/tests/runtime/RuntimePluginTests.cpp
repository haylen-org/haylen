#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/CrashReportsClient.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "runtime/headless/CrashReports.hpp"

namespace haylen::platform {

// The plugin of a runtime provides the services of the capabilities that the runtime has to every other plugin, and a capability that it lacks leaves the client of its service with the sentence of the description.
class RuntimePluginTest : public ::testing::Test {
  protected:
    // A plugin of the process that uses the reports of native crashes where the runtime provides them, as the debug plugin does.
    class Reporter final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("tests.reporter");
            definition.setScope(core::PluginDefinition::Scope::Process);
            definition.require(CrashReportsClient::kName, reports, core::PluginDefinition::Need::Optional);
        }

        [[nodiscard]] CrashReportsClient getReports() const noexcept {
            return CrashReportsClient(reports);
        }

      private:
        HaylenObject reports{};
    };

    // Starts the plugins of the process with the runtime first, as the start of every process does.
    Reporter& launch(std::unique_ptr<RuntimePlugin> runtime) {
        auto reporter = std::make_unique<Reporter>();
        Reporter& added = *reporter;
        core::PluginSet set(kernel);
        set.addBuiltIn(std::move(runtime));
        set.add(std::move(reporter));
        kernel.configure(std::move(set));
        kernel.launch(core::Kernel::Phase::Ready);
        return added;
    }

    void TearDown() override {
        kernel.shutdown();
    }

    headless::CrashReports crashReports;
    RuntimeCapabilities capabilities;
    core::Kernel kernel;
};

TEST_F(RuntimePluginTest, ProvidesTheServicesOfTheCapabilitiesOfTheRuntime) {
    auto runtime = std::make_unique<RuntimePlugin>("tests", capabilities, kernel.getLifetimes().getClient());
    runtime->provide(crashReports);
    const Reporter& reporter = launch(std::move(runtime));

    EXPECT_TRUE(kernel.provides("haylen.platform.CrashReports"));
    reporter.getReports().setReport("crash-report.json");
    reporter.getReports().setContext(R"({"breadcrumbs":[]})");
    EXPECT_EQ(crashReports.getReport(), "crash-report.json");
    EXPECT_EQ(crashReports.getContext(), R"({"breadcrumbs":[]})");
}

TEST_F(RuntimePluginTest, LeavesACapabilityThatTheRuntimeLacksToTheSentenceOfItsDescription) {
    const Reporter& reporter = launch(std::make_unique<RuntimePlugin>("tests", capabilities, kernel.getLifetimes().getClient()));
    const CrashReportsClient reports = reporter.getReports();

    EXPECT_FALSE(kernel.provides("haylen.platform.CrashReports"));
    EXPECT_FALSE(reports.isPresent());
    try {
        reports.setReport("crash-report.json");
        FAIL() << "A service without a provider answers every call that fails with its sentence.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_EQ(std::string(error.what()), "This platform catches no native crash for the app, such as a web page, whose browser ends a failing module itself.");
    }
}

} // namespace haylen::platform
