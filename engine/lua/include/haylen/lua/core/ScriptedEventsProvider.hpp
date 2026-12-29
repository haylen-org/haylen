// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d0e9beb5375bf7c76de48eecd94348a9c6a63f6b6d63b2008595bd63ad932173`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/EventsClient.hpp"
#include "haylen/core/EventsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.Events` that a Lua table gives, calling the method of the table with the name of each function. The event bus of the engine: plugins hear the events of the engine, of other plugins and of the app by the ids of their types, with owners and priorities, and publish the events of their own types. One listener that fails keeps no other from hearing the event.
class ScriptedEventsProvider final : public haylen::core::EventsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedEventsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.Events";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"listen", "emit", "consume"});
    }

    void listen(std::uint32_t type, HaylenCallback listener, const haylen::core::EventsClient::ListenOptions& options) override {
        // clang-format off
        runMethod("listen", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            haylen::lua::ContractValues::pushCallback(L, listener, &callCoreEventsDelivery);
            pushCoreEventsListenOptions(L, options);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool emit(HaylenInstance event, std::string_view channel) override {
        bool result{};
        // clang-format off
        runMethod("emit", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, event);
            haylen::lua::Stack::push(L, channel);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void consume() override {
        // clang-format off
        runMethod("consume", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

  private:
    static void callCoreEventsDelivery(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::core::EventsClient::Delivery value = readCoreEventsDelivery(L, index, storage);
        const HaylenCoreEventsDelivery converted = haylen::core::EventsClient::Delivery::toC(value);
        callback.invoke(converted.header);
    }

    static void pushCoreEventsListenOptions(lua_State* L, const haylen::core::EventsClient::ListenOptions& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::Stack::push(L, value.priority);
        lua_setfield(L, -2, "priority");
        haylen::lua::Stack::push(L, value.channel);
        lua_setfield(L, -2, "channel");
    }

    [[nodiscard]] static haylen::core::EventsClient::Delivery readCoreEventsDelivery(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::EventsClient::Delivery result;
        haylen::lua::ContractValues::readField(L, table, "event", [&] { result.event = haylen::lua::ContractValues::readInstance(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "channel", [&] { result.channel = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::core
