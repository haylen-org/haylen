#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "haylen/plugins/DebugPlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::debug {

class GpuCaptureTest : public ::testing::Test {
  protected:
    // An engine whose GPU device reports RenderDoc as its capture tool, which records the frames of each capture without writing a file.
    [[nodiscard]] test::LuaFixture::Options withCaptureTool(bool development = false) {
        // clang-format off
        return {.development = development, .gpuDevice = [this] {
            auto made = std::make_unique<haylen::gpu::NullDevice>(haylen::gpu::Device::Language::None, haylen::gpu::NullDevice::getDefaultCapabilities(), haylen::gpu::Device::Api::None, haylen::gpu::Device::CaptureTool::RenderDoc);
            device = made.get();
            return made;
        }};
        // clang-format on
    }

    haylen::gpu::NullDevice* device = nullptr;
};

TEST_F(GpuCaptureTest, ResolvesWithTheFileOfTheFramesItCaptured) {
    test::LuaFixture fixture({}, nullptr, withCaptureTool());
    EXPECT_EQ(fixture.lua("return require('haylen.debug').gpuCaptureTool()"), "renderDoc");

    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        require('async').spawn(function()
            captured = debugging.captureGpuAsync({frames = 3}):await()
        end)
        require('async').spawn(function()
            local _, message, failure = debugging.captureGpuAsync():await()
            busy = failure.code .. ' ' .. message
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(captured ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return busy"), "busy A GPU capture is already recording. Wait for it to end before capturing again.");
    EXPECT_EQ(fixture.lua("return captured.tool .. ' ' .. captured.frames"), "renderDoc 3");
    const std::filesystem::path path = std::filesystem::path(fixture.lua("return captured.path"));
    EXPECT_EQ(path.parent_path(), fixture.engine().getStorage().getRoot() / haylen::plugins::DebugPlugin::kGpuCaptureFolder);
    EXPECT_EQ(path.extension(), ".capture");
    EXPECT_TRUE(std::filesystem::is_directory(path.parent_path()));
    EXPECT_EQ(device->getCapturedFrames(), std::vector<std::uint64_t>{3});

    EXPECT_NE(fixture.lua("debugging.captureGpuAsync({frames = 0})").find("A GPU capture records at least 1 frame."), std::string::npos);
    EXPECT_NE(fixture.lua("debugging.captureGpuAsync({seconds = 2})").find("Unknown option \"seconds\"."), std::string::npos);
}

// A capture that its owner or its cancellation gives up rejects as cancelled while it records to its end, and its file never reaches the app.
TEST_F(GpuCaptureTest, TheOwnerOrTheCancellationGivesUpACapture) {
    test::LuaFixture fixture({}, nullptr, withCaptureTool());
    // clang-format off
    fixture.runLua(R"(
        debugging, async, haylen = require('haylen.debug'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('owned', debugging.captureGpuAsync({frames = 2, owner = owner}))
        owner = nil
        collectgarbage()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.owned ~= nil") == "true" && !fixture.engine().getGraphics().isCapturing(); }));
    fixture.runLua("watch('cancelled', debugging.captureGpuAsync({cancel = cancellation})) cancellation:cancel()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.cancelled ~= nil") == "true" && !fixture.engine().getGraphics().isCapturing(); }));
    EXPECT_EQ(fixture.lua("return failures.owned"), "cancelled The call \"debug.captureGpuAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return failures.cancelled"), "cancelled The call \"debug.captureGpuAsync\" was cancelled.");
    EXPECT_EQ(device->getCapturedFrames(), (std::vector<std::uint64_t>{2, 1}));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("debugging.captureGpuAsync({timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

TEST_F(GpuCaptureTest, RejectsAsUnsupportedWithWhatTheDeviceLacks) {
    test::LuaFixture fixture;
    EXPECT_EQ(fixture.lua("return require('haylen.debug').gpuCaptureTool()"), "none");

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            local _, message, failure = require('haylen.debug').captureGpuAsync():await()
            refused = failure.code .. ' ' .. message
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(refused ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return refused"), "unsupported " + std::string(haylen::gpu::NullDevice::kMissingCaptureTool));
    EXPECT_FALSE(fixture.engine().getGraphics().isCapturing());
}

TEST_F(GpuCaptureTest, TheConsoleCapturesAndLogsTheFileOnceTheFramesWereSubmitted) {
    test::LuaFixture fixture({}, nullptr, withCaptureTool());
    haylen::plugins::DebugPlugin& plugin = fixture.engine().getService<haylen::plugins::DebugPlugin>();
    haylen::debug::Console& console = plugin.getConsole();

    const haylen::debug::Console::Result started = console.run("gpuCapture 2");
    EXPECT_TRUE(started.ok);
    EXPECT_EQ(started.output, "Capturing the next 2 frames with \"renderDoc\".");
    EXPECT_EQ(console.run("gpuCapture").output, "A GPU capture is already recording. Wait for it to end before capturing again.");
    fixture.frames(2);
    EXPECT_FALSE(fixture.engine().getGraphics().isCapturing());
    std::vector<haylen::debug::LogLine> recent;
    plugin.readRecentLog(recent);
    ASSERT_FALSE(recent.empty());
    EXPECT_NE(recent.back().text.find("The GPU capture of 2 frames is in \""), std::string::npos);
    EXPECT_EQ(device->getCapturedFrames(), std::vector<std::uint64_t>{2});
}

TEST_F(GpuCaptureTest, TheConsoleSaysWhatADeviceWithoutACaptureToolLacks) {
    test::LuaFixture fixture;
    const haylen::debug::Console::Result refused = fixture.engine().getService<haylen::plugins::DebugPlugin>().getConsole().run("gpuCapture");
    EXPECT_FALSE(refused.ok);
    EXPECT_EQ(refused.output, haylen::gpu::NullDevice::kMissingCaptureTool);
}

TEST_F(GpuCaptureTest, ADevelopmentRunReportsTheCaptureToTheDevelopmentServer) {
    test::LuaFixture fixture({}, nullptr, withCaptureTool(true));
    std::vector<haylen::core::Json> reports;
    fixture.developmentSession().addReporter([&reports](const haylen::core::Json& report) { reports.push_back(report); });

    ASSERT_TRUE(fixture.engine().getService<haylen::plugins::DebugPlugin>().getConsole().run("gpuCapture").ok);
    fixture.frames(1);
    ASSERT_EQ(reports.size(), 1U);
    const haylen::core::Json& capture = reports.front().at("gpuCapture");
    EXPECT_TRUE(capture.at("ok").get<bool>());
    EXPECT_EQ(capture.at("tool"), "renderDoc");
    EXPECT_EQ(capture.at("frames"), 1);
    EXPECT_TRUE(capture.at("path").get<std::string>().ends_with(".capture"));
}

} // namespace haylen::lua::debug
