// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `42be6ce65ce863c80dceab70654a865b0c6ae72351ff6311326ea90031ca3be6`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NativeCallsClient.hpp"
#include "haylen/platform/NativeCallsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.NativeCalls` that a Lua table gives, calling the method of the table with the name of each function. The native parts of plugins in the language of the platform, such as Swift, Kotlin or JavaScript, which answer the calls of apps through `haylen.platform.NativeReplies` from any thread. A runtime provides it where its platform runs such parts, and the engine answers every call of a platform without it with the code `noHandler`, after the handlers of `haylen.platform.BridgeHandlers` had their turn.
class ScriptedNativeCallsProvider final : public haylen::platform::NativeCallsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNativeCallsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.NativeCalls";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getPlugins", "dispatch", "cancel", "reportError", "deliver"});
    }

    [[nodiscard]] haylen::platform::NativeCallsClient::Plugins getPlugins() override {
        results.clear();
        haylen::platform::NativeCallsClient::Plugins result{};
        // clang-format off
        runMethod("getPlugins", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readPlatformNativeCallsPlugins(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void dispatch(const haylen::platform::NativeCallsClient::Call& call) override {
        // clang-format off
        runMethod("dispatch", [&](lua_State* L) {
            pushPlatformNativeCallsCall(L, call);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void cancel(std::uint64_t id) override {
        // clang-format off
        runMethod("cancel", [&](lua_State* L) {
            haylen::lua::Stack::push(L, id);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void reportError(std::string_view report) override {
        // clang-format off
        runMethod("reportError", [&](lua_State* L) {
            haylen::lua::Stack::push(L, report);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void deliver(std::string_view event, std::string_view payload) override {
        // clang-format off
        runMethod("deliver", [&](lua_State* L) {
            haylen::lua::Stack::push(L, event);
            haylen::lua::Stack::push(L, payload);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void pushBytesList(lua_State* L, std::span<const HaylenBytes> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::ContractValues::pushBytes(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformNativeCallsCall(lua_State* L, const haylen::platform::NativeCallsClient::Call& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.method);
        lua_setfield(L, -2, "method");
        haylen::lua::Stack::push(L, value.params);
        lua_setfield(L, -2, "params");
        pushBytesList(L, value.buffers);
        lua_setfield(L, -2, "buffers");
        pushViewList(L, value.views);
        lua_setfield(L, -2, "views");
    }

    static void pushViewList(lua_State* L, std::span<varn_dataview* const> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::ContractValues::pushView(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::platform::NativeCallsClient::Plugins readPlatformNativeCallsPlugins(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeCallsClient::Plugins result;
        haylen::lua::ContractValues::readField(L, table, "ids", [&] { result.ids = readStringList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
