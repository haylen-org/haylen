// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ed05f6d0c1255ebce7e2903398874718f7bd917c7f3a467cb38d772d82d74429`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.HttpInterceptor` that a Lua table gives, calling the method of the table with the name of each function. A step that every HTTP request of the engine passes through, which a plugin adds to `HttpInterceptors`, such as one that signs requests in, answers them from a cache or writes them to a log. It prepares each request before it leaves, in the order the interceptors were added, and hears how each one ended. It runs on the frame thread, so a request made on another thread leaves once the next poll of the event loop prepared it.
class ScriptedHttpInterceptorProvider final : public haylen::net::HttpInterceptorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedHttpInterceptorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.HttpInterceptor";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void prepare(std::uint64_t request, const haylen::net::HttpClient::Request& info) override {
        // clang-format off
        runMethod("prepare", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            pushNetHttpRequest(L, info);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void complete(const haylen::net::HttpClient::Request& info, const haylen::net::HttpClient::Answer& answer) override {
        // clang-format off
        runMethod("complete", [&](lua_State* L) {
            pushNetHttpRequest(L, info);
            pushNetHttpAnswer(L, answer);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void pushNetHttpAnswer(lua_State* L, const haylen::net::HttpClient::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.failure);
        lua_setfield(L, -2, "failure");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        pushNetHttpResponse(L, value.response);
        lua_setfield(L, -2, "response");
    }

    static void pushNetHttpRequest(lua_State* L, const haylen::net::HttpClient::Request& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.method);
        lua_setfield(L, -2, "method");
        haylen::lua::Stack::push(L, value.url);
        lua_setfield(L, -2, "url");
        haylen::lua::VariantConverter::push(L, value.headers);
        lua_setfield(L, -2, "headers");
        haylen::lua::ContractValues::pushBytes(L, value.body);
        lua_setfield(L, -2, "body");
        haylen::lua::Stack::push(L, value.timeout);
        lua_setfield(L, -2, "timeout");
        haylen::lua::Stack::push(L, value.maxResponseBytes);
        lua_setfield(L, -2, "maxResponseBytes");
        haylen::lua::Stack::push(L, value.confidential);
        lua_setfield(L, -2, "confidential");
    }

    static void pushNetHttpResponse(lua_State* L, const haylen::net::HttpClient::Response& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.status);
        lua_setfield(L, -2, "status");
        haylen::lua::Stack::push(L, value.url);
        lua_setfield(L, -2, "url");
        haylen::lua::VariantConverter::push(L, value.headers);
        lua_setfield(L, -2, "headers");
        haylen::lua::ContractValues::pushBytes(L, value.body);
        lua_setfield(L, -2, "body");
    }
};

} // namespace haylen::lua::net
