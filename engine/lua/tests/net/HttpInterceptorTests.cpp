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

        void prepare(std::uint64_t request, const haylen::net::HttpClient::Request&) override {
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

} // namespace haylen::lua::net
