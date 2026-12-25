#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "debug/GpuCaptureFixture.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::debug {

class GpuCaptureTest : public haylen::debug::GpuCaptureFixture {};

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
    EXPECT_EQ(path.parent_path(), fixture.engine().getStorage().getRoot() / haylen::debug::DebugPlugin::kGpuCaptureFolder);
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

} // namespace haylen::lua::debug
