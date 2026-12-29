#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "debug/GpuCaptureFixture.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::debug {

class GpuCaptureTest : public GpuCaptureFixture {};

TEST_F(GpuCaptureTest, TheConsoleCapturesAndLogsTheFileOnceTheFramesWereSubmitted) {
    test::EngineFixture fixture({}, nullptr, withCaptureTool());
    DebugPlugin& plugin = fixture.engine().getService<DebugPlugin>();
    Console& console = plugin.getConsole();

    const Console::Result started = console.run("gpuCapture 2");
    EXPECT_TRUE(started.ok);
    EXPECT_EQ(started.output, "Capturing the next 2 frames with \"renderDoc\".");
    EXPECT_EQ(console.run("gpuCapture").output, "A GPU capture is already recording. Wait for it to end before capturing again.");
    fixture.frames(2);
    EXPECT_FALSE(fixture.engine().getGraphics().isCapturing());
    std::vector<LogLine> recent;
    plugin.readRecentLog(recent);
    ASSERT_FALSE(recent.empty());
    EXPECT_NE(recent.back().message.find("The GPU capture of 2 frames is in \""), std::string::npos);
    EXPECT_EQ(device->getCapturedFrames(), std::vector<std::uint64_t>{2});
}

TEST_F(GpuCaptureTest, TheConsoleSaysWhatADeviceWithoutACaptureToolLacks) {
    test::EngineFixture fixture;
    const Console::Result refused = fixture.engine().getService<DebugPlugin>().getConsole().run("gpuCapture");
    EXPECT_FALSE(refused.ok);
    EXPECT_EQ(refused.output, gpu::NullDevice::kMissingCaptureTool);
}

TEST_F(GpuCaptureTest, ADevelopmentRunReportsTheCaptureToTheDevelopmentServer) {
    test::EngineFixture fixture({}, nullptr, withCaptureTool(true));
    std::vector<core::Json> reports;
    fixture.developmentSession().addReporter([&reports](const core::Json& report) { reports.push_back(report); });

    ASSERT_TRUE(fixture.engine().getService<DebugPlugin>().getConsole().run("gpuCapture").ok);
    fixture.frames(1);
    ASSERT_EQ(reports.size(), 1U);
    const core::Json& capture = reports.front().at("gpuCapture");
    EXPECT_TRUE(capture.at("ok").get<bool>());
    EXPECT_EQ(capture.at("tool"), "renderDoc");
    EXPECT_EQ(capture.at("frames"), 1);
    EXPECT_TRUE(capture.at("path").get<std::string>().ends_with(".capture"));
}

} // namespace haylen::debug
