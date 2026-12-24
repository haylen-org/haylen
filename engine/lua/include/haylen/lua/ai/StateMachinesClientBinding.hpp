// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b15403e847611b7737bf2a263e219f29c9d59873468d14b1865b5ab4cadc08e5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/MachineStateClient.hpp"
#include "haylen/ai/StateMachinesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The client of the service `haylen.ai.StateMachines` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The state machines that plugins make and drive by their handles, which run one named state at a time.
class StateMachinesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.StateMachines";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"create", &create},
            {"release", &release},
            {"addState", &addState},
            {"change", &change},
            {"update", &update},
            {"getCurrent", &getCurrent},
            {"getPrevious", &getPrevious},
            {"getElapsed", &getElapsed},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto owner = haylen::lua::ContractValues::readOwner(L, 2);
            const auto options = readAiStateMachinesOptions(L, 3, storage);
            const auto result = client.create(owner, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(machine);
            return 0;
        });
        // clang-format on
    }

    static int addState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto state = readAiMachineStateObject(L, 4);
            client.addState(machine, name, state);
            return 0;
        });
        // clang-format on
    }

    static int change(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.change(machine, name);
            return 0;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto deltaSeconds = haylen::lua::Stack::read<float>(L, 3);
            client.update(machine, deltaSeconds);
            return 0;
        });
        // clang-format on
    }

    static int getCurrent(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getCurrent(machine);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getPrevious(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getPrevious(machine);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getElapsed(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::StateMachinesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto machine = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getElapsed(machine);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ai::MachineStateClient readAiMachineStateObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ai.MachineState", object)) {
            return haylen::ai::MachineStateClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ai.MachineState", "The interface \"haylen.ai.MachineState\" stays out of Lua. Scripts make their state machines with `ai.newStateMachine`, whose states are tables of functions. Implement it in the engine part of the plugin.");
        return haylen::ai::MachineStateClient();
    }

    [[nodiscard]] static haylen::ai::StateMachinesClient::Options readAiStateMachinesOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::StateMachinesClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "initial", [&] { result.initial = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::ai
