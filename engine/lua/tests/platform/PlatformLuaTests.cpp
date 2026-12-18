#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonBytes.hpp"
#include "haylen/platform/Bridge.hpp"
#include "platform/headless/HeadlessDevice.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"
#include "varn/dataview/DataViewJson.h"

namespace haylen::lua::platform {

TEST(PlatformLuaTest, CallsNativeAndLuaHandlersWithPromises) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        async = require('async')
        platform.registerHandler('math.double', function(params) return {value = params.value * 2} end)
        platform.registerHandler('math.fail', function() error('handler failed') end)
        async.spawn(function()
            local doubled = platform.call('math.double', {value = 21}):await()
            local _, failure = platform.call('math.fail'):await()
            local device = platform.call('device.model'):await()
            local _, denied = platform.call('auth.login', {provider = 'email'}):await()
            summary = doubled.value .. ' ' .. tostring(failure.message:find('handler failed') ~= nil) .. ' ' .. device.model .. ' ' .. denied
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return platform.hasHandler('math.double') and not platform.hasHandler('device.model')"), "true");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 1; }));
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, R"({"model": "phone"})");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 2; }));
    EXPECT_EQ(fixture.device().getPlatformCalls()[1].paramsJson, R"({"provider":"email"})");
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[1].id, false, R"("denied")");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), "42 true phone denied");
    EXPECT_NE(fixture.lua("platform.registerHandler('x', 'not a function')").find("error: "), std::string::npos);
}

// A Lua handler ends with its owner or its connection, a later handler of the method replaces it, and a blocked one leaves the method to native code.
TEST(PlatformLuaTest, EndsALuaHandlerWithItsOwnerOrItsConnection) {
    test::LuaFixture fixture;
    fixture.runLua("platform = require('haylen.platform') owned = {} platform.registerHandler('store.buy', function() return 'owned' end, {owner = owned})");
    EXPECT_EQ(fixture.lua("return platform.hasHandler('store.buy')"), "true");
    fixture.runLua("owned = nil collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return platform.hasHandler('store.buy')"), "false");

    fixture.runLua("first = platform.registerHandler('store.buy', function() return 'first' end) second = platform.registerHandler('store.buy', function() return 'second' end)");
    EXPECT_EQ(fixture.lua("return tostring(first.connected) .. ' ' .. tostring(second.connected)"), "false true");
    fixture.runLua("first:disconnect()");
    EXPECT_EQ(fixture.lua("return platform.hasHandler('store.buy')"), "true");

    fixture.runLua("second.blocked = true async = require('async') async.spawn(function() answer = platform.call('store.buy'):await() end)");
    EXPECT_EQ(fixture.lua("return platform.hasHandler('store.buy')"), "false");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 1; }));
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, R"("native")");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return answer ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return answer"), "native");

    fixture.runLua("second:disconnect()");
    EXPECT_EQ(fixture.lua("return tostring(second.connected) .. ' ' .. tostring(platform.hasHandler('store.buy'))"), "false false");
    EXPECT_NE(fixture.lua("platform.registerHandler('store.buy', function() end, {priority = 1})").find("Unknown option \"priority\"."), std::string::npos);
}

// A reply that reaches the bridge between two frames resumes the coroutine that awaits it in the next frame, so an awaited round trip costs one frame.
TEST(PlatformLuaTest, ResumesAnAwaitedCallInTheFrameItsReplyReaches) {
    test::LuaFixture fixture;
    fixture.runLua("platform = require('haylen.platform') async = require('async') async.spawn(function() platform.call('native.echo'):await() resumed = true end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 1; }));
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, "1");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return resumed"), "true");
}

TEST(PlatformLuaTest, SubscribesToNativeEvents) {
    test::LuaFixture fixture;
    fixture.runLua("platform = require('haylen.platform') links = {} connection = platform.on('app.link', function(payload) links[#links + 1] = payload.url end)");
    EXPECT_EQ(fixture.lua("return connection.connected"), "true");

    fixture.engine().getPlatform().emit("app.link", R"({"url": "island://a"})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(links, ',')"), "island://a");

    fixture.runLua("connection:disconnect()");
    EXPECT_EQ(fixture.lua("return connection.connected"), "false");
    fixture.engine().getPlatform().emit("app.link", R"({"url": "island://b"})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #links"), "1");

    // A listener ends with its owner.
    fixture.runLua("owned = {} platform.on('app.link', function(payload) links[#links + 1] = payload.url end, {owner = owned}) owned = nil collectgarbage()");
    fixture.frames(1);
    fixture.engine().getPlatform().emit("app.link", R"({"url": "island://c"})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #links"), "1");
    EXPECT_NE(fixture.lua("platform.on('app.link', function() end, {owner = 1})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("platform.on('app.link', function() end, {priority = 1})").find("Unknown option \"priority\""), std::string::npos);

    fixture.runLua("platform.on('app.crash', function() error('listener failed') end)");
    fixture.engine().getPlatform().emit("app.crash", "{}");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("listener failed"), std::string::npos);
}

TEST(PlatformLuaTest, AnswersCallsAndSendsEventsFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        async = require('async')
        links = {}
        platform.on('app.link', function(payload) links[#links + 1] = payload.url end)
        slow = platform.call('native.slow', {n = 1})
        denied = platform.call('native.denied')
        slowId, deniedId = slow.id, denied.id
        async.spawn(function()
            local value = slow:await()
            local _, failure = denied:await()
            summary = tostring(value.done) .. ' ' .. failure
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return platform.pendingCallCount() .. ' ' .. tostring(math.type(slowId)) .. ' ' .. tostring(slowId ~= deniedId)"), "2 integer true");
    ASSERT_FALSE(fixture.device().getPlatformCalls().empty());
    EXPECT_EQ(fixture.device().getPlatformCalls().back().id, std::stoull(fixture.lua("return deniedId")));

    fixture.runLua("platform.resolve(slowId, true, {done = true}) platform.resolve(deniedId, false, {message = 'no network'})");
    fixture.runLua("platform.emit('app.link', {url = 'island://beach'})");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary .. ' ' .. platform.pendingCallCount() .. ' ' .. table.concat(links, ',')"), "true no network 0 island://beach");
    EXPECT_NE(fixture.lua("platform.emit('app.link', print)").find("cannot be converted to JSON"), std::string::npos);
    EXPECT_NE(fixture.lua("platform.resolve(-1, true)").find("expected a non-negative integer"), std::string::npos);
}

TEST(PlatformLuaTest, FailsCallsWithTypedErrorsTimeoutsAndCancellation) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        async = require('async')
        platform.registerHandler('app.name', function() return 'Island' end)
        platform.registerHandler('app.build', function() return 7 end)
        slow = platform.call('store.slow', {item = 1}, {timeout = 0.05})
        typed = platform.call('store.typed')
        given = platform.call('store.given')
        async.spawn(function()
            async.allSettled({slow.promise, typed.promise, given.promise}):await()
            local _, timeout = slow:await()
            local _, typedError = typed:await()
            local _, cancel = given:await()
            local all = async.all({platform.call('app.name').promise, platform.call('app.build').promise}):await()
            summary = table.concat({timeout.code, timeout.message, typedError.code, typedError.message, typedError.data.retry, cancel.code, tostring(given.done), all[1], all[2]}, '|')
        end)
    )");
    // clang-format on
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 3U);
    fixture.engine().getPlatform().resolve(std::stoull(fixture.lua("return typed.id")), false, R"({"message": "The store is closed.", "code": "closed", "data": {"retry": 30}})");
    EXPECT_EQ(fixture.lua("return given:cancel()"), "true");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), "timeout|The platform call \"store.slow\" timed out.|closed|The store is closed.|30|cancelled|true|Island|7");
    EXPECT_EQ(fixture.device().getCancelledCalls(), (std::vector<std::uint64_t>{std::stoull(fixture.lua("return given.id")), std::stoull(fixture.lua("return slow.id"))}));
    EXPECT_EQ(fixture.lua("return given:cancel()"), "false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(fixture.lua("return platform.call('store.slow', nil, {}).done"), "false");
    EXPECT_NE(fixture.lua("platform.call('store.slow', nil, {timeout = 0})").find("positive number of seconds"), std::string::npos);
    EXPECT_NE(fixture.lua("platform.call('store.slow', nil, {timeout = 'soon'})").find("timeout"), std::string::npos);
    EXPECT_NE(fixture.lua("platform.call('store.slow', nil, {deadline = 1})").find("deadline"), std::string::npos);
}

TEST(PlatformLuaTest, SendsCallsAndRetainsEventsFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        tracked = {}
        platform.registerHandler('analytics.track', function(params) tracked[#tracked + 1] = params.name return true end)
        platform.send('analytics.track', {name = 'start'})
        platform.send('store.restore')
        platform.emit('app.opened', {url = 'island://a'}, {retain = true})
        platform.emit('app.opened', {url = 'island://b'}, {retain = false})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(tracked, ',') .. ' ' .. platform.pendingCallCount()"), "start 0");
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    EXPECT_EQ(fixture.device().getPlatformCalls().front().method, "store.restore");
    EXPECT_EQ(fixture.device().getPlatformCalls().front().paramsJson, "{}");
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls().front().id, true, "true");
    fixture.frames(1);

    // The retained event waited for the listener that connected after it, and the plain one was dropped.
    fixture.runLua("opened = {} platform.on('app.opened', function(payload) opened[#opened + 1] = payload.url end)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(opened, ',') .. ' ' .. platform.pendingCallCount()"), "island://a 0");
    EXPECT_NE(fixture.lua("platform.emit('app.opened', {}, {keep = true})").find("keep"), std::string::npos);
    EXPECT_NE(fixture.lua("platform.emit('app.opened', {}, true)").find("table expected"), std::string::npos);
    EXPECT_NE(fixture.lua("platform.send('')").find("A platform call needs a method name."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(PlatformLuaTest, SendsAndReceivesBytesNextToJson) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        async = require('async')
        png = '\137PNG\r\n\26\n' .. string.char(0, 255)
        marked = platform.bytes(png)
        platform.registerHandler('image.echo', function(params)
            return {image = platform.bytes(params.image), same = params.image == png, caption = params.caption}
        end)
        frames = {}
        platform.on('camera.frame', function(payload) frames[#frames + 1] = payload.jpeg end)
        stored = platform.call('store.photo', {photo = marked, name = 'shot.png', tags = {platform.bytes('a'), 'b'}})
        async.spawn(function()
            local echoed = platform.call('image.echo', {image = marked, caption = png}):await()
            local sizes = stored:await()
            summary = table.concat({tostring(echoed.same), tostring(echoed.image == png), tostring(echoed.caption == png), sizes.small, sizes.big}, ' ')
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return marked.size .. ' ' .. getmetatable(marked)"), "10 haylen.Bytes");

    // The marked strings cross as buffers, while a plain string with the same bytes stays text.
    const auto bytesOf = [](std::string_view text) { return std::vector<std::byte>(reinterpret_cast<const std::byte*>(text.data()), reinterpret_cast<const std::byte*>(text.data()) + text.size()); };
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    const haylen::platform::HeadlessDevice::PlatformCall& stored = fixture.device().getPlatformCalls()[0];
    const haylen::core::Json params = haylen::core::Json::parse(stored.paramsJson);
    ASSERT_EQ(stored.buffers.size(), 2U);
    const std::optional<std::size_t> photo = haylen::core::JsonBytes::findReference(params.at("photo"));
    const std::optional<std::size_t> tag = haylen::core::JsonBytes::findReference(params.at("tags").at(0));
    ASSERT_TRUE(photo.has_value());
    ASSERT_TRUE(tag.has_value());
    ASSERT_LT(*photo, stored.buffers.size());
    ASSERT_LT(*tag, stored.buffers.size());
    EXPECT_EQ(stored.buffers[*photo], bytesOf(std::string("\x89PNG\r\n\x1A\n\0\xFF", 10)));
    EXPECT_EQ(stored.buffers[*tag], bytesOf("a"));
    EXPECT_EQ(params.at("name"), "shot.png");

    fixture.engine().getPlatform().resolve(stored.id, true, R"({"small": {"$bytes": 1}, "big": {"$bytes": 0}})", {bytesOf("big"), bytesOf("small")});
    fixture.engine().getPlatform().emit("camera.frame", R"({"jpeg": {"$bytes": 0}})", {bytesOf("frame one")});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary .. ' ' .. frames[1]"), "true true true small big frame one");

    // Lua sends bytes in events the way native code does.
    fixture.runLua("platform.emit('camera.frame', {jpeg = platform.bytes('frame two')})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return frames[2]"), "frame two");
    EXPECT_NE(fixture.lua("platform.bytes({})").find("string expected"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.storage').writeJson('bytes.json', {platform.bytes('a')})").find("cannot be converted to JSON"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(PlatformLuaTest, SharesDataViewsWithNativeCodeWithoutCopies) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        dataview = require('dataview')
        graphics = require('haylen.graphics')
        async = require('async')
        view = dataview.from('frame')
        platform.registerHandler('view.echo', function(params) return {view = params.view} end)
        shown = platform.call('camera.show', {frame = view})
        async.spawn(function()
            local echoed = platform.call('view.echo', {view = view}):await()
            local answer = shown:await()
            local texture = graphics.newTexture(1, 1, {dynamic = true})
            texture:update(answer.pixels)
            summary = table.concat({tostring(echoed.view == view), view:read(), answer.pixels:read(), tostring(dataview.is(answer.pixels))}, ' ')
        end)
    )");
    // clang-format on

    // Native code reads the bytes of Lua in place and writes into them, and Lua sees the change in its own view.
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    const haylen::platform::HeadlessDevice::PlatformCall& shown = fixture.device().getPlatformCalls()[0];
    ASSERT_EQ(shown.views.size(), 1U);
    EXPECT_EQ(haylen::core::Json::parse(shown.paramsJson).at("frame").at("size"), 5);
    std::memcpy(shown.views[0].data(), "FRAME", 5);

    varn::dataview::DataView pixels = varn::dataview::DataView::allocate(4);
    std::memcpy(pixels.data(), "\x01\x02\x03\xFF", 4);
    fixture.engine().getPlatform().resolve(shown.id, true, haylen::core::Json{{"pixels", varn::dataview::DataViewJson::write(pixels)}}.dump());
    pixels.reset();
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), "true FRAME \x01\x02\x03\xFF true");

    // A released view never crosses, plain JSON of the app never holds one, and bytes come only as strings and live views.
    EXPECT_NE(fixture.lua("local released = dataview.new(1) released:release() platform.call('camera.show', {frame = released})").find("A data view that was released cannot cross the platform bridge."), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.storage').writeJson('view.json', {view})").find("cannot be converted to JSON"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newTexture(1, 1, {dynamic = true}):update({})").find("Bytes come as a string, a float buffer or a data view that was not released, not as a table."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(PlatformLuaTest, ReceivesTheBatchedEventsOfAFrameAsOneList) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        lists = {}
        platform.on('gps.fix', function(fixes) lists[#lists + 1] = fixes end)
        for index = 1, 3 do
            platform.emit('gps.fix', {n = index}, {batched = true})
        end
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #lists .. ' ' .. #lists[1] .. ' ' .. lists[1][2].n"), "1 3 2");

    for (int index = 1; index <= 100; ++index) {
        fixture.engine().getPlatform().emit("gps.fix", haylen::core::Json{{"n", index}}.dump(), {}, {.batched = true});
    }

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #lists .. ' ' .. #lists[2] .. ' ' .. lists[2][1].n .. ' ' .. lists[2][100].n"), "2 100 1 100");

    // A retained batch waits for the first listener as the list of its frame.
    fixture.runLua("platform.emit('late.fix', {n = 1}, {batched = true, retain = true}) platform.emit('late.fix', {n = 2}, {batched = true, retain = true})");
    fixture.frames(1);
    fixture.runLua("late = {} platform.on('late.fix', function(fixes) late[#late + 1] = #fixes end)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(late, ',')"), "2");
}

TEST(PlatformLuaTest, HandsPluginModulesTheHandlesOfTheirPlugins) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"ads-kit": {"parameters": {"testMode": true}}, "sign-in": {}}})"},
        {"plugins/ads-kit/plugin.json", R"({"contract": 1, "id": "ads-kit", "version": "1.2.0", "platforms": ["ios"], "parameters": {"testMode": {"type": "boolean", "default": false}, "placement": {"type": "string", "default": "bottom"}, "appId": {"type": "string"}}})"},
        {"plugins/sign-in/plugin.json", R"({"contract": 1, "id": "sign-in", "version": "2.0", "platforms": ["ios"]})"},
        {"plugins/ads-kit/source/init.lua", "local handle = require('haylen.platform').plugin('ads-kit') return {handle = handle}"},
    });
    // clang-format on
    fixture.device().setNativePlugins({"ads-kit"});
    // clang-format off
    fixture.runLua(R"(
        platform = require('haylen.platform')
        ads = require('ads-kit').handle
        closed = {}
        connection = ads:on('closed', function(payload) closed[#closed + 1] = payload.reason end)
        shown = ads:call('show', {format = 'banner'}, {timeout = 30})
        ads:send('track', {name = 'opened'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat({ads.id, ads.version, tostring(ads.native), getmetatable(ads)}, ' ')"), "ads-kit 1.2.0 true haylen.AppPlugin");
    EXPECT_EQ(fixture.lua("return table.concat({tostring(ads.config.testMode), ads.config.placement, tostring(ads.config.appId)}, ' ')"), "true bottom nil");
    EXPECT_EQ(fixture.lua("local all = platform.plugins() return table.concat({#all, all[1].id, all[1].version, tostring(all[1].native), all[2].id, all[2].version, tostring(all[2].native)}, ' ')"), "2 ads-kit 1.2.0 true sign-in 2.0 false");
    EXPECT_EQ(fixture.lua("return tostring(platform.plugin('sign-in').native)"), "false");

    // Calls, sends and events of the handle carry the id of the plugin in front of their names, and a send creates no call.
    const std::vector<haylen::platform::HeadlessDevice::PlatformCall>& calls = fixture.device().getPlatformCalls();
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(calls[0].method, "ads-kit.show");
    EXPECT_EQ(calls[0].paramsJson, R"({"format":"banner"})");
    EXPECT_EQ(calls[1].method, "ads-kit.track");
    EXPECT_EQ(fixture.lua("return platform.pendingCallCount()"), "1");
    fixture.engine().getPlatform().resolve(calls[1].id, false, R"("dropped")");
    fixture.engine().getPlatform().resolve(calls[0].id, true, R"({"shown": true})");
    fixture.engine().getPlatform().emit("ads-kit.closed", R"({"reason": "dismissed"})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat({tostring(shown.done), table.concat(closed, ','), platform.pendingCallCount()}, ' ')"), "true dismissed 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_NE(fixture.lua("platform.plugin('crash-kit')").find("The plugin \"crash-kit\" is not among the plugins of \"haylen.json\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ads:call('')").find("A method or event of the plugin \"ads-kit\" needs a name."), std::string::npos);
    EXPECT_NE(fixture.lua("ads:on('closed', 3)").find("function expected"), std::string::npos);
    EXPECT_NE(fixture.lua("ads.id = 'other'").find("error: "), std::string::npos);
}

TEST(PlatformLuaTest, ExplainsPluginManifestsItCannotRead) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"broken": {}, "unversioned": {}}})"},
        {"plugins/broken/plugin.json", "{"},
        {"plugins/unversioned/plugin.json", R"({"contract": 1, "id": "unversioned", "platforms": ["ios"]})"},
    });
    // clang-format on
    fixture.runLua("platform = require('haylen.platform')");
    EXPECT_NE(fixture.lua("platform.plugin('broken')").find("The file \"plugins/broken/plugin.json\" is not valid JSON, since it ends before its last value is complete."), std::string::npos);
    EXPECT_NE(fixture.lua("platform.plugins()").find("The file \"plugins/broken/plugin.json\" is not valid JSON, since it ends before its last value is complete."), std::string::npos);
    fixture.package().setFile("plugins/broken/plugin.json", test::TestFiles::bytes(R"({"contract": 1, "id": "broken", "version": "1", "platforms": ["ios"]})"));
    EXPECT_NE(fixture.lua("platform.plugin('unversioned')").find("The file \"plugins/unversioned/plugin.json\" of the package has no version."), std::string::npos);
}

TEST(PlatformLuaTest, CppCallsToLuaHandlersReturnErrorsInsteadOfCrashing) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.platform').registerHandler('bad.result', function() return {callback = print} end)");

    haylen::platform::Bridge::Result received;
    fixture.engine().getPlatform().call("bad.result", {}, [&](haylen::platform::Bridge::Result result) { received = std::move(result); });
    fixture.frames(1);
    EXPECT_FALSE(received.ok);
    EXPECT_NE(received.error.message.find("cannot be converted to JSON"), std::string::npos);
}

} // namespace haylen::lua::platform
