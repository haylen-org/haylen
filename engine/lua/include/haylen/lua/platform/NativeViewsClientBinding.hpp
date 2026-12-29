// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ecce2d7428d0a84745d5d1473c18159a6aef874e29273c9707f5be5b97d0209e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.NativeViews` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The native views that a GUI shows inside its `nativeView` nodes, each one a view of a plugin that the platform places where the node lies, under or over the rest of the GUI, and that follows the node in its layout, scroll, clip, opacity and transform through the frames that the engine sends it once per frame on the frame thread. The platform makes each view through the factory that the plugin added for its name, and a view that the platform cannot show in the mode of its node fails with the reason.
class NativeViewsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeViews";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getStacking", &getStacking},
            {"openOverlay", &openOverlay},
            {"create", &create},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getStacking(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getStacking();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int openOverlay(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.openOverlay(output);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.NativeOverlay");
            return 1;
        });
        // clang-format on
    }

    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto events = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformNativeViewsEvent, storage);
            const auto options = readPlatformNativeViewsOptions(L, 3, storage);
            storage.handCallbacks();
            const auto result = client.create(events, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.NativeView");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformNativeViewsEvent(lua_State* L, const void* value) {
        pushPlatformNativeViewsEvent(L, haylen::core::ContractStruct::read<haylen::platform::NativeViewsClient::Event>(value));
    }

    static void pushPlatformNativeViewsEvent(lua_State* L, const haylen::platform::NativeViewsClient::Event& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static haylen::platform::NativeViewsClient::Options readPlatformNativeViewsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "plugin", [&] { result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "view", [&] { result.view = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "params", [&] { result.params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "mode", [&] { result.mode = haylen::lua::Stack::read<haylen::platform::NativeViewsClient::Mode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "interaction", [&] { result.interaction = haylen::lua::Stack::read<haylen::platform::NativeViewsClient::Interaction>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "focusable", [&] { result.focusable = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "output", [&] { result.output = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
