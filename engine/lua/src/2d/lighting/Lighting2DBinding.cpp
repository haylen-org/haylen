#include "2d/lighting/Lighting2DBinding.hpp"

#include <array>
#include <cstdint>

#include "2d/lighting/Light2DBinding.hpp"
#include "2d/lighting/Occluder2DBinding.hpp"
#include "haylen/2d/lighting/LightFlicker2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::lighting2d {

// Returns a flame-like intensity multiplier between `1 - amount` and 1 with `flicker(time, {speed = 8, amount = 0.15, seed = 0})`.
int Lighting2DBinding::flicker(lua_State* L) {
    const auto time = lua::Stack::read<double>(L, 1);
    float speed = 8.0F;
    float amount = 0.15F;
    lua_Integer seed = 0;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFlickerFields});
        fields.read("speed", speed);
        fields.read("amount", amount);
        fields.read("seed", seed);
    }

    lua::Stack::push(L, haylen::lighting2d::LightFlicker2D::intensity(time, speed, amount, static_cast<std::uint64_t>(seed)));
    return 1;
}

int Lighting2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"flicker", &lua::Binding::native<&flicker>},
        {"newLight", &lua::Binding::native<&Light2DBinding::newLight>},
        {"illuminate", &lua::Binding::native<&Light2DBinding::illuminate>},
        {"illuminateNodes", &lua::Binding::native<&Light2DBinding::illuminateNodes>},
        {"falloff", &lua::Binding::native<&Light2DBinding::falloff>},
        {"newOccluder", &lua::Binding::native<&Occluder2DBinding::newOccluder>},
        {"occludersFromMap", &lua::Binding::native<&Occluder2DBinding::fromMap>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Lighting2DBinding::install(lua_State* L) {
    Light2DBinding::install(L);
    Occluder2DBinding::install(L);
    lua::Binding::preload(L, "haylen.lighting2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::lighting2d
