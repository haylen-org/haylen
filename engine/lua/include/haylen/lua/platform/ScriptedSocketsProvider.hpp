// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8599791cd9f9eddc1340fed32e6230eadc2c2e6e8e2b348bc015da3547841996`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedSocketConnectionProvider.hpp"
#include "haylen/platform/SocketConnectionClient.hpp"
#include "haylen/platform/SocketsClient.hpp"
#include "haylen/platform/SocketsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Sockets` that a Lua table gives, calling the method of the table with the name of each function. The TCP client of a platform whose apps open no connection of their own on the event loop of the engine, such as a console, which the sockets of the engine connect through instead. A port or a plugin provides it.
class ScriptedSocketsProvider final : public haylen::platform::SocketsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSocketsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Sockets";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"connect"});
    }

    [[nodiscard]] haylen::platform::SocketConnectionClient connect(std::string_view host, std::int32_t port, const haylen::platform::SocketsClient::Options& options, HaylenCallback events) override {
        haylen::platform::SocketConnectionClient result{};
        // clang-format off
        runMethod("connect", [&](lua_State* L) {
            haylen::lua::Stack::push(L, host);
            haylen::lua::Stack::push(L, port);
            pushPlatformSocketsOptions(L, options);
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformSocketsEvent);
            callMethod(L, 4, 1);
            result = readPlatformSocketConnectionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"connect\" of \"haylen.platform.Sockets\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static void callPlatformSocketsEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::SocketsClient::Event value = readPlatformSocketsEvent(L, index, storage);
        const HaylenPlatformSocketsEvent converted = haylen::platform::SocketsClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushPlatformSocketsOptions(lua_State* L, const haylen::platform::SocketsClient::Options& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.security);
        lua_setfield(L, -2, "security");
        haylen::lua::Stack::push(L, value.connectTimeout);
        lua_setfield(L, -2, "connectTimeout");
        haylen::lua::Stack::push(L, value.noDelay);
        lua_setfield(L, -2, "noDelay");
    }

    [[nodiscard]] static haylen::platform::SocketConnectionClient readPlatformSocketConnectionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.SocketConnection", object)) {
            return haylen::platform::SocketConnectionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedSocketConnectionProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.platform.SocketConnection", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::platform::SocketConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.SocketConnection");
        return haylen::platform::SocketConnectionClient();
    }

    [[nodiscard]] static haylen::platform::SocketsClient::Event readPlatformSocketsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SocketsClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::platform::SocketsClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
