#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>

#include "core/FailingCode.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/Bridge.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

// Every kind of code that runs on behalf of the app reports its error the same way: the error screen, the platform, which hands it to the web page, and `appErrorRaised` get the message, the file, the line and a stack through the failing line, and the app runs on after `haylen.recover()`.
class ErrorReportTest : public ::testing::TestWithParam<FailingCode> {
  protected:
    // clang-format off
    static constexpr std::string_view kMain = R"(local events = require('haylen.events')
local haylen = require('haylen')
local scene = require('haylen.scene')

local Counter = {update = function() frames = frames + 1 end}
frames, recovered = 0, 0
haylen.setRecoverable(true)
events.on('appErrorRaised', function(error) heard = error.message end)
events.on('appRecovered', function()
    recovered = recovered + 1
    scene.clear()
    scene.push(Counter)
end)
scene.push(Counter)
require('fault')
)";
    // clang-format on
};

TEST_P(ErrorReportTest, ShowsTheErrorWithItsStackAndRecovers) {
    const FailingCode& code = GetParam();
    test::LuaFixture fixture({{"source/main.lua", std::string(kMain)}, {"source/fault.lua", std::string(code.module)}, {"content/broken.png", "not an image"}});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; })) << code.name;

    const haylen::core::AppError& error = *fixture.engine().getError();
    EXPECT_TRUE(error.getMessage().starts_with(code.message)) << error.getMessage();
    EXPECT_EQ(error.getFile(), "source/fault.lua");
    EXPECT_EQ(error.getLine(), code.line);
    EXPECT_TRUE(std::ranges::any_of(error.getFrames(), [&](const haylen::core::AppError::Frame& frame) { return frame.source == "source/fault.lua" && frame.line == code.line; })) << error.getTraceback();
    ASSERT_EQ(fixture.device().getErrorReports().size(), 1U);
    EXPECT_EQ(fixture.device().getErrorReports().front(), fixture.engine().getErrorRecord());
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return heard"), error.getMessage());

    // The app goes back to its scenes with the same Lua state and keeps updating.
    const std::string before = fixture.lua("return frames");
    fixture.runLua("require('haylen').recover()");
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return recovered"), "1");
    EXPECT_NE(fixture.lua("return frames"), before);
}

// Native code emits the events of the bridge, so the listener that fails runs once native code sends its event.
TEST_F(ErrorReportTest, ShowsTheErrorOfABridgeListenerWithItsLine) {
    test::LuaFixture fixture({{"source/main.lua", "local bridge = require('haylen.bridge')\nbridge.on('fault.native', function()\n    error('The native event listener failed.')\nend)\n"}});
    fixture.engine().getPlatform().emit("fault.native", "{}");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));

    const haylen::core::AppError& error = *fixture.engine().getError();
    EXPECT_TRUE(error.getMessage().starts_with("The native event listener failed.")) << error.getMessage();
    EXPECT_EQ(error.getFile(), "source/main.lua");
    EXPECT_EQ(error.getLine(), 3);
}

// clang-format off
INSTANTIATE_TEST_SUITE_P(Callbacks, ErrorReportTest, ::testing::Values(
    FailingCode{"sceneUpdate", R"(local scene = require('haylen.scene')
scene.push({update = function()
    error('The update failed.')
end})
)", "The update failed.", 3},
    FailingCode{"sceneEnter", R"(local scene = require('haylen.scene')
scene.push({enter = function()
    error('The enter hook failed.')
end})
)", "The enter hook failed.", 3},
    FailingCode{"asyncTask", R"(local async = require('async')
async.spawn(function()
    async.sleep(1):await()
    error('The task failed after it waited.')
end)
)", "The task failed after it waited.", 4},
    FailingCode{"ownedTask", R"(local async = require('async')
local haylen = require('haylen')
owner = {}
haylen.spawn(function()
    async.sleep(1):await()
    error('The owned task failed.')
end, {owner = owner})
)", "The owned task failed.", 6},
    FailingCode{"timer", R"(local timer = require('haylen.timer')
timer.after(0.01, function()
    error('The timer failed.')
end)
)", "The timer failed.", 3},
    FailingCode{"tween", R"(local tween = require('haylen.tween')
target = {x = 0}
tween.to(target, 0.02, {x = 1}, {onComplete = function()
    error('The tween failed.')
end})
)", "The tween failed.", 4},
    FailingCode{"signal", R"(local signal = require('haylen.signal')
local timer = require('haylen.timer')
local changed = signal.newSignal('fault.changed')
changed:connect(function()
    error('The signal handler failed.')
end)
timer.after(0.01, function() changed:emit() end)
)", "The signal handler failed.", 5},
    FailingCode{"queuedEvent", R"(local events = require('haylen.events')
events.on('faultHappened', function()
    error('The event listener failed.')
end)
events.post('faultHappened')
)", "The event listener failed.", 3},
    FailingCode{"bridgeAnswer", R"(local async = require('async')
local bridge = require('haylen.bridge')
async.spawn(function()
    local _, message = bridge.callAsync('fault.answer', nil, {timeout = 0.01}):await()
    error('The call failed. ' .. message)
end)
)", "The call failed. The platform call \"fault.answer\" timed out.", 5},
    FailingCode{"assetLoad", R"(local assets = require('haylen.assets')
local async = require('async')
async.spawn(function()
    local _, failure = assets.loadAsync('broken.png', 'texture'):await()
    error(failure, 0)
end)
)", "The image \"broken.png\" is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are .hdr, .png, .jpg, .jpeg, .webp, .tga, .bmp, .gif.", 5},
    FailingCode{"socketListener", R"(local net = require('haylen.net')
local socket = net.connectWebSocket('ws://127.0.0.1:1/')
socket:on('error', function()
    error('The socket listener failed.')
end)
)", "The socket listener failed.", 4},
    FailingCode{"unobservedRejection", R"(local async = require('async')
async.promise(function()
    async.sleep(1):await()
    error('The promise failed after it waited.')
end)
)", "A promise rejected, and nothing awaited or caught it. The promise failed after it waited.", 4},
    FailingCode{"serverRoute", R"(local async = require('async')
local http = require('http')
local app = http.createApp()
app:get('/fault', function(ctx)
    async.sleep(1):await()
    error('The route failed.')
end)
local server = app:listen({host = '127.0.0.1', port = 0})
http.client.get(string.format('http://127.0.0.1:%d/fault', server.port)):catch(function() end)
)", "The route failed.", 6},
    FailingCode{"webSocketCallback", R"(local http = require('http')
local net = require('haylen.net')
local app = http.createApp()
app:ws('/fault', {message = function(conn, data)
    error('The WebSocket callback failed.')
end})
local server = app:listen({host = '127.0.0.1', port = 0})
client = net.connectWebSocket(string.format('ws://127.0.0.1:%d/fault', server.port))
client:on('connected', function() client:send('Hello.') end)
)", "The WebSocket callback failed.", 5},
    FailingCode{"streamCallback", R"(local async = require('async')
local http = require('http')
local app = http.createApp()
app:get('/stream', function(ctx)
    ctx:send('Some bytes.')
end)
local server = app:listen({host = '127.0.0.1', port = 0})
async.spawn(function()
    http.client.stream({url = string.format('http://127.0.0.1:%d/stream', server.port)}, function(chunk)
        error('The stream callback failed.')
    end):await()
end)
)", "The stream callback failed.", 10}),
    [](const ::testing::TestParamInfo<FailingCode>& entry) { return std::string(entry.param.name); });
// clang-format on

} // namespace haylen::lua::core
