// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `aed6446d1f9928f3cb795edf9dc5660bdeaca8578f794c10928c5389cd27df9e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/HttpClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Http` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one that is not confidential through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do.
class HttpClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Http";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"send", &send},
            {"cancel", &cancel},
            {"setHeader", &setHeader},
            {"removeHeader", &removeHeader},
            {"setUrl", &setUrl},
            {"answer", &answer},
            {"hold", &hold},
            {"releaseHold", &releaseHold},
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
            const auto options = readNetHttpSendOptions(L, 3);
            const auto done = haylen::lua::ContractValues::readCallback(L, 4, &pushCNetHttpAnswer, storage);
            storage.handCallbacks();
            const auto result = client.send(info, options, done);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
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
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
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
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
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
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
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
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto response = readNetHttpResponse(L, 3, storage);
            client.answer(request, response);
            return 0;
        });
        // clang-format on
    }

    static int hold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto options = readNetHttpHoldOptions(L, 3, storage);
            const auto result = client.hold(request, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int releaseHold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto hold = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.releaseHold(hold);
            return 0;
        });
        // clang-format on
    }

    static void pushCNetHttpAnswer(lua_State* L, const void* value) {
        pushNetHttpAnswer(L, haylen::core::ContractStruct::read<haylen::net::HttpClient::Answer>(value));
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

    [[nodiscard]] static haylen::net::HttpClient::HoldOptions readNetHttpHoldOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::HoldOptions result;
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "seconds", [&] { result.seconds = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reason", [&] { result.reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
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

    [[nodiscard]] static haylen::net::HttpClient::SendOptions readNetHttpSendOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::HttpClient::SendOptions result;
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::net
