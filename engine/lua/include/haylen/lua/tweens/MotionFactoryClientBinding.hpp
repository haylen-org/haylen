// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `710603519af818894199735f7ff557e35bd29367478ae90225283660ad6ebe0c`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"

namespace haylen::lua::tweens {

// The client of the interface `haylen.tweens.MotionFactory` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Makes the motions of one kind that a plugin adds by name, which a tween names in `motion` with the parameters of `motionParameters`.
class MotionFactoryClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.MotionFactory";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"make", &make},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int make(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::MotionFactoryClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto parameters = haylen::lua::VariantConverter::read(L, 2);
            const auto result = client.make(parameters);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.tweens.Motion");
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
