// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `97b983b43a6739743a7c4a8f6e5143f6d736b1a5a7e6f16b1d2b90507bcedbdf`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/ScreenOpenerProvider.hpp"
#include "haylen/platform/ScreensClient.hpp"

namespace haylen::lua::platform {

// The provider of the interface `haylen.platform.ScreenOpener` that a Lua table gives, calling the method of the table with the name of each function. The opener of one screen of a plugin, such as a paywall or a sign-in flow, which a plugin adds to `haylen.platform.ScreenOpeners` and which ends each screen exactly once through `finishScreen` of `haylen.platform.NativeReplies`, at once or later from any thread.
class ScriptedScreenOpenerProvider final : public haylen::platform::ScreenOpenerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedScreenOpenerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.ScreenOpener";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void open(const haylen::platform::ScreensClient::Request& request) override {
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            pushPlatformScreensRequest(L, request);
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

    static void pushPlatformScreensRequest(lua_State* L, const haylen::platform::ScreensClient::Request& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.plugin);
        lua_setfield(L, -2, "plugin");
        haylen::lua::Stack::push(L, value.screen);
        lua_setfield(L, -2, "screen");
        haylen::lua::Stack::push(L, value.params);
        lua_setfield(L, -2, "params");
        pushBytesList(L, value.buffers);
        lua_setfield(L, -2, "buffers");
        pushViewList(L, value.views);
        lua_setfield(L, -2, "views");
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.opaque);
        lua_setfield(L, -2, "opaque");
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
