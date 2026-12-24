// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `123bc37673ce43c70411719181736f89b3ba43beeac5257be97efb76070bf841`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BridgeHandlerProvider.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.BridgeHandler` that a Lua table gives, calling the method of the table with the name of each function. The handler of the calls of apps to one method, which a plugin adds to `haylen.platform.BridgeHandlers` and which answers each call exactly once through `resolve` of `haylen.platform.NativeReplies`, at once or later from any thread.
class ScriptedBridgeHandlerProvider final : public haylen::platform::BridgeHandlerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBridgeHandlerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.BridgeHandler";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"call", "cancel"});
    }

    void call(const haylen::platform::NativeCallsClient::Call& call) override {
        // clang-format off
        runMethod("call", [&](lua_State* L) {
            pushPlatformNativeCallsCall(L, call);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void cancel(std::uint64_t id) noexcept override {
        try {
            // clang-format off
            runMethod("cancel", [&](lua_State* L) {
                haylen::lua::Stack::push(L, id);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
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
};

} // namespace haylen::lua::platform
