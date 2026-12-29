#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <format>
#include <map>
#include <string>
#include <string_view>

#include "haylen/core/Log.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua {

// Plays the apps of `engine/tests/data/frozen`, which were made with the frozen API and which nobody edits, so a change that a finished app would notice fails here. Each app tests itself with the launch argument "check", through the plugin `test-person` that presses and types as a person does, and quits once its test ended.
class FrozenAppsTest : public ::testing::TestWithParam<std::string_view> {
  protected:
    static constexpr std::chrono::minutes kTimeout{2};

    // The package of the app with the plugin that it lists, as the tooling lays it.
    [[nodiscard]] static std::map<std::string, std::string> readPackage(std::string_view app);

  private:
    static void addFiles(std::map<std::string, std::string>& files, const std::filesystem::path& folder, const std::string& place);
};

std::map<std::string, std::string> FrozenAppsTest::readPackage(std::string_view app) {
    const std::filesystem::path frozen = test::TestPaths::getData() / "frozen";
    std::map<std::string, std::string> files;
    addFiles(files, frozen / app, "");
    addFiles(files, frozen / "test-person", "plugins/test-person/");
    return files;
}

void FrozenAppsTest::addFiles(std::map<std::string, std::string>& files, const std::filesystem::path& folder, const std::string& place) {
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(folder)) {
        if (entry.is_regular_file()) {
            files[place + entry.path().lexically_relative(folder).generic_string()] = test::TestFiles::readText(entry.path());
        }
    }
}

TEST_P(FrozenAppsTest, PassesItsOwnTest) {
    std::string problems;
    // clang-format off
    test::LogListener listener([&problems](core::Log::Level level, std::string_view line) {
        if (level >= core::Log::Level::Warning) {
            problems += std::format("{}\n", line);
        }
    });
    // clang-format on

    test::LuaFixture fixture(readPackage(GetParam()), nullptr, {.arguments = {"check"}});
    EXPECT_TRUE(fixture.frameUntil([&fixture] { return fixture.device().isClosed(); }, kTimeout)) << "The app does not reach the end of its test.";
    listener.stop();
    EXPECT_TRUE(problems.empty()) << problems;
}

INSTANTIATE_TEST_SUITE_P(Apps, FrozenAppsTest, ::testing::Values("match", "planner"), [](const ::testing::TestParamInfo<std::string_view>& app) { return std::string(app.param); });

} // namespace haylen::lua
