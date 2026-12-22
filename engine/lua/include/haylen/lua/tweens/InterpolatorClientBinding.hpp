// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `da7b2bd3bdbf98c433717edbb351adc46b19194fe28e9a24b7df12fca1f62f46`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"

namespace haylen::lua::tweens {

// The client of the interface `haylen.tweens.Interpolator` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A blend of the start and the end of a value that a plugin adds by name, such as colors in a color space of its own or a value of a type of the plugin, which a tween names in `interpolator` in place of the blend of the kind of the value.
class InterpolatorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tweens.Interpolator";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"interpolate", &interpolate},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int interpolate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tweens::InterpolatorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto from = haylen::lua::VariantConverter::read(L, 2);
            const auto to = haylen::lua::VariantConverter::read(L, 3);
            const auto progress = haylen::lua::Stack::read<float>(L, 4);
            const auto result = client.interpolate(from, to, progress);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
