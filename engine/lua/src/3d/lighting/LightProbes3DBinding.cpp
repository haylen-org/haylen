#include "3d/lighting/LightProbes3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/lighting/LightHarmonics3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::lighting3d {

using haylen::core::FloatBuffer;
using haylen::lighting3d::LightHarmonics3D;
using haylen::lighting3d::LightProbes3D;
using haylen::math::Vec3;

void LightProbes3DBinding::install(lua_State* L) {
    lua::ClassBuilder<LightProbes3D>(L).property("counts", &lua::Binding::native<&getCounts>).property("weights", &lua::Binding::native<&getWeights>).function("harmonics", &lua::Binding::native<&getHarmonics>).function("sample", &lua::Binding::native<&sample>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<LightProbes3D>>).install();
}

int LightProbes3DBinding::create(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields});
    LightProbes3D::Options options;
    if (fields.push("counts")) {
        options.counts = LightProbes3D::readCounts(lua::Stack::read<Vec3>(L, -1));
        lua_pop(L, 1);
    }

    if (fields.push("harmonics")) {
        options.harmonics = readHarmonics(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    fields.read("weights", options.weights);
    lua::Userdata::emplace<LightProbes3D>(L, LightProbes3D(std::move(options)));
    return 1;
}

std::vector<LightHarmonics3D> LightProbes3DBinding::readHarmonics(lua_State* L, int index) {
    const FloatBuffer* buffer = lua::Userdata::test<FloatBuffer>(L, index);
    if (buffer == nullptr) {
        return lua::Stack::read<std::vector<LightHarmonics3D>>(L, index);
    }

    const std::span<const float> numbers = buffer->getValues();
    if (numbers.size() % kProbeNumbers != 0) {
        throw std::invalid_argument("A buffer of the light of probes holds 27 numbers for each probe, three for each of its nine harmonics.");
    }

    std::vector<LightHarmonics3D> harmonics(numbers.size() / kProbeNumbers);
    for (std::size_t color = 0; color < numbers.size() / 3; ++color) {
        harmonics[color / LightHarmonics3D::kCount].colors[color % LightHarmonics3D::kCount] = {numbers[color * 3], numbers[color * 3 + 1], numbers[color * 3 + 2]};
    }

    return harmonics;
}

int LightProbes3DBinding::getCounts(lua_State* L) {
    lua::Stack::push(L, LightProbes3D::toVector(lua::Userdata::check<LightProbes3D>(L, 1).getCounts()));
    return 1;
}

int LightProbes3DBinding::getWeights(lua_State* L) {
    const std::span<const float> weights = lua::Userdata::check<LightProbes3D>(L, 1).getWeights();
    lua::Stack::push(L, std::vector<float>(weights.begin(), weights.end()));
    return 1;
}

int LightProbes3DBinding::getHarmonics(lua_State* L) {
    const std::span<const LightHarmonics3D> harmonics = lua::Userdata::check<LightProbes3D>(L, 1).getHarmonics();
    auto buffer = std::make_shared<FloatBuffer>(harmonics.size() * kProbeNumbers);
    const std::span<float> numbers = buffer->getValues();
    for (std::size_t color = 0; color < numbers.size() / 3; ++color) {
        const Vec3 value = harmonics[color / LightHarmonics3D::kCount].colors[color % LightHarmonics3D::kCount];
        numbers[color * 3] = value.x;
        numbers[color * 3 + 1] = value.y;
        numbers[color * 3 + 2] = value.z;
    }

    lua::Stack::push(L, std::move(buffer));
    return 1;
}

int LightProbes3DBinding::sample(lua_State* L) {
    const LightProbes3D& probes = lua::Userdata::check<LightProbes3D>(L, 1);
    lua::Userdata::emplace<LightHarmonics3D>(L, probes.sample(lua::Stack::read<Vec3>(L, 2)));
    return 1;
}

} // namespace haylen::lua::lighting3d
