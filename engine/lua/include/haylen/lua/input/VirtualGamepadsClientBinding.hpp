// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bcdb662bd588dc797a99deb1574731261efb669f2106a72332fdfcfd556ac2e5`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/input/ScriptedVirtualGamepadProvider.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.VirtualGamepads` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The virtual gamepads that plugins and the app add, which the app reads as any gamepad of `haylen.input`, such as the controller of a remote control over the network or of a tutorial that plays by itself. Each one takes the first gamepad that no gamepad of the platform and no other virtual gamepad holds, from the next stage `haylen.stage.input` on, and keeps it while it stays, and its plugin writes its buttons and axes from any thread.
class VirtualGamepadsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.VirtualGamepads";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"add", &add},
            {"remove", &remove},
            {"write", &write},
            {"getGamepad", &getGamepad},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::VirtualGamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gamepad = readInputVirtualGamepadObject(L, 2, storage);
            const auto description = readInputVirtualGamepadsDescription(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(gamepad, description, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::VirtualGamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gamepad = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(gamepad);
            return 0;
        });
        // clang-format on
    }

    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::VirtualGamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gamepad = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto state = readInputVirtualGamepadsState(L, 3, storage);
            client.write(gamepad, state);
            return 0;
        });
        // clang-format on
    }

    static int getGamepad(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::VirtualGamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gamepad = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getGamepad(gamepad);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const bool> readBoolList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<bool> items = storage.makeItems<bool>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<bool>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static std::span<const float> readF32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<float> items = storage.makeItems<float>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<float>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static haylen::input::VirtualGamepadClient readInputVirtualGamepadObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.input.VirtualGamepad", object)) {
            return haylen::input::VirtualGamepadClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::input::ScriptedVirtualGamepadProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.input.VirtualGamepad", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::input::VirtualGamepadClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.input.VirtualGamepad");
        return haylen::input::VirtualGamepadClient();
    }

    [[nodiscard]] static haylen::input::VirtualGamepadsClient::Description readInputVirtualGamepadsDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::VirtualGamepadsClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "labels", [&] { result.labels = haylen::lua::Stack::read<haylen::platform::GamepadLabels>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::input::VirtualGamepadsClient::State readInputVirtualGamepadsState(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::VirtualGamepadsClient::State result;
        haylen::lua::ContractValues::readField(L, table, "buttons", [&] { result.buttons = readBoolList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "axes", [&] { result.axes = readF32List(L, -1, storage); });
        return result;
    }
};

} // namespace haylen::lua::input
