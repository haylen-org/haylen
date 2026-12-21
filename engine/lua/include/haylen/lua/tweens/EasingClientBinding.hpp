// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `daccf7dd52890981b4253fefc9c6810ede1df3ed0376fffcedfec6d2fa2274b5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/EasingClient.hpp"

namespace haylen::lua::tweens {

// The client of the interface `haylen.tweens.Easing` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress.
class EasingClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Easing";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"apply", &apply},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int apply(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::EasingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto progress = haylen::lua::Stack::read<float>(L, 2);
            const auto result = client.apply(progress);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
