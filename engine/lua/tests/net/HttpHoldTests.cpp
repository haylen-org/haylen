#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::net {

// The plugin file of a Lua plugin holds a request until a task of the app brings the key, and changes it meanwhile through the client of the service.
TEST(HttpHoldTest, APluginOfLuaHoldsARequestUntilItsKeyArrives) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"keys": {}}})"},
        {"plugins/keys/plugin.json", R"({"contract": 1, "id": "keys", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"wraps": ["haylen.net.Http"], "contributes": ["haylen.net.HttpInterceptors"]}}})"},
        {"plugins/keys/source/plugin.lua", R"(
            local async = require('async')
            local Keys = {}
            local http

            Keys.wraps = {['haylen.net.Http'] = function(inner)
                http = inner
                return setmetatable({}, {__index = function(_, name)
                    return function(_, ...) return inner[name](inner, ...) end
                end})
            end}

            local Renewal = {}

            function Renewal:prepare(request)
                local hold = http:hold(request, {seconds = 10, reason = 'a new key'})
                async.spawn(function()
                    async.sleep(20):await()
                    http:setHeader(request, 'X-Key', 'renewed')
                    http:releaseHold(hold)
                    late = select(2, pcall(http.releaseHold, http, hold))
                end)
            end

            function Renewal:complete() end
            function Renewal:hearsContent() return false end

            Keys.contributes = {['haylen.net.HttpInterceptors'] = {{name = 'keys.Renewal', interceptor = Renewal}}}
            return Keys
        )"},
        {"source/main.lua", R"(
            local async, http = require('async'), require('http')
            local app = http.createApp()
            app:get('/key', function(ctx) ctx:text('The key is ' .. (ctx.request.headers['X-Key'] or 'missing') .. '.') end)
            local base = 'http://127.0.0.1:' .. app:listen({host = '127.0.0.1', port = 0}).port
            async.spawn(function() body = http.client.get(base .. '/key'):await().body end)
        )"},
    });
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return body") != "nil"; }));
    EXPECT_EQ(fixture.lua("return body"), "The key is renewed.");
    EXPECT_NE(fixture.lua("return tostring(late)").find("ended already"), std::string::npos);
}

} // namespace haylen::lua::net
