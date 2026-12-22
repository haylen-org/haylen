// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8bc389a89a6dd985aca76a734ad5bfe5c78d577df2c8955a7f3038f82b182bc1`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>

#include "haylen/input/ControlKind.hpp"
#include "haylen/input/DeviceClient.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/input/ScriptedDeviceProvider.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.Devices` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The devices that plugins add under a layout, which the paths of the input name, such as `wheel` in `<wheel>/steer`. A plugin writes the values of the controls of its device from any thread, and the app reads them from the next stage `haylen.stage.input` on.
class DevicesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Devices";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"add", &add},
            {"remove", &remove},
            {"write", &write},
            {"rumble", &rumble},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::DevicesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto device = readInputDeviceObject(L, 2, storage);
            const auto description = readInputDevicesDescription(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(device, description, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::DevicesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto device = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(device);
            return 0;
        });
        // clang-format on
    }

    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::DevicesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto device = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto values = readInputDevicesValueList(L, 3, storage);
            client.write(device, values);
            return 0;
        });
        // clang-format on
    }

    static int rumble(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::DevicesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto device = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto low = haylen::lua::Stack::read<float>(L, 3);
            const auto high = haylen::lua::Stack::read<float>(L, 4);
            const auto seconds = haylen::lua::Stack::read<float>(L, 5);
            client.rumble(device, low, high, seconds);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::DeviceClient readInputDeviceObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.input.Device", object)) {
            return haylen::input::DeviceClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::input::ScriptedDeviceProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::input::DeviceClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.input.Device", true);
        return haylen::input::DeviceClient();
    }

    [[nodiscard]] static haylen::input::DevicesClient::Control readInputDevicesControl(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::DevicesClient::Control result;
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::input::ControlKind>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenInputDevicesControl> readInputDevicesControlList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenInputDevicesControl> items = storage.makeItems<HaylenInputDevicesControl>(count);
        const std::span<haylen::input::DevicesClient::Control> values = storage.makeItems<haylen::input::DevicesClient::Control>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readInputDevicesControl(L, -1, storage);
            items[position] = haylen::input::DevicesClient::Control::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::input::DevicesClient::Description readInputDevicesDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::DevicesClient::Description result;
        lua_getfield(L, table, "layout");
        if (!lua_isnil(L, -1)) {
            result.layout = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "controls");
        if (!lua_isnil(L, -1)) {
            result.controls = readInputDevicesControlList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::input::DevicesClient::Value readInputDevicesValue(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::DevicesClient::Value result;
        lua_getfield(L, table, "control");
        if (!lua_isnil(L, -1)) {
            result.control = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "value");
        if (!lua_isnil(L, -1)) {
            result.value = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenInputDevicesValue> readInputDevicesValueList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenInputDevicesValue> items = storage.makeItems<HaylenInputDevicesValue>(count);
        const std::span<haylen::input::DevicesClient::Value> values = storage.makeItems<haylen::input::DevicesClient::Value>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readInputDevicesValue(L, -1);
            items[position] = haylen::input::DevicesClient::Value::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::input
