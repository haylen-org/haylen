// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `884f10eba0a733c69cec1db5286de7002ad5cf43430eef2231e817cebd303739`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/DisplaysClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Displays` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. A display stays across the engines of the process until its plugin removes it or its owner ends.
class DisplaysClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Displays";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"add", &add},
            {"update", &update},
            {"setPresence", &setPresence},
            {"postInput", &postInput},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto description = readPlatformDisplaysDescription(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.add(description, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto display = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto description = readPlatformDisplaysDescription(L, 3, storage);
            client.update(display, description);
            return 0;
        });
        // clang-format on
    }

    static int setPresence(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto display = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto presence = haylen::lua::Stack::read<haylen::platform::DisplaysClient::Presence>(L, 3);
            client.setPresence(display, presence);
            return 0;
        });
        // clang-format on
    }

    static int postInput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto display = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto input = readPlatformDisplaysInput(L, 3, storage);
            client.postInput(display, input);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto display = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(display);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::DisplaysClient::Description readPlatformDisplaysDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DisplaysClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "plugin", [&] { result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "bounds", [&] { result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "workArea", [&] { result.workArea = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelDensity", [&] { result.pixelDensity = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "refreshRate", [&] { result.refreshRate = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "headroom", [&] { result.headroom = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "appearance", [&] { result.appearance = haylen::lua::Stack::read<haylen::platform::DisplaysClient::Appearance>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "surfaceKind", [&] { result.surfaceKind = haylen::lua::Stack::read<haylen::platform::DisplaysClient::SurfaceKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "surface", [&] { result.surface = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::DisplaysClient::Input readPlatformDisplaysInput(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DisplaysClient::Input result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::platform::DisplaysClient::InputKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scroll", [&] { result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "precise", [&] { result.precise = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "phase", [&] { result.phase = haylen::lua::Stack::read<haylen::platform::DisplaysClient::ScrollPhase>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "key", [&] { result.key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::platform
