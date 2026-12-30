// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1a148c8f1f3860cc52edf50eb2834f9dc97aa43afc7be8c9b11756f549dbe604`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Http` that a Lua table gives, calling the method of the table with the name of each function. The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one that is not confidential through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do.
class ScriptedHttpProvider final : public haylen::net::HttpProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedHttpProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Http";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"send", "cancel", "setHeader", "removeHeader", "setUrl", "answer"});
    }

    [[nodiscard]] HaylenHandle send(const haylen::net::HttpClient::Request& info, const haylen::net::HttpClient::SendOptions& options, HaylenCallback done) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            pushNetHttpRequest(L, info);
            pushNetHttpSendOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, done, &callNetHttpAnswer);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancel(HaylenHandle request) noexcept override {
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

    void setHeader(HaylenHandle request, std::string_view name, std::string_view value) override {
        // clang-format off
        runMethod("setHeader", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            haylen::lua::Stack::push(L, name);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void removeHeader(HaylenHandle request, std::string_view name) override {
        // clang-format off
        runMethod("removeHeader", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setUrl(HaylenHandle request, std::string_view url) override {
        // clang-format off
        runMethod("setUrl", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            haylen::lua::Stack::push(L, url);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void answer(HaylenHandle request, const haylen::net::HttpClient::Response& response) override {
        // clang-format off
        runMethod("answer", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            pushNetHttpResponse(L, response);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenHandle hold(HaylenHandle request, const haylen::net::HttpClient::HoldOptions& options) override {
        HaylenHandle result{};
        // clang-format off
        const bool given = tryMethod("hold", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            pushNetHttpHoldOptions(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::net::HttpProvider::hold(request, options);
        }
        return result;
    }

    void releaseHold(HaylenHandle hold) override {
        // clang-format off
        const bool given = tryMethod("releaseHold", [&](lua_State* L) {
            haylen::lua::Stack::push(L, hold);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::net::HttpProvider::releaseHold(hold);
        }
    }

  private:
    static void callNetHttpAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::HttpClient::Answer value = readNetHttpAnswer(L, index, storage);
        const HaylenNetHttpAnswer converted = haylen::net::HttpClient::Answer::toC(value);
        callback.invoke(converted.header);
    }

    static void pushNetHttpHoldOptions(lua_State* L, const haylen::net::HttpClient::HoldOptions& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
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

    static void pushNetHttpSendOptions(lua_State* L, const haylen::net::HttpClient::SendOptions& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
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
