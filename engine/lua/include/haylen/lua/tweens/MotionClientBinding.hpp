// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9eb8750aadf18d359db1aeb45632aab88853fb8dff7c003f247f448c517889fd`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/MotionClient.hpp"

namespace haylen::lua::tweens {

// The client of the interface `haylen.tweens.Motion` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A shape that one value of a tween follows from its start to its end instead of a straight line, such as a wobble or a path of the plugin, which its factory makes for each value that a tween animates. The tween releases it once it ends.
class MotionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Motion";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"evaluate", &evaluate},
            {"getDistance", &getDistance},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int evaluate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::MotionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto from = haylen::lua::VariantConverter::read(L, 2);
            const auto to = haylen::lua::VariantConverter::read(L, 3);
            const auto progress = haylen::lua::Stack::read<float>(L, 4);
            const auto result = client.evaluate(from, to, progress);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDistance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::MotionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto from = haylen::lua::VariantConverter::read(L, 2);
            const auto to = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.getDistance(from, to);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::MotionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
