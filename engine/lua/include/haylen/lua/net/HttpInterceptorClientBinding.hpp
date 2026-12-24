// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cba78b8ac1d0f612fd51f81a1d989c88b9a6201e0ceac5844929c72db5830ab2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.HttpInterceptor` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A step that the HTTP requests of the app pass through, those of its scripts, its plugins and its files of the network, which a plugin adds to `HttpInterceptors`, such as one that signs requests in, answers them from a cache or writes them to a log. It prepares each request before it leaves, in the order the interceptors were added, and hears how each one ended. It runs on the frame thread, so a request made on another thread leaves once the next poll of the event loop prepared it.
class HttpInterceptorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.HttpInterceptor";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"prepare", &prepare},
            {"hearsContent", &hearsContent},
            {"complete", &complete},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int prepare(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpInterceptorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto info = readNetHttpRequest(L, 3, storage);
            client.prepare(request, info);
            return 0;
        });
        // clang-format on
    }

    static int hearsContent(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpInterceptorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.hearsContent();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int complete(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpInterceptorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto info = readNetHttpRequest(L, 2, storage);
            const auto answer = readNetHttpAnswer(L, 3, storage);
            client.complete(info, answer);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::HttpClient::Answer readNetHttpAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::Answer result;
        haylen::lua::ContractValues::readField(L, table, "failure", [&] { result.failure = haylen::lua::Stack::read<haylen::net::HttpClient::Failure>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "response", [&] { result.response = readNetHttpResponse(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::net::HttpClient::Request readNetHttpRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "method", [&] { result.method = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "url", [&] { result.url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "headers", [&] { result.headers = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "body", [&] { result.body = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "timeout", [&] { result.timeout = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxResponseBytes", [&] { result.maxResponseBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "confidential", [&] { result.confidential = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::HttpClient::Response readNetHttpResponse(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::Response result;
        haylen::lua::ContractValues::readField(L, table, "status", [&] { result.status = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "url", [&] { result.url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "headers", [&] { result.headers = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "body", [&] { result.body = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        return result;
    }
};

} // namespace haylen::lua::net
