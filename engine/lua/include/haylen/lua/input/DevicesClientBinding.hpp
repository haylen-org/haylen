// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f76ace2dac5d2024b4e8fcdb1fd347f1108679ca089dab1fc5e9141e95338e4a`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/input/ControlKind.hpp"
#include "haylen/input/DeviceClient.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/input/ScriptedDeviceProvider.hpp"
#include "haylen/platform/Rumble.hpp"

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
            const auto rumble = readPlatformRumble(L, 3);
            client.rumble(device, rumble);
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
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.input.Device", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::input::DeviceClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.input.Device");
        return haylen::input::DeviceClient();
    }

    [[nodiscard]] static haylen::input::DevicesClient::Control readInputDevicesControl(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::DevicesClient::Control result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::input::ControlKind>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenInputDevicesControl> readInputDevicesControlList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenInputDevicesControl> items = storage.makeItems<HaylenInputDevicesControl>(count);
        const std::span<haylen::input::DevicesClient::Control> values = storage.makeItems<haylen::input::DevicesClient::Control>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readInputDevicesControl(L, -1, storage); });
            items[position] = haylen::input::DevicesClient::Control::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::input::DevicesClient::Description readInputDevicesDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::DevicesClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "layout", [&] { result.layout = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "controls", [&] { result.controls = readInputDevicesControlList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::input::DevicesClient::Value readInputDevicesValue(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::DevicesClient::Value result;
        haylen::lua::ContractValues::readField(L, table, "control", [&] { result.control = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = haylen::lua::Stack::read<haylen::math::Vec4>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenInputDevicesValue> readInputDevicesValueList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenInputDevicesValue> items = storage.makeItems<HaylenInputDevicesValue>(count);
        const std::span<haylen::input::DevicesClient::Value> values = storage.makeItems<haylen::input::DevicesClient::Value>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readInputDevicesValue(L, -1); });
            items[position] = haylen::input::DevicesClient::Value::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::Rumble readPlatformRumble(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Rumble result;
        haylen::lua::ContractValues::readField(L, table, "low", [&] { result.low = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "high", [&] { result.high = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::input
