// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d2d877e138d799cbf1f1893301bb1c9dd37cf4306d063b90b1ebaffca6c122d2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/StageHookClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the interface `haylen.core.StageHook` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A hook of a stage of the frame that a plugin adds while the app runs.
class StageHookClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.StageHook";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"run", &run},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int run(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::StageHookClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto context = readCoreStageHookContext(L, 2);
            client.run(context);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::core::StageHookClient::Context readCoreStageHookContext(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::StageHookClient::Context result;
        haylen::lua::ContractValues::readField(L, table, "stage", [&] { result.stage = haylen::lua::ContractValues::readName(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "frame", [&] { result.frame = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "delta", [&] { result.delta = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "step", [&] { result.step = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "drawing", [&] { result.drawing = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::core
