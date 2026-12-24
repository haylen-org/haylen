#include "3d/lighting/LightHarmonics3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <stdexcept>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::lighting3d {

using haylen::lighting3d::LightHarmonics3D;
using haylen::math::Vec3;

void LightHarmonics3DBinding::install(lua_State* L) {
    lua::ClassBuilder<LightHarmonics3D>(L).property("colors", &lua::Binding::native<&getColors>).function("addLight", &lua::Binding::native<&addLight>).function("add", &lua::Binding::native<&add>).function("illuminance", &lua::Binding::native<&getIlluminance>).function("rotated", &lua::Binding::native<&getRotated>).meta("__eq", &lua::Binding::native<&equal>).install();
}

int LightHarmonics3DBinding::create(lua_State* L) {
    LightHarmonics3D harmonics;
    if (!lua_isnoneornil(L, 1)) {
        const auto colors = lua::Stack::read<std::vector<Vec3>>(L, 1);
        if (colors.size() != harmonics.colors.size()) {
            throw std::invalid_argument("The harmonics of a light need a list of nine colors, one for each harmonic of the first three bands.");
        }

        std::ranges::copy(colors, harmonics.colors.begin());
        if (!harmonics.isFinite()) {
            throw std::invalid_argument("The harmonics of a light must be nine colors of finite numbers.");
        }
    }

    lua::Userdata::emplace<LightHarmonics3D>(L, harmonics);
    return 1;
}

int LightHarmonics3DBinding::getColors(lua_State* L) {
    const LightHarmonics3D& harmonics = lua::Userdata::check<LightHarmonics3D>(L, 1);
    lua::Stack::push(L, std::vector<Vec3>(harmonics.colors.begin(), harmonics.colors.end()));
    return 1;
}

int LightHarmonics3DBinding::getRotated(lua_State* L) {
    const LightHarmonics3D& harmonics = lua::Userdata::check<LightHarmonics3D>(L, 1);
    lua::Userdata::emplace<LightHarmonics3D>(L, harmonics.getRotated(lua::Stack::read<haylen::math::Quat>(L, 2).getNormalized()));
    return 1;
}

int LightHarmonics3DBinding::addLight(lua_State* L) {
    LightHarmonics3D& harmonics = lua::Userdata::check<LightHarmonics3D>(L, 1);
    harmonics.addLight(lua::Stack::read<Vec3>(L, 2).getNormalized(), lua::Stack::read<Vec3>(L, 3), lua::Stack::read<float>(L, 4));
    return 0;
}

int LightHarmonics3DBinding::add(lua_State* L) {
    LightHarmonics3D& harmonics = lua::Userdata::check<LightHarmonics3D>(L, 1);
    const LightHarmonics3D other = lua::Userdata::check<LightHarmonics3D>(L, 2);
    harmonics.add(other, lua_isnoneornil(L, 3) ? 1.0F : lua::Stack::read<float>(L, 3));
    return 0;
}

int LightHarmonics3DBinding::getIlluminance(lua_State* L) {
    const LightHarmonics3D& harmonics = lua::Userdata::check<LightHarmonics3D>(L, 1);
    lua::Stack::push(L, harmonics.getIlluminance(lua::Stack::read<Vec3>(L, 2).getNormalized()));
    return 1;
}

int LightHarmonics3DBinding::equal(lua_State* L) {
    const LightHarmonics3D* first = lua::Userdata::test<LightHarmonics3D>(L, 1);
    const LightHarmonics3D* second = lua::Userdata::test<LightHarmonics3D>(L, 2);
    lua_pushboolean(L, first != nullptr && second != nullptr && *first == *second ? 1 : 0);
    return 1;
}

} // namespace haylen::lua::lighting3d
