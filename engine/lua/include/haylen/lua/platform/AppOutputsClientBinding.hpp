// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f306967b9b5c024adb180a03166635d1d5efc7deabcf087c9221d79f6964390b`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/AppOutputsClient.hpp"
#include "haylen/platform/OutputsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.AppOutputs` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The outputs that the app and its plugins open on displays other than the one of the window, such as a second screen, a projector or the display of a car. Whoever opens one draws into its render target, or mounts GUIs on it through `haylen.ui.Surfaces`, and the engine shows the target on the display at the end of every frame. The events `outputShown`, `outputResized`, `outputHidden` and `outputClosed` of the engine tell by the number of the output what happens to it.
class AppOutputsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.AppOutputs";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"open", &open},
            {"listOutputs", &listOutputs},
            {"describe", &describe},
            {"getTarget", &getTarget},
            {"close", &close},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AppOutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto display = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readPlatformOutputsOptions(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto result = client.open(display, options, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int listOutputs(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AppOutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto outputs = haylen::lua::ContractValues::readSink(L, 2, &pushCPlatformAppOutputsDescription, storage);
            client.listOutputs(outputs);
            return 0;
        });
        // clang-format on
    }

    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AppOutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.describe(output);
            pushPlatformAppOutputsDescription(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTarget(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AppOutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.getTarget(output, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AppOutputsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.close(output);
            return 0;
        });
        // clang-format on
    }

    static void pushCPlatformAppOutputsDescription(lua_State* L, const void* value) {
        pushPlatformAppOutputsDescription(L, haylen::core::ContractStruct::read<haylen::platform::AppOutputsClient::Description>(value));
    }

    static void pushPlatformAppOutputsDescription(lua_State* L, const haylen::platform::AppOutputsClient::Description& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.output);
        lua_setfield(L, -2, "output");
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.pixelDensity);
        lua_setfield(L, -2, "pixelDensity");
        haylen::lua::Stack::push(L, value.workArea);
        lua_setfield(L, -2, "workArea");
    }

    [[nodiscard]] static haylen::platform::OutputsClient::Options readPlatformOutputsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::OutputsClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "fullscreen", [&] { result.fullscreen = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "title", [&] { result.title = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "clearColor", [&] { result.clearColor = haylen::lua::Stack::read<haylen::math::Color>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
