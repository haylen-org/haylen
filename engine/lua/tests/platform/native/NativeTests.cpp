#include <gtest/gtest.h>

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <utility>

#include "NativeTestPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/platform/NativeHandlesClient.hpp"
#include "haylen/platform/NativeHandlesProvider.hpp"
#include "haylen/platform/native/NativeLibraries.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua::platform {

class NativeTest : public ::testing::Test {
  protected:
    using Reporter = void (*)(std::int32_t value, const std::uint8_t* data, std::size_t size);
    using Visitor = void (*)(std::int32_t index, const char* label);

    static std::int32_t triple(std::int32_t value) {
        return value * 3;
    }

    // An app that lists the plugin `native-test`, whose engine part the engines of the fixture add as an app links it in.
    static std::map<std::string, std::string> withPlugin() {
        return {{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"native-test": {}}})"}, {"plugins/native-test/plugin.json", R"({"contract": 1, "id": "native-test", "version": "1.0.0", "platforms": ["ios"]})"}};
    }
    static test::EngineFixture::Options withEnginePart(std::shared_ptr<haylen::platform::NativeHandlesProvider> handles = nullptr) {
        return {.nativeHandles = std::move(handles), .appPlugins = {{.id = "native-test", .entry = &definePart}}};
    }

    // The engine part of the engine that was made last, which the entry of the plugin made.
    static HaylenResult definePart(const HaylenKernel* kernel, HaylenPluginDefinition* definition) {
        const HaylenResult result = native_test_plugin::NativeTestPlugin::define(kernel, definition);
        part = static_cast<native_test_plugin::NativeTestPlugin*>(definition->self);
        return result;
    }
    static inline native_test_plugin::NativeTestPlugin* part = nullptr;

    // The window of the system that the fixture stands for.
    static constexpr std::uint64_t kWindow = 0x5EED;

    // The handles of a window of AppKit that the fixture stands for, which the platform hands the engine parts of plugins.
    class WindowHandles final : public haylen::platform::NativeHandlesProvider {
      public:
        [[nodiscard]] haylen::platform::NativeHandlesClient::Handles get() noexcept override {
            return {.system = haylen::platform::NativeHandlesClient::System::AppKit, .window = kWindow, .frameOnMain = true};
        }
    };

    // The C declarations of the test library, and a Lua function that tells whether it runs on the thread of the test, which drives the frames.
    static void prepare(test::LuaFixture& fixture) {
        lua_State* L = fixture.lua();
        lua_pushinteger(L, static_cast<lua_Integer>(std::hash<std::thread::id>{}(std::this_thread::get_id())));
        // clang-format off
        lua_pushcclosure(L, [](lua_State* state) -> int {
            lua_pushboolean(state, static_cast<lua_Integer>(std::hash<std::thread::id>{}(std::this_thread::get_id())) == lua_tointeger(state, lua_upvalueindex(1)) ? 1 : 0);
            return 1;
        }, 1);
        // clang-format on
        lua_setglobal(L, "isTestThread");

        // clang-format off
        fixture.runLua(R"(
            ffi = require('ffi')
            native = require('haylen.native')
            bridge = require('haylen.bridge')
            haylen = require('haylen')
            async = require('async')
            ffi.cdef[[
                typedef struct NativeTestPoint { int32_t x; int32_t y; } NativeTestPoint;
                typedef struct NativeTestRect { NativeTestPoint origin; float width; float height; } NativeTestRect;
                typedef void (*NativeTestVisitor)(int32_t index, const char* label);
                typedef void (*NativeTestReporter)(int32_t value, const uint8_t* data, size_t size);
                int32_t native_test_add(int32_t a, int32_t b);
                double native_test_scale(double value, double factor);
                const char* native_test_origin(void);
                NativeTestPoint native_test_point_add(NativeTestPoint a, NativeTestPoint b);
                void native_test_rect_grow(NativeTestRect* rect, float amount);
                void native_test_fill(uint8_t* buffer, size_t size, uint8_t seed);
                uint32_t native_test_checksum(const uint8_t* buffer, size_t size);
                int32_t native_test_visit(int32_t count, NativeTestVisitor visitor);
                void native_test_report_later(NativeTestReporter reporter, int32_t value);
            ]]
            lib = native.load('native-test')
        )");
        // clang-format on
    }

    [[nodiscard]] static Reporter pointerOf(test::LuaFixture& fixture, const char* callback) {
        lua_State* L = fixture.lua();
        lua_getglobal(L, callback);
        lua_getfield(L, -1, "pointer");
        auto* pointer = reinterpret_cast<Reporter>(lua_touserdata(L, -1));
        lua_pop(L, 2);
        return pointer;
    }

    // Makes a Varn `ffi.cast` callback of a Lua function, which Lua writes into a variable of the test through the light userdata of its address.
    [[nodiscard]] static Visitor castVisitor(test::LuaFixture& fixture, const std::string& function) {
        Visitor visitor = nullptr;
        lua_pushlightuserdata(fixture.lua(), &visitor);
        lua_setglobal(fixture.lua(), "slot");
        fixture.runLua("visitor = ffi.cast('NativeTestVisitor', " + function + ") ffi.cast('NativeTestVisitor*', slot)[0] = visitor");
        return visitor;
    }
};

TEST_F(NativeTest, CallsValuesStructsTextAndBuffersOfALoadedLibrary) {
    test::LuaFixture fixture;
    prepare(fixture);
    // clang-format off
    fixture.runLua(std::string(R"(
        local byPath = native.load([[)") + test::TestPaths::getNativeTestLibrary().generic_string() + R"(]])
        local sum = lib.native_test_point_add(ffi.new('NativeTestPoint', {1, 2}), ffi.new('NativeTestPoint', {x = 10, y = 20}))
        local rect = ffi.new('NativeTestRect', {origin = {5, 5}, width = 10, height = 4})
        lib.native_test_rect_grow(rect, 2)
        local buffer = ffi.new('uint8_t[?]', 8)
        lib.native_test_fill(buffer, 8, 250)
        bytes = ffi.string(buffer, 8)
        checksum = lib.native_test_checksum(buffer, 8)
        local add = ffi.cast('int32_t (*)(int32_t, int32_t)', native.findSymbol('native_test_add'))
        summary = table.concat({
            byPath.native_test_add(20, 22), lib.native_test_scale(1.5, 4), ffi.string(lib.native_test_origin()),
            sum.x, sum.y, rect.origin.x, rect.origin.y, rect.width, rect.height,
            tostring(native.available()), add(2, 3), tostring(native.findSymbol('native_test_nowhere')),
        }, ' ')
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return summary"), "42 6.0 dynamic 11 22 3 3 14.0 8.0 true 5 nil");
    EXPECT_EQ(fixture.lua("return bytes == '\\250\\251\\252\\253\\254\\255\\0\\1'"), "true");
    haylen::core::Fnv1a<std::uint32_t> expected;
    for (const std::uint8_t value : std::array<std::uint8_t, 8>{250, 251, 252, 253, 254, 255, 0, 1}) {
        expected.mix(value);
    }

    EXPECT_EQ(fixture.lua("return checksum"), std::to_string(expected.getValue()));
}

TEST_F(NativeTest, RunsFrameCallbacksAtOnceAndOthersAtTheNextFrame) {
    test::LuaFixture fixture;
    prepare(fixture);
    // clang-format off
    fixture.runLua(R"(
        visits = {}
        atOnce = native.callback('void (int32_t index, const char* label)', function(index, label) visits[#visits + 1] = 'frame:' .. index .. label end, {thread = 'frame'})
        later = native.callback('void (int32_t index, const char* label)', function(index, label) visits[#visits + 1] = 'any:' .. index .. label end)
        viaFfi = ffi.cast('NativeTestVisitor', function(index, label) visits[#visits + 1] = 'ffi:' .. index .. ffi.string(label) end)
        lib.native_test_visit(2, atOnce.pointer)
        lib.native_test_visit(2, later.pointer)
        lib.native_test_visit(1, viaFfi)
        afterCall = table.concat(visits, ',')
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return afterCall"), "frame:0zero,frame:1one,ffi:0zero");

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(visits, ',')"), "frame:0zero,frame:1one,ffi:0zero,any:0zero,any:1one");

    fixture.runLua("later:release() later:release()");
    EXPECT_EQ(fixture.lua("return later.released and not atOnce.released"), "true");
    EXPECT_NE(fixture.lua("return later.pointer").find("was already released"), std::string::npos);
    EXPECT_NE(fixture.lua("native.callback('void (int)', print, {thread = 'main'})").find("The option \"thread\" of \"callback\" is invalid: unknown value 'main'."), std::string::npos);
    EXPECT_NE(fixture.lua("native.callback('int (int)', print)").find("returns nothing"), std::string::npos);
    EXPECT_NE(fixture.lua("native.callback('void (int)', print, {threads = 'any'})").find("threads"), std::string::npos);
}

TEST_F(NativeTest, DeliversCallsFromNativeThreadsOnTheFrameThread) {
    test::LuaFixture fixture;
    prepare(fixture);
    // clang-format off
    fixture.runLua(R"(
        reports = {}
        local function record(value, data, size)
            reports[#reports + 1] = value .. ':' .. #data .. ':' .. data:byte(1) .. data:byte(4) .. ':' .. size .. ':' .. tostring(isTestThread())
        end
        reporter = native.callback('void (int32_t value, const uint8_t data[size], size_t size)', record)
        framed = native.callback('void (int32_t value, const uint8_t data[size], size_t size)', record, {thread = 'frame'})
        lib.native_test_report_later(reporter.pointer, 42)
        lib.native_test_report_later(framed.pointer, 7)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #reports") == "2"; }));
    fixture.runLua("table.sort(reports)");
    EXPECT_EQ(fixture.lua("return table.concat(reports, ',')"), "42:4:14:4:true,7:4:14:4:true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NativeTest, ReportsErrorsOfCallbacksOnTheErrorScreen) {
    {
        test::LuaFixture fixture;
        prepare(fixture);
        fixture.runLua("failing = native.callback('void (int32_t index, const char* label)', function() error('callback failed') end, {thread = 'frame'}) visited = lib.native_test_visit(1, failing.pointer)");
        EXPECT_EQ(fixture.lua("return visited"), "1") << "Native code keeps running after the error.";
        ASSERT_NE(fixture.engine().getError(), nullptr);
        EXPECT_NE(std::string(fixture.engine().getError()->what()).find("callback failed"), std::string::npos);
    }

    test::LuaFixture fixture;
    prepare(fixture);
    fixture.runLua("negative = native.callback('void (int32_t value, const uint8_t data[value], size_t size)', function() called = true end) lib.native_test_report_later(negative.pointer, -3)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("negative length -3 for \"data\""), std::string::npos);
    EXPECT_EQ(fixture.lua("return called"), "nil");
}

TEST_F(NativeTest, ReportsFailuresOfFfiCallbacksOutsideAnyCall) {
    {
        // A failure during an `ffi` call is raised by that call, so the code that made the call receives it.
        test::LuaFixture fixture;
        prepare(fixture);
        EXPECT_NE(fixture.lua("lib.native_test_visit(1, ffi.cast('NativeTestVisitor', function() error('failed inside the call') end))").find("failed inside the call"), std::string::npos);
        EXPECT_EQ(fixture.engine().getError(), nullptr);

        // Native code that calls back on the frame thread outside any `ffi` call stops the app with the stack of the callback.
        const Visitor visitor = castVisitor(fixture, "function() error('failed outside any call') end");
        visitor(1, "one");
        ASSERT_NE(fixture.engine().getError(), nullptr);
        const haylen::core::AppError& error = *fixture.engine().getError();
        EXPECT_NE(std::string(error.what()).find("failed outside any call"), std::string::npos);
        ASSERT_EQ(error.getFrames().size(), 2U);
        EXPECT_EQ(error.getFrames()[0].function, "global 'error'");
        EXPECT_EQ(error.getFrames()[1].getLocation(), "test:1");
        EXPECT_EQ(error.getFrames()[1].function, "function <test:1>");
        EXPECT_EQ(error.getFile(), "test");
        EXPECT_EQ(error.getLine(), 1);
    }

    // A call from another thread returns without running Lua, and the next frame shows why.
    test::LuaFixture fixture;
    prepare(fixture);
    const Visitor visitor = castVisitor(fixture, "function() called = true end");
    std::thread([visitor] { visitor(2, "two"); }).join();
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("was called from another thread"), std::string::npos);
    EXPECT_TRUE(fixture.engine().getError()->getFrames().empty());
    EXPECT_EQ(fixture.lua("return called"), "nil");
}

TEST_F(NativeTest, ReachesTheSymbolsOfLinkedLibrariesThroughFfiC) {
    // clang-format off
    test::LuaFixture fixture({}, nullptr, {.nativeLibraries = [](haylen::platform::NativeLibraries& libraries) {
        libraries.addLinked("native_statics", {{"native_statics_triple", reinterpret_cast<void*>(&triple)}});
    }});
    // clang-format on
    prepare(fixture);

    // The function has no exported name, so only the symbols the engine gives the runtime reach it.
    fixture.runLua("ffi.cdef[[ int32_t native_statics_triple(int32_t value); ]] statics = native.load('native_statics')");
    EXPECT_EQ(fixture.lua("return tostring(statics == ffi.C) .. ' ' .. statics.native_statics_triple(14)"), "true 42");
}

TEST_F(NativeTest, DropsCallsThatArriveAfterTheAppStopped) {
    test::LuaFixture fixture;
    prepare(fixture);
    // clang-format off
    fixture.runLua(R"(
        received = 0
        queued = native.callback('void (int32_t value, const uint8_t data[size], size_t size)', function() received = received + 1 end)
        immediate = native.callback('void (int32_t value, const uint8_t data[size], size_t size)', function() received = received + 1 end, {thread = 'frame'})
    )");
    // clang-format on
    const Reporter queued = pointerOf(fixture, "queued");
    const Reporter immediate = pointerOf(fixture, "immediate");
    const std::array<std::uint8_t, 2> data{1, 2};
    immediate(1, data.data(), data.size());
    queued(2, data.data(), data.size());
    EXPECT_EQ(fixture.lua("return received"), "1");

    // The process keeps the callbacks of the app that stopped, so calls from any thread do nothing, and the app that starts after it never sees them.
    fixture.restart();
    fixture.runLua("received = 0");
    queued(3, data.data(), data.size());
    immediate(4, data.data(), data.size());
    // clang-format off
    std::thread([&] {
        queued(5, data.data(), data.size());
        immediate(6, data.data(), data.size());
    }).join();
    // clang-format on

    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return received"), "0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NativeTest, AnswersCallsWithTheHandlersOfAnEnginePart) {
    test::LuaFixture fixture(withPlugin(), nullptr, withEnginePart());
    prepare(fixture);
    // clang-format off
    fixture.runLua(R"(
        testPlugin = bridge.plugin('native-test')
        cancelled = {}
        bridge.on('native-test.cancelled', function(payload) cancelled[#cancelled + 1] = payload.call end)
        async.spawn(function()
            echo = bridge.callAsync('native-test.echo', {word = 'hi'}):await()
            local _, _, failure = bridge.callAsync('native-test.fail'):await()
            failed = failure
            local _, _, timeout = bridge.callAsync('native-test.wait', nil, {timeout = 0.05}):await()
            local cancellation = haylen.newCancellation()
            local given = bridge.callAsync('native-test.wait', nil, {cancel = cancellation})
            cancellation:cancel()
            local _, _, cancel = given:await()
            givenUp = table.concat({timeout.code, cancel.code, tostring(given:isDone())}, ' ')
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return givenUp ~= nil and #cancelled == 2") == "true"; }));
    EXPECT_EQ(fixture.lua("return echo.echo.word .. ' ' .. tostring(echo.thread)"), "hi true");

    // The engine part joined the plugin set, so the plugin is native on every platform.
    EXPECT_EQ(fixture.lua("return tostring(testPlugin.native) .. ' ' .. tostring(bridge.plugins()[1].native)"), "true true");

    // The part announced itself with a retained event, which waits for a listener that connects late.
    fixture.runLua("bridge.on('native-test.ready', function(payload) ready = payload end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return ready ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return ready.plugin .. ' ' .. tostring(ready.thread)"), "native-test true");
    EXPECT_EQ(fixture.lua("return failed.message .. ' ' .. failed.code .. ' ' .. failed.data.reason"), "The native test failed on purpose. nativeTestFailure requested");

    // The cancel notices reached the handler of the part, which answered them with events.
    EXPECT_EQ(fixture.lua("return givenUp"), "timeout cancelled true");
    EXPECT_EQ(fixture.lua("return #cancelled .. ' ' .. tostring(cancelled[1] ~= cancelled[2])"), "2 true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NativeTest, ExchangesBytesBatchesAndStreamsWithEngineParts) {
    test::LuaFixture fixture(withPlugin(), nullptr, withEnginePart());
    prepare(fixture);
    // clang-format off
    fixture.runLua(R"(
        collections = require('haylen.collections')
        test = bridge.plugin('native-test')
        missing = test:videoStream('pattern') == nil and test:audioStream('tone') == nil
        bursts = {}
        bridge.on('native-test.burst', function(list) bursts[#bursts + 1] = list end)
        async.spawn(function()
            bytes = bridge.callAsync('native-test.echoBytes', {data = bridge.bytes('\0\1\2\255')}):await()
            bridge.callAsync('native-test.burst', {count = 100}):await()
        end)
    )");
    // clang-format on
    part->pushFrameLater(4, 2, 10);
    part->pushToneLater(800, 16384);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return bytes ~= nil and #bursts > 0 and test:videoStream('pattern') ~= nil and test:audioStream('tone') ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return missing"), "true");

    // The bytes crossed to the part and back as buffers, and the batched events of one frame arrived as one list.
    EXPECT_EQ(fixture.lua(R"(return table.concat({bytes.size, tostring(bytes.same == '\0\1\2\255'), tostring(bytes.reversed == '\255\2\1\0')}, ' '))"), "4 true true");
    EXPECT_EQ(fixture.lua("return table.concat({#bursts, #bursts[1], bursts[1][1].index, bursts[1][100].index, string.byte(bursts[1][100].byte)}, ' ')"), "1 100 0 99 99");

    // The frame of the thread of the part reaches the texture at the start of a frame, and the samples reach the ring of the audio stream.
    fixture.runLua("video = test:videoStream('pattern') texture = video.texture audio = test:audioStream('tone') buffer = collections.newFloatBuffer(1000)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return video.frameCount") == "1"; }));
    EXPECT_EQ(fixture.lua("return table.concat({video.width, video.height, texture.width, texture.height, video.timestamp, tostring(video.texture == texture)}, ' ')"), "4 2 4 2 1.0 true");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return audio:read(buffer)") == "800"; }));
    EXPECT_EQ(fixture.lua("return table.concat({audio.sampleRate, audio.channels, buffer[1], buffer[800], buffer[801]}, ' ')"), "8000 1 0.5 0.5 0.0");
    EXPECT_TRUE(part->isReopenRefused());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NativeTest, OpensTheScreensOfEnginePartsAndCoversTheApp) {
    test::LuaFixture fixture(withPlugin(), nullptr, withEnginePart(std::make_shared<WindowHandles>()));
    prepare(fixture);
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        test = bridge.plugin('native-test')
        opened = {}
        bridge.on('native-test.screenOpened', function(payload) opened[#opened + 1] = payload end)
        panel = test:openScreenAsync('panel', {title = 'Hello', image = bridge.bytes('\1')})
        async.spawn(function() closed = panel:await() end)
    )");
    // clang-format on

    // The part opens its screen after the engine covered the app, and ends it from a thread of its own.
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #opened") == "1"; }));
    EXPECT_EQ(fixture.lua("return table.concat({tostring(haylen.appCovered()), opened[1].params.title, opened[1].buffers, tostring(opened[1].params.image == '\\1')}, ' ')"), "true Hello 1 true");
    EXPECT_TRUE(fixture.device().getScreenRequests().empty());
    part->closeScreenLater();
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return closed ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(closed.closed) .. ' ' .. tostring(closed.thread) .. ' ' .. tostring(haylen.appCovered())"), "true true false");

    // A screen that the app gives up hears it, closes and ends as `cancelled`.
    fixture.runLua("giveUp = haylen.newCancellation() again = test:openScreenAsync('panel', nil, {cancel = giveUp}) async.spawn(function() _, _, againFailure = again:await() end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #opened") == "2"; }));
    fixture.runLua("giveUp:cancel()");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return againFailure ~= nil and not haylen.appCovered()") == "true"; }));
    EXPECT_EQ(fixture.lua("return againFailure.code"), "cancelled");

    // The part reads the window of the app through the native handles of the platform, and the covers of the part nest like every cover.
    EXPECT_EQ(part->getWindow(), kWindow);
    part->setCovered(true);
    part->setCovered(true);
    part->setCovered(false);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return haylen.appCovered()"), "true");
    part->setCovered(false);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return haylen.appCovered()"), "false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NativeTest, HandsTheErrorsThatStopAppsToEngineParts) {
    {
        test::LuaFixture fixture({}, nullptr, withEnginePart());
        fixture.runLua("require('haylen').reportError('the first app failed')");
        ASSERT_TRUE(fixture.frameUntil([] { return part->getErrorCount() == 1; }));
        EXPECT_EQ(part->getLastError(), "the first app failed");
    }

    // The next app has a part of its own, which hears its errors alone.
    test::LuaFixture restarted({}, nullptr, withEnginePart());
    restarted.runLua("require('haylen').reportError('the next app failed')");
    ASSERT_TRUE(restarted.frameUntil([] { return part->getErrorCount() == 1; }));
    EXPECT_EQ(part->getLastError(), "the next app failed");
}

TEST_F(NativeTest, ExplainsWhyALibraryDidNotLoad) {
    test::LuaFixture fixture;
    prepare(fixture);
    EXPECT_NE(fixture.lua("native.load('native_nowhere')").find("The native library \"native_nowhere\" could not be loaded. These are the places it searched:"), std::string::npos);
    EXPECT_NE(fixture.lua("native.load('native-test', {inti = 'x'})").find("inti"), std::string::npos);
    EXPECT_EQ(fixture.lua("return ffi.istype('NativeTestPoint', ffi.new('NativeTestPoint')) and native.load('native-test', {global = true}) ~= nil"), "true");
}

} // namespace haylen::lua::platform
