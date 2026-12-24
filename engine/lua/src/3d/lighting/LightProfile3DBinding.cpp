#include "3d/lighting/LightProfile3DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::lighting3d {

using haylen::core::FloatBuffer;
using haylen::lighting3d::LightProfile3D;

void LightProfile3DBinding::install(lua_State* L) {
    lua::ClassBuilder<LightProfile3D>(L).property("peakIntensity", &lua::Binding::native<&getPeakIntensity>).property("solidAngle", &lua::Binding::native<&getSolidAngle>).function("samples", &lua::Binding::native<&getSamples>).function("sample", &lua::Binding::native<&sample>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<LightProfile3D>>).install();
    lua::RegisteredObjects::add<LightProfile3D>(L);
}

int LightProfile3DBinding::create(lua_State* L) {
    const auto text = lua::Stack::read<std::string_view>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    push(L, LightProfile3D::fromIes(text, name));
    return 1;
}

int LightProfile3DBinding::createFromSamples(lua_State* L) {
    const lua::Options fields(L, 1, {kSampleFields});
    float peakIntensity = 0.0F;
    fields.read("peakIntensity", peakIntensity);
    std::vector<float> samples;
    if (fields.push("samples")) {
        if (const FloatBuffer* const buffer = lua::Userdata::test<FloatBuffer>(L, -1)) {
            samples.assign(buffer->getValues().begin(), buffer->getValues().end());
        } else {
            samples = lua::Stack::read<std::vector<float>>(L, -1);
        }

        lua_pop(L, 1);
    }

    push(L, LightProfile3D::fromSamples(peakIntensity, std::move(samples)));
    return 1;
}

int LightProfile3DBinding::getSamples(lua_State* L) {
    const std::span<const float> samples = lua::Userdata::check<LightProfile3D>(L, 1).getSamples();
    auto buffer = std::make_shared<FloatBuffer>(samples.size());
    buffer->set(0, samples);
    lua::Stack::push(L, std::move(buffer));
    return 1;
}

void LightProfile3DBinding::push(lua_State* L, const LightProfile3D& profile) {
    lua::Userdata::emplace<LightProfile3D>(L, profile);
}

int LightProfile3DBinding::getPeakIntensity(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<LightProfile3D>(L, 1).getPeakIntensity());
    return 1;
}

int LightProfile3DBinding::getSolidAngle(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<LightProfile3D>(L, 1).getSolidAngle());
    return 1;
}

int LightProfile3DBinding::sample(lua_State* L) {
    const LightProfile3D& profile = lua::Userdata::check<LightProfile3D>(L, 1);
    lua::Stack::push(L, profile.sample(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

} // namespace haylen::lua::lighting3d
