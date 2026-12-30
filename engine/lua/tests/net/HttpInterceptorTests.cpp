#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorProvider.hpp"
#include "haylen/net/HttpInterceptorsClient.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua::net {

// The requests that a script sends with the module `http` pass through the interceptors that plugins add, as those of the plugins themselves do.
class HttpInterceptorTest : public ::testing::Test {
  protected:
    // Signs every request and keeps the body of the last answer it heard.
    class Signer final : public haylen::net::HttpInterceptorProvider {
      public:
        explicit Signer(haylen::net::HttpClient service) : http(service) {}

        void prepare(HaylenHandle request, const haylen::net::HttpClient::Request&) override {
            http.setHeader(request, "X-Session", "ana");
        }

        void complete(const haylen::net::HttpClient::Request&, const haylen::net::HttpClient::Answer& answer) override {
            body.assign(reinterpret_cast<const char*>(answer.response.body.data()), answer.response.body.size());
        }

        [[nodiscard]] bool hearsContent() noexcept override {
            return false;
        }

        haylen::net::HttpClient http;
        std::string body;
    };

    test::LuaFixture fixture;
};

TEST_F(HttpInterceptorTest, ChangesTheRequestsOfScriptsAndHearsTheirAnswers) {
    Signer signer(fixture.engine().getClient<haylen::net::HttpClient>());
    fixture.engine().getClient<haylen::net::HttpInterceptorsClient>().add("test.Signer", signer.getClient(), haylen::test::Owners::make(fixture.engine()));

    // clang-format off
    fixture.runLua(R"(
        local async, http = require('async'), require('http')
        local app = http.createApp()
        app:get('/session', function(ctx) ctx:text('Signed in as ' .. (ctx.request.headers['X-Session'] or 'nobody') .. '.') end)
        local base = 'http://127.0.0.1:' .. app:listen({host = '127.0.0.1', port = 0}).port
        async.spawn(function() body = http.client.get(base .. '/session'):await().body end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&signer] { return !signer.body.empty(); }));
    EXPECT_EQ(signer.body, "Signed in as ana.");
    EXPECT_EQ(fixture.lua("return body"), "Signed in as ana.");
}

// The plugin file of a Lua plugin holds a request until a task of the app brings the key, and changes it meanwhile through the client of the service.
TEST_F(HttpInterceptorTest, APluginOfLuaHoldsARequestUntilItsKeyArrives) {
    // clang-format off
    test::LuaFixture scripted({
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

    ASSERT_TRUE(scripted.frameUntil([&scripted] { return scripted.lua("return body") != "nil"; }));
    EXPECT_EQ(scripted.lua("return body"), "The key is renewed.");
    EXPECT_NE(scripted.lua("return tostring(late)").find("ended already"), std::string::npos);
}

} // namespace haylen::lua::net
