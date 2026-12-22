// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8cd26119f1bcc0e59cdca85c6675443d3ce0ffaf575d008099db32bbb0147a82`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Http` that a Lua table gives, calling the method of the table with the name of each function. The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do.
class ScriptedHttpProvider final : public haylen::net::HttpProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedHttpProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Http";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::uint64_t send(const haylen::net::HttpClient::Request& info, HaylenCallback done) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            pushNetHttpRequest(L, info);
            haylen::lua::ContractValues::pushCallback(L, done, &callNetHttpAnswer);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancel(std::uint64_t request) noexcept override {
        try {
            // clang-format off
            runMethod("cancel", [&](lua_State* L) {
                haylen::lua::Stack::push(L, request);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setHeader(std::uint64_t request, std::string_view name, std::string_view value) override {
        // clang-format off
        runMethod("setHeader", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            haylen::lua::Stack::push(L, name);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void removeHeader(std::uint64_t request, std::string_view name) override {
        // clang-format off
        runMethod("removeHeader", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setUrl(std::uint64_t request, std::string_view url) override {
        // clang-format off
        runMethod("setUrl", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            haylen::lua::Stack::push(L, url);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void answer(std::uint64_t request, const haylen::net::HttpClient::Response& response) override {
        // clang-format off
        runMethod("answer", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            pushNetHttpResponse(L, response);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void callNetHttpAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::HttpClient::Answer value = readNetHttpAnswer(L, index, storage);
        const HaylenNetHttpAnswer converted = haylen::net::HttpClient::Answer::toC(value);
        callback.invoke(converted.header);
    }

    static void pushNetHttpRequest(lua_State* L, const haylen::net::HttpClient::Request& value) {
        lua_createtable(L, 0, 6);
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

    [[nodiscard]] static haylen::net::HttpClient::Answer readNetHttpAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::Answer result;
        lua_getfield(L, table, "failure");
        if (!lua_isnil(L, -1)) {
            result.failure = haylen::lua::Stack::read<haylen::net::HttpClient::Failure>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "message");
        if (!lua_isnil(L, -1)) {
            result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "response");
        if (!lua_isnil(L, -1)) {
            result.response = readNetHttpResponse(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::net::HttpClient::Response readNetHttpResponse(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::Response result;
        lua_getfield(L, table, "status");
        if (!lua_isnil(L, -1)) {
            result.status = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "url");
        if (!lua_isnil(L, -1)) {
            result.url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "headers");
        if (!lua_isnil(L, -1)) {
            result.headers = haylen::lua::VariantConverter::read(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "body");
        if (!lua_isnil(L, -1)) {
            result.body = haylen::lua::ContractValues::readBytes(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::net
