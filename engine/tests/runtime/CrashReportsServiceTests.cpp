#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/platform/CrashReportsClient.hpp"
#include "runtime/CrashGuard.hpp"
#include "runtime/CrashReportsService.hpp"
#include "runtime/RuntimePlugin.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::platform {

// Every runtime whose system catches native crashes, a port included, installs the handlers and provides the reports through its plugin, so a report names the file of the app that plays.
class CrashReportsServiceTest : public ::testing::Test {
  protected:
    void TearDown() override {
        kernel.shutdown();
        CrashGuard::setReport({});
    }

    [[nodiscard]] CrashReportsClient launch() {
        auto runtime = std::make_unique<RuntimePlugin>("port", capabilities, kernel.getLifetimes().getClient());
        CrashReportsService::install(*runtime);
        core::PluginSet set(kernel);
        set.addBuiltIn(std::move(runtime));
        kernel.configure(std::move(set));
        kernel.launch(core::Kernel::Phase::Ready);
        return CrashReportsClient(kernel.getServices().find(CrashReportsClient::kName).value_or(HaylenObject{}));
    }

    RuntimeCapabilities capabilities;
    core::Kernel kernel;
};

TEST_F(CrashReportsServiceTest, WritesTheReportOfACrashIntoTheFileThatTheAppNames) {
    const test::TemporaryDirectory directory;
    const std::filesystem::path report = directory.getPath() / "crash-report.json";
    const CrashReportsClient reports = launch();
    ASSERT_TRUE(reports.isPresent());
    EXPECT_EQ(reports.getContextRoom(), CrashGuard::kContextSize);

    const std::u8string path = report.u8string();
    reports.setReport(std::string(path.begin(), path.end()));
    reports.setContext(R"({"breadcrumbs":[{"message":"Opened the map."}]})");
    CrashGuard::writeReport("abort");
    const core::Json written = core::Json::parse(test::TestFiles::readText(report));
    EXPECT_EQ(written.at("reason"), "abort");
    EXPECT_EQ(written.at("context").at("breadcrumbs").at(0).at("message"), "Opened the map.");
}

TEST_F(CrashReportsServiceTest, RefusesAReportFileWhosePathTheHandlersCannotKeep) {
    const CrashReportsClient reports = launch();
    try {
        reports.setReport(std::string(CrashGuard::kPathSize, 'a'));
        FAIL() << "A path that the handlers cannot keep is refused instead of turning the reports off.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::platform
