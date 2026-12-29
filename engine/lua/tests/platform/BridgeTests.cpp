#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/JsonBytes.hpp"
#include "haylen/platform/Bridge.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestDevice.hpp"
#include "support/TestFiles.hpp"
#include "varn/dataview/DataViewJson.h"

namespace haylen::lua::platform {

TEST(BridgeTest, CallsNativeMethodsAndAwaitsTheirPromises) {
    test::LuaFixture fixture;
    // clang-format off
    const haylen::core::Connection doubling = fixture.engine().getPlatform().addHandler("math.double", [](const haylen::platform::Bridge::Payload& params, const haylen::platform::Bridge::Reply& reply) {
        reply(haylen::platform::Bridge::Payload{.json = {{"value", params.json.at("value").get<int>() * 2}}});
    });
    fixture.runLua(R"(
        bridge = require('haylen.bridge')
        async = require('async')
        async.spawn(function()
            local doubled = bridge.callAsync('math.double', {value = 21}):await()
            local device = bridge.callAsync('device.model'):await()
            local answer, message, failure = bridge.callAsync('auth.login', {provider = 'email'}):await()
            summary = table.concat({doubled.value, device.model, tostring(answer), message, failure.message, failure.code, failure.data.provider}, ' ')
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 1; }));
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, R"({"model": "phone"})");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 2; }));
    EXPECT_EQ(fixture.device().getPlatformCalls()[1].paramsJson, R"({"provider":"email"})");
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[1].id, false, R"({"message": "No.", "code": "denied", "data": {"provider": "email"}})");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), "42 phone nil No. No. denied email");
    EXPECT_NE(fixture.lua("bridge.callAsync('')").find("A platform call needs a method name."), std::string::npos);
}

// The headless player runs no native parts of plugins, so an app that awaits a method that nobody answers goes on with the failure, and so does one that opens a screen that nobody adds.
TEST(BridgeTest, FailsTheCallsAndScreensThatNobodyAnswersOnTheHeadlessPlayer) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"shop": {}}})"},
        {"plugins/shop/plugin.json", R"({"contract": 1, "id": "shop", "version": "1.0.0", "platforms": ["ios"]})"},
    }, nullptr, {.nativeParts = test::TestDevice::NativeParts::None});
    fixture.runLua(R"(
        local shop = require('haylen.bridge').plugin('shop')
        require('async').spawn(function()
            local _, _, call = shop:callAsync('purchase'):await()
            local _, _, screen = shop:openScreenAsync('paywall'):await()
            summary = call.code .. ' ' .. call.message .. ' ' .. screen.code
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), R"(noHandler Nothing answers "shop.purchase" on this platform. Check that "plugins" of "haylen.json" lists the plugin that adds it, that the plugin supports this platform and that the name is right. noHandler)");
}

// A reply that reaches the bridge between two frames resumes the coroutine that awaits it in the next frame, so an awaited round trip costs one frame.
TEST(BridgeTest, ResumesAnAwaitedCallInTheFrameItsReplyReaches) {
    test::LuaFixture fixture;
    fixture.runLua("bridge = require('haylen.bridge') async = require('async') async.spawn(function() bridge.callAsync('native.echo'):await() resumed = true end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.device().getPlatformCalls().size() == 1; }));
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, true, "1");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return resumed"), "true");
}

TEST(BridgeTest, ListensToNativeEvents) {
    test::LuaFixture fixture;
    fixture.runLua("bridge = require('haylen.bridge') links = {} connection = bridge.on('app.link', function(payload) links[#links + 1] = payload.url end)");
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
    fixture.runLua("owned = {} bridge.on('app.link', function(payload) links[#links + 1] = payload.url end, {owner = owned}) owned = nil collectgarbage()");
    fixture.frames(1);
    fixture.engine().getPlatform().emit("app.link", R"({"url": "island://c"})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #links"), "1");
    EXPECT_NE(fixture.lua("bridge.on('app.link', function() end, {owner = 1})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("bridge.on('app.link', function() end, {priority = 1})").find("Unknown option \"priority\""), std::string::npos);

    fixture.runLua("bridge.on('app.crash', function() error('listener failed') end)");
    fixture.engine().getPlatform().emit("app.crash", "{}");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("listener failed"), std::string::npos);
}

TEST(BridgeTest, FailsCallsWithTypedErrorsTimeoutsAndCancellation) {
    test::LuaFixture fixture;
    // clang-format off
    const haylen::core::Connection name = fixture.engine().getPlatform().addHandler("app.name", [](const haylen::platform::Bridge::Payload&, const haylen::platform::Bridge::Reply& reply) {
        reply(haylen::platform::Bridge::Payload{.json = "Island"});
    });
    const haylen::core::Connection build = fixture.engine().getPlatform().addHandler("app.build", [](const haylen::platform::Bridge::Payload&, const haylen::platform::Bridge::Reply& reply) {
        reply(haylen::platform::Bridge::Payload{.json = 7});
    });
    fixture.runLua(R"(
        bridge = require('haylen.bridge')
        haylen = require('haylen')
        async = require('async')
        cancellation = haylen.newCancellation()
        slow = bridge.callAsync('store.slow', {item = 1}, {timeout = 0.05})
        typed = bridge.callAsync('store.typed')
        given = bridge.callAsync('store.given', nil, {cancel = cancellation})
        async.spawn(function()
            async.allSettled({slow, typed, given}):await()
            local _, _, timeout = slow:await()
            local _, _, typedError = typed:await()
            local _, _, cancelled = given:await()
            local all = async.all({bridge.callAsync('app.name'), bridge.callAsync('app.build')}):await()
            summary = table.concat({timeout.code, timeout.message, typedError.code, typedError.message, typedError.data.retry, cancelled.code, all[1], all[2]}, '|')
        end)
    )");
    // clang-format on
    const std::vector<test::TestDevice::PlatformCall>& calls = fixture.device().getPlatformCalls();
    ASSERT_EQ(calls.size(), 3U);
    fixture.engine().getPlatform().resolve(calls[1].id, false, R"({"message": "The store is closed.", "code": "closed", "data": {"retry": 30}})");
    EXPECT_EQ(fixture.lua("return tostring(cancellation.cancelled)"), "false");
    fixture.runLua("cancellation:cancel()");
    EXPECT_EQ(fixture.lua("return tostring(cancellation.cancelled)"), "true");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return summary ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return summary"), "timeout|The platform call \"store.slow\" timed out.|closed|The store is closed.|30|cancelled|Island|7");
    EXPECT_EQ(fixture.device().getCancelledCalls(), (std::vector<std::uint64_t>{calls[2].id, calls[0].id}));

    // A cancellation that was cancelled gives up a new call before it reaches native code, the end of the owner of a call gives it up, and neither stops the app while nothing awaits them.
    fixture.runLua("late = bridge.callAsync('store.late', nil, {cancel = cancellation}) owned = {} bridge.callAsync('store.owned', nil, {owner = owned}) owned = nil collectgarbage()");
    ASSERT_EQ(calls.size(), 4U);
    EXPECT_EQ(calls[3].method, "store.owned");
    fixture.frames(2);
    EXPECT_EQ(fixture.device().getCancelledCalls(), (std::vector<std::uint64_t>{calls[2].id, calls[0].id, calls[3].id}));
    EXPECT_EQ(fixture.lua("return late:isDone()"), "true");
    EXPECT_EQ(fixture.engine().getPlatform().getPendingCallCount(), 0U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_NE(fixture.lua("bridge.callAsync('store.slow', nil, {timeout = 0})").find("The timeout of a bridge call is a positive number of seconds, at most a year."), std::string::npos);
    EXPECT_NE(fixture.lua("bridge.callAsync('store.slow', nil, {timeout = 1e300})").find("The timeout of a bridge call is a positive number of seconds, at most a year."), std::string::npos);
    EXPECT_NE(fixture.lua("bridge.callAsync('store.slow', nil, {timeout = 'soon'})").find("timeout"), std::string::npos);
    EXPECT_NE(fixture.lua("bridge.callAsync('store.slow', nil, {deadline = 1})").find("Unknown option \"deadline\"."), std::string::npos);
    EXPECT_NE(fixture.lua("bridge.callAsync('store.slow', nil, {cancel = 1})").find("haylen.Cancellation"), std::string::npos);
}

// An answer or the data of a failure that nests deeper than Lua takes ends the call, which never leaves its coroutine waiting.
TEST(BridgeTest, EndsACallWhoseAnswerNestsDeeperThanLuaTakes) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        bridge = require('haylen.bridge')
        require('async').spawn(function()
            local _, _, failure = bridge.callAsync('store.deep'):await()
            answered = failure.code
            local _, _, refused = bridge.callAsync('store.refused'):await()
            failed = refused.code .. ' ' .. tostring(refused.data)
        end)
    )");
    // clang-format on
    const std::vector<test::TestDevice::PlatformCall>& calls = fixture.device().getPlatformCalls();
    const std::string deep = std::string(200, '[') + std::string(200, ']');
    ASSERT_EQ(calls.size(), 1U);
    fixture.engine().getPlatform().resolve(calls[0].id, true, deep);
    ASSERT_TRUE(fixture.frameUntil([&] { return calls.size() == 2; }));
    EXPECT_EQ(fixture.lua("return answered"), "invalidJson");

    fixture.engine().getPlatform().resolve(calls[1].id, false, R"({"message": "The store is closed.", "code": "closed", "data": )" + deep + "}");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return failed ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return failed"), "closed nil");
}

// A failure that nothing awaits still stops the app, unless it is a cancellation, which the app asked for.
TEST(BridgeTest, StopsTheAppForAnUnobservedFailureThatIsNoCancellation) {
    test::LuaFixture fixture;
    fixture.runLua("bridge = require('haylen.bridge') bridge.callAsync('store.buy')");
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls()[0].id, false, R"({"message": "The card was declined.", "code": "declined"})");

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("The card was declined."), std::string::npos);
}

TEST(BridgeTest, SendsCallsWithoutPromises) {
    test::LuaFixture fixture;
    std::vector<std::string> tracked;
    // clang-format off
    const haylen::core::Connection tracking = fixture.engine().getPlatform().addHandler("analytics.track", [&tracked](const haylen::platform::Bridge::Payload& params, const haylen::platform::Bridge::Reply& reply) {
        tracked.push_back(params.json.at("name").get<std::string>());
        reply(haylen::core::Failure{.message = "Nothing reads the answer of a send."});
    });
    // clang-format on
    fixture.runLua("bridge = require('haylen.bridge') returned = select('#', bridge.send('analytics.track', {name = 'start'})) bridge.send('store.restore')");
    EXPECT_EQ(tracked, std::vector<std::string>{"start"});
    EXPECT_EQ(fixture.lua("return returned"), "0");
    EXPECT_EQ(fixture.engine().getPlatform().getPendingCallCount(), 0U);

    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    EXPECT_EQ(fixture.device().getPlatformCalls().front().method, "store.restore");
    EXPECT_EQ(fixture.device().getPlatformCalls().front().paramsJson, "{}");
    fixture.engine().getPlatform().resolve(fixture.device().getPlatformCalls().front().id, false, R"("The store is closed.")");
    fixture.frames(1);

    // A retained event waits for the listener that connects after it, and a plain one is dropped.
    fixture.engine().getPlatform().emit("app.opened", R"({"url": "island://a"})", {}, {.retain = true});
    fixture.engine().getPlatform().emit("app.opened", R"({"url": "island://b"})");
    fixture.frames(1);
    fixture.runLua("opened = {} bridge.on('app.opened', function(payload) opened[#opened + 1] = payload.url end)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(opened, ',')"), "island://a");
    EXPECT_NE(fixture.lua("bridge.send('')").find("A platform call needs a method name."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(BridgeTest, SendsAndReceivesBytesNextToJson) {
    test::LuaFixture fixture;
    std::optional<haylen::platform::Bridge::Payload> echoed;
    // clang-format off
    const haylen::core::Connection echo = fixture.engine().getPlatform().addHandler("image.echo", [&echoed](const haylen::platform::Bridge::Payload& params, const haylen::platform::Bridge::Reply& reply) {
        echoed = params;
        reply(params);
    });
    fixture.runLua(R"(
        bridge = require('haylen.bridge')
        async = require('async')
        png = '\137PNG\r\n\26\n' .. string.char(0, 255)
        marked = bridge.bytes(png)
        frames = {}
        bridge.on('camera.frame', function(payload) frames[#frames + 1] = payload.jpeg end)
        stored = bridge.callAsync('store.photo', {photo = marked, name = 'shot.png', tags = {bridge.bytes('a'), 'b'}})
        async.spawn(function()
            local answer = bridge.callAsync('image.echo', {image = marked, caption = png}):await()
            local sizes = stored:await()
            summary = table.concat({tostring(answer.image == png), tostring(answer.caption == png), sizes.small, sizes.big}, ' ')
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return marked.size .. ' ' .. getmetatable(marked)"), "10 haylen.Bytes");

    // The marked strings cross as buffers, while a plain string with the same bytes stays text.
    const auto bytesOf = [](std::string_view text) { return std::vector<std::byte>(reinterpret_cast<const std::byte*>(text.data()), reinterpret_cast<const std::byte*>(text.data()) + text.size()); };
    ASSERT_TRUE(echoed.has_value());
    ASSERT_EQ(echoed->buffers.size(), 1U);
    EXPECT_EQ(echoed->buffers[0], bytesOf(std::string("\x89PNG\r\n\x1A\n\0\xFF", 10)));
    EXPECT_TRUE(echoed->json.at("caption").is_string());

    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    const test::TestDevice::PlatformCall& stored = fixture.device().getPlatformCalls()[0];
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
    EXPECT_EQ(fixture.lua("return summary .. ' ' .. frames[1]"), "true true small big frame one");
    EXPECT_NE(fixture.lua("bridge.bytes({})").find("string expected"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.storage').writeJson('bytes.json', {bridge.bytes('a')})").find("cannot be converted to JSON"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(BridgeTest, SharesDataViewsWithNativeCodeWithoutCopies) {
    test::LuaFixture fixture;
    // clang-format off
    const haylen::core::Connection echo = fixture.engine().getPlatform().addHandler("view.echo", [](const haylen::platform::Bridge::Payload& params, const haylen::platform::Bridge::Reply& reply) {
        reply(params);
    });
    fixture.runLua(R"(
        bridge = require('haylen.bridge')
        dataview = require('dataview')
        graphics = require('haylen.graphics')
        async = require('async')
        view = dataview.from('frame')
        shown = bridge.callAsync('camera.show', {frame = view})
        async.spawn(function()
            local echoed = bridge.callAsync('view.echo', {view = view}):await()
            local answer = shown:await()
            local texture = graphics.newTexture(1, 1, {dynamic = true})
            texture:update(answer.pixels)
            summary = table.concat({tostring(echoed.view == view), view:read(), answer.pixels:read(), tostring(dataview.is(answer.pixels))}, ' ')
        end)
    )");
    // clang-format on

    // Native code reads the bytes of Lua in place and writes into them, and Lua sees the change in its own view.
    ASSERT_EQ(fixture.device().getPlatformCalls().size(), 1U);
    const test::TestDevice::PlatformCall& shown = fixture.device().getPlatformCalls()[0];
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
    EXPECT_NE(fixture.lua("local released = dataview.new(1) released:release() bridge.callAsync('camera.show', {frame = released})").find("A data view that was released cannot cross the platform bridge."), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.storage').writeJson('view.json', {view})").find("cannot be converted to JSON"), std::string::npos);
    EXPECT_NE(fixture.lua("graphics.newTexture(1, 1, {dynamic = true}):update({})").find("Bytes come as a string, a float buffer or a data view that was not released, not as a table."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(BridgeTest, ReceivesTheBatchedEventsOfAFrameAsOneList) {
    test::LuaFixture fixture;
    fixture.runLua("bridge = require('haylen.bridge') lists = {} bridge.on('gps.fix', function(fixes) lists[#lists + 1] = fixes end)");
    for (int index = 1; index <= 100; ++index) {
        fixture.engine().getPlatform().emit("gps.fix", haylen::core::Json{{"n", index}}.dump(), {}, {.batched = true});
    }

    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #lists .. ' ' .. #lists[1] .. ' ' .. lists[1][1].n .. ' ' .. lists[1][100].n"), "1 100 1 100");

    // A retained batch waits for the first listener as the list of its frame.
    fixture.engine().getPlatform().emit("late.fix", R"({"n": 1})", {}, {.retain = true, .batched = true});
    fixture.engine().getPlatform().emit("late.fix", R"({"n": 2})", {}, {.retain = true, .batched = true});
    fixture.frames(1);
    fixture.runLua("late = {} bridge.on('late.fix', function(fixes) late[#late + 1] = #fixes end)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(late, ',')"), "2");
}

TEST(BridgeTest, HandsPluginModulesTheHandlesOfTheirPlugins) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"ads-kit": {"parameters": {"testMode": true}, "settings": {"style": "dark", "sizes": [320, 728]}}, "sign-in": {}}})"},
        {"plugins/ads-kit/plugin.json", R"({"contract": 1, "id": "ads-kit", "version": "1.2.0", "platforms": ["ios"], "parameters": {"testMode": {"type": "boolean", "default": false}, "placement": {"type": "string", "default": "bottom"}, "appId": {"type": "string"}}})"},
        {"plugins/sign-in/plugin.json", R"({"contract": 1, "id": "sign-in", "version": "2.0", "platforms": ["ios"]})"},
        {"plugins/ads-kit/source/init.lua", "local handle = require('haylen.bridge').plugin('ads-kit') return {handle = handle}"},
    });
    // clang-format on
    fixture.device().setNativePlugins({"ads-kit"});
    // clang-format off
    fixture.runLua(R"(
        bridge = require('haylen.bridge')
        ads = require('ads-kit').handle
        closed = {}
        connection = ads:on('closed', function(payload) closed[#closed + 1] = payload.reason end)
        shown = ads:callAsync('show', {format = 'banner'}, {timeout = 30})
        ads:send('track', {name = 'opened'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat({ads.id, ads.version, tostring(ads.native), getmetatable(ads)}, ' ')"), "ads-kit 1.2.0 true haylen.NativePlugin");
    EXPECT_EQ(fixture.lua("return table.concat({tostring(ads.parameters.testMode), ads.parameters.placement, tostring(ads.parameters.appId)}, ' ')"), "true bottom nil");
    EXPECT_EQ(fixture.lua("return ads.settings.style .. ' ' .. ads.settings.sizes[2] .. ' ' .. tostring(next(bridge.plugin('sign-in').settings))"), "dark 728 nil");
    EXPECT_EQ(fixture.lua("local all = bridge.plugins() return table.concat({#all, all[1].id, all[1].version, tostring(all[1].native), all[2].id, all[2].version, tostring(all[2].native)}, ' ')"), "2 ads-kit 1.2.0 true sign-in 2.0 false");
    EXPECT_EQ(fixture.lua("return tostring(bridge.plugin('sign-in').native)"), "false");

    // Calls, sends and events of the handle carry the id of the plugin in front of their names, and a send creates no pending call.
    const std::vector<test::TestDevice::PlatformCall>& calls = fixture.device().getPlatformCalls();
    ASSERT_EQ(calls.size(), 2U);
    EXPECT_EQ(calls[0].method, "ads-kit.show");
    EXPECT_EQ(calls[0].paramsJson, R"({"format":"banner"})");
    EXPECT_EQ(calls[1].method, "ads-kit.track");
    EXPECT_EQ(fixture.engine().getPlatform().getPendingCallCount(), 1U);
    fixture.engine().getPlatform().resolve(calls[1].id, false, R"("dropped")");
    fixture.engine().getPlatform().resolve(calls[0].id, true, R"({"shown": true})");
    fixture.engine().getPlatform().emit("ads-kit.closed", R"({"reason": "dismissed"})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(shown:isDone()) .. ' ' .. table.concat(closed, ',')"), "true dismissed");
    EXPECT_EQ(fixture.engine().getPlatform().getPendingCallCount(), 0U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_NE(fixture.lua("bridge.plugin('crash-kit')").find("The plugin \"crash-kit\" is not among the plugins of \"haylen.json\"."), std::string::npos);
    EXPECT_NE(fixture.lua("ads:callAsync('')").find("A method or event of the plugin \"ads-kit\" needs a name."), std::string::npos);
    EXPECT_NE(fixture.lua("ads:on('closed', 3)").find("function expected"), std::string::npos);
    EXPECT_NE(fixture.lua("ads.id = 'other'").find("error: "), std::string::npos);
}

// An app does not load with a manifest that the engine cannot read, and one that breaks while the app plays, such as a file that a developer saves half written, fails the calls that read it.
TEST(BridgeTest, ExplainsPluginManifestsItCannotRead) {
    const std::string app = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"broken": {}, "unversioned": {}}})";
    const std::string broken = R"({"contract": 1, "id": "broken", "version": "1", "platforms": ["ios"]})";
    const std::string unversioned = R"({"contract": 1, "id": "unversioned", "version": "1", "platforms": ["ios"]})";
    {
        test::LuaFixture refused({{"haylen.json", app}, {"plugins/broken/plugin.json", "{"}, {"plugins/unversioned/plugin.json", unversioned}});
        refused.frames(1);
        ASSERT_NE(refused.engine().getError(), nullptr);
        EXPECT_NE(std::string(refused.engine().getError()->what()).find("The app could not be loaded. The file \"plugins/broken/plugin.json\" is not valid JSON, since it ends before its last value is complete."), std::string::npos) << refused.engine().getError()->what();
    }

    test::LuaFixture fixture({{"haylen.json", app}, {"plugins/broken/plugin.json", broken}, {"plugins/unversioned/plugin.json", unversioned}});
    fixture.runLua("bridge = require('haylen.bridge')");
    fixture.package().setFile("plugins/broken/plugin.json", test::TestFiles::bytes("{"));
    fixture.package().setFile("plugins/unversioned/plugin.json", test::TestFiles::bytes(R"({"contract": 1, "id": "unversioned", "platforms": ["ios"]})"));
    EXPECT_NE(fixture.lua("bridge.plugin('broken')").find("The file \"plugins/broken/plugin.json\" is not valid JSON, since it ends before its last value is complete."), std::string::npos);
    EXPECT_NE(fixture.lua("bridge.plugins()").find("The file \"plugins/broken/plugin.json\" is not valid JSON, since it ends before its last value is complete."), std::string::npos);
    fixture.package().setFile("plugins/broken/plugin.json", test::TestFiles::bytes(broken));
    EXPECT_NE(fixture.lua("bridge.plugin('unversioned')").find("The file \"plugins/unversioned/plugin.json\" of the package has no version."), std::string::npos);
}

} // namespace haylen::lua::platform
