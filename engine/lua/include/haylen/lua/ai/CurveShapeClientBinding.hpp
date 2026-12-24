// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `550b24f207623f89a6949a4df7885d59d048d0bd044fe6567fcba1877b601548`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::ai {

// The client of the interface `haylen.ai.CurveShape` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A shape of response curves that a plugin adds by name, such as a curve of steps or of a table of points, which the considerations of utility selectors name next to the shapes of the engine. The selector clamps the input and the result to the range from 0 to 1.
class CurveShapeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ai.CurveShape";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"evaluate", &evaluate},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int evaluate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ai::CurveShapeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto input = haylen::lua::Stack::read<float>(L, 2);
            const auto curve = readAiCurveShapeCurve(L, 3);
            const auto result = client.evaluate(input, curve);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ai::CurveShapeClient::Curve readAiCurveShapeCurve(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ai::CurveShapeClient::Curve result;
        haylen::lua::ContractValues::readField(L, table, "slope", [&] { result.slope = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "exponent", [&] { result.exponent = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shift", [&] { result.shift = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "offset", [&] { result.offset = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::ai
