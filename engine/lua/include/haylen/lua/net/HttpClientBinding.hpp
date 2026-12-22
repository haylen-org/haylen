// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bb135605b9d11a2d57ba13afad1e55491d994ac99a5037047a53c600e82caf76`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/HttpClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Http` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do.
class HttpClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Http";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"send", &send},
            {"cancel", &cancel},
            {"setHeader", &setHeader},
            {"removeHeader", &removeHeader},
            {"setUrl", &setUrl},
            {"answer", &answer},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto info = readNetHttpRequest(L, 2, storage);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCNetHttpAnswer);
            const auto result = client.send(info, done);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.cancel(request);
            return 0;
        });
        // clang-format on
    }

    static int setHeader(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            client.setHeader(request, name, value);
            return 0;
        });
        // clang-format on
    }

    static int removeHeader(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.removeHeader(request, name);
            return 0;
        });
        // clang-format on
    }

    static int setUrl(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.setUrl(request, url);
            return 0;
        });
        // clang-format on
    }

    static int answer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto response = readNetHttpResponse(L, 3, storage);
            client.answer(request, response);
            return 0;
        });
        // clang-format on
    }

    static void pushCNetHttpAnswer(lua_State* L, const void* value) {
        pushNetHttpAnswer(L, haylen::net::HttpClient::Answer::fromC(*static_cast<const HaylenNetHttpAnswer*>(value)));
    }

    static void pushNetHttpAnswer(lua_State* L, const haylen::net::HttpClient::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.failure);
        lua_setfield(L, -2, "failure");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        pushNetHttpResponse(L, value.response);
        lua_setfield(L, -2, "response");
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

    [[nodiscard]] static haylen::net::HttpClient::Request readNetHttpRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::Request result;
        lua_getfield(L, table, "method");
        if (!lua_isnil(L, -1)) {
            result.method = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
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
        lua_getfield(L, table, "timeout");
        if (!lua_isnil(L, -1)) {
            result.timeout = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxResponseBytes");
        if (!lua_isnil(L, -1)) {
            result.maxResponseBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1);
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
