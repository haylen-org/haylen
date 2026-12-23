#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::debug {

class TraceTest : public ::testing::Test {
  protected:
    // The lane of each span of a written trace by its name, whether the span ended or still ran when the trace was written.
    [[nodiscard]] static std::map<std::string, int> lanesOf(const haylen::core::Json& trace) {
        std::map<std::string, int> lanes;
        for (const haylen::core::Json& event : trace.at("traceEvents")) {
            if (event.at("ph") == "X" || event.at("ph") == "B") {
                lanes.emplace(event.at("name").get<std::string>(), event.at("tid").get<int>());
            }
        }

        return lanes;
    }

    [[nodiscard]] static int laneNamed(const haylen::core::Json& trace, const std::string& name) {
        for (const haylen::core::Json& event : trace.at("traceEvents")) {
            if (event.at("ph") == "M" && event.at("name") == "thread_name" && event.at("args").at("name") == name) {
                return event.at("tid").get<int>();
            }
        }

        return -1;
    }
};

TEST_F(TraceTest, StopsRecordingAfterItsFramesAndWritesTheTraceToAFile) {
    test::LuaFixture fixture;
    fixture.runLua("debugging = require('haylen.debug') debugging.startTrace({frames = 4})");
    EXPECT_EQ(fixture.lua("return tostring(debugging.tracing())"), "true");
    EXPECT_NE(fixture.lua("debugging.startTrace()").find("A trace is already recording."), std::string::npos);
    fixture.frames(6);
    EXPECT_EQ(fixture.lua("return tostring(debugging.tracing())"), "false");

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            written = debugging.stopTraceAsync('traces/frames.json'):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(written ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return written.path .. ' ' .. tostring(written.spans > 0) .. ' ' .. written.dropped"), "traces/frames.json true 0");

    const haylen::core::Json trace = haylen::core::Json::parse(fixture.lua("return require('haylen.storage').readText('traces/frames.json')"));
    int frames = 0;
    for (const haylen::core::Json& event : trace.at("traceEvents")) {
        frames += event.at("ph") == "X" && event.at("name") == "frame" ? 1 : 0;
    }

    EXPECT_EQ(frames, 4);
    EXPECT_TRUE(lanesOf(trace).contains("update"));

    EXPECT_NE(fixture.lua("debugging.stopTraceAsync('traces/again.json')").find("No trace is recording. Start one with \"debug.startTrace\"."), std::string::npos);
    EXPECT_NE(fixture.lua("debugging.startTrace({frames = 0})").find("A trace records at least 1 frame."), std::string::npos);
    EXPECT_NE(fixture.lua("debugging.startTrace({seconds = 2})").find("Unknown option \"seconds\"."), std::string::npos);
}

// A write of a trace that its owner or its cancellation gives up rejects as cancelled, and its result never reaches the app.
TEST_F(TraceTest, TheOwnerOrTheCancellationGivesUpTheWriteOfATrace) {
    test::LuaFixture fixture;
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
        debugging.startTrace()
        watch('owned', debugging.stopTraceAsync('traces/owned.json', {owner = owner}))
        debugging.startTrace()
        watch('cancelled', debugging.stopTraceAsync('traces/cancelled.json', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.owned ~= nil and failures.cancelled ~= nil") == "true"; }));
    const std::string cancelled = "cancelled The call \"debug.stopTraceAsync\" was cancelled.";
    EXPECT_EQ(fixture.lua("return failures.owned"), cancelled);
    EXPECT_EQ(fixture.lua("return failures.cancelled"), cancelled);
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    fixture.runLua("debugging.startTrace()");
    EXPECT_NE(fixture.lua("debugging.stopTraceAsync('traces/again.json', {timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(debugging.tracing())"), "true");
}

// The trace records until the decode handed its value back, so the job ran inside it however late a worker took it.
TEST_F(TraceTest, TracesTheJobsThatRunOffTheFrameThread) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local debugging = require('haylen.debug')
        local net = require('haylen.net')
        debugging.startTrace()
        require('async').spawn(function()
            net.decodeMessagePackAsync(net.encodeMessagePack({1, 2, 3})):await()
            written = debugging.stopTraceAsync('traces/jobs.json'):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(written ~= nil)") == "true"; }));

    const haylen::core::Json trace = haylen::core::Json::parse(fixture.lua("return require('haylen.storage').readText('traces/jobs.json')"));
    std::set<int> workers;
    for (const haylen::core::Json& event : trace.at("traceEvents")) {
        if ((event.at("ph") == "X" || event.at("ph") == "B") && event.at("name") == "job") {
            workers.insert(event.at("tid").get<int>());
        }
    }

    workers.erase(laneNamed(trace, "frame"));
    EXPECT_FALSE(workers.empty());
}

// A trace measures the passes of the GPU while it records, on a lane of their own, and an app reads the same times from the frame once it asks for them.
TEST_F(TraceTest, HoldsTheTimeOfEachPassOfTheGpu) {
    test::LuaFixture fixture;
    fixture.device().getGpu().measurePasses(0.002);
    fixture.runLua("debugging = require('haylen.debug')");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(debugging.passTiming()) .. ' ' .. tostring(debugging.frame().gpuPasses)"), "false nil");

    // clang-format off
    fixture.runLua(R"(
        debugging.startTrace({frames = 3})
        require('async').spawn(function()
            while debugging.tracing() do require('haylen.timer').waitAsync(0):await() end
            written = debugging.stopTraceAsync('traces/passes.json'):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(written ~= nil)") == "true"; }));
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(debugging.frame().gpuPasses)"), "nil");

    fixture.runLua("debugging.setPassTiming(true)");
    fixture.frames(2);
    const std::string pass = fixture.lua("return debugging.frame().gpuPasses[1].name");
    EXPECT_FALSE(pass.empty());
    EXPECT_EQ(fixture.lua("local pass = debugging.frame().gpuPasses[1] return pass.milliseconds .. ' ' .. tostring(pass.compute)"), "2.0 false");

    const haylen::core::Json trace = haylen::core::Json::parse(fixture.lua("return require('haylen.storage').readText('traces/passes.json')"));
    const std::map<std::string, int> lanes = lanesOf(trace);
    ASSERT_TRUE(lanes.contains(pass));
    EXPECT_EQ(lanes.at(pass), laneNamed(trace, "gpu passes"));
}

TEST_F(TraceTest, NamesTheReadDecodeAndCreationOfEachAssetLoad) {
    const std::vector<std::uint8_t> image = test::TestFiles::pngImage(8, 4, 0xFFFFFFFFU);
    test::LuaFixture fixture({{"content/images/hero.png", std::string(image.begin(), image.end())}});
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        debugging.startTrace()
        require('async').spawn(function()
            require('haylen.assets').loadAsync('images/hero.png'):await()
            written = debugging.stopTraceAsync('traces/loads.json'):await()
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(written ~= nil)") == "true"; }));

    const haylen::core::Json trace = haylen::core::Json::parse(fixture.lua("return require('haylen.storage').readText('traces/loads.json')"));
    const std::map<std::string, int> lanes = lanesOf(trace);
    ASSERT_TRUE(lanes.contains("read content/images/hero.png"));
    ASSERT_TRUE(lanes.contains("decode images/hero.png"));
    ASSERT_TRUE(lanes.contains("create images/hero.png"));
    EXPECT_NE(lanes.at("read content/images/hero.png"), lanes.at("create images/hero.png"));
    EXPECT_NE(lanes.at("decode images/hero.png"), lanes.at("create images/hero.png"));
}

} // namespace haylen::lua::debug
