#include "math/WaveSpectrum3DBinding.hpp"

#include <cstdint>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/GerstnerWaves3DBinding.hpp"

namespace haylen::lua::math {

using haylen::math::WaveSpectrum3D;

WaveSpectrum3D WaveSpectrum3DBinding::read(lua_State* L, int index) {
    if (const WaveSpectrum3D* spectrum = lua::Userdata::test<WaveSpectrum3D>(L, index)) {
        return *spectrum;
    }

    WaveSpectrum3D::Options options;
    const lua::Options fields(L, index, {kFields});
    fields.read("direction", options.direction);
    fields.read("windSpeed", options.windSpeed);
    fields.read("fetch", options.fetch);
    fields.read("spread", options.spread);
    fields.read("choppiness", options.choppiness);
    fields.read("height", options.height);
    auto seed = static_cast<lua_Integer>(options.seed);
    fields.read("seed", seed);
    options.seed = static_cast<std::uint64_t>(seed);
    return WaveSpectrum3D(options);
}

// Makes the sea of a wind with `waveSpectrum3d([options])`.
int WaveSpectrum3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<WaveSpectrum3D>(L, lua_isnoneornil(L, 1) ? WaveSpectrum3D(WaveSpectrum3D::Options{}) : read(L, 1));
    return 1;
}

// Returns the long waves of the sea with `spectrum.waves`.
int WaveSpectrum3DBinding::getWaves(lua_State* L) {
    lua::Userdata::emplace<haylen::math::GerstnerWaves3D>(L, lua::Userdata::check<WaveSpectrum3D>(L, 1).getWaves());
    return 1;
}

template <auto Getter> int WaveSpectrum3DBinding::getNumber(lua_State* L) {
    lua::Stack::push(L, (lua::Userdata::check<WaveSpectrum3D>(L, 1).*Getter)());
    return 1;
}

void WaveSpectrum3DBinding::install(lua_State* L) {
    lua::ClassBuilder<WaveSpectrum3D> builder(L);
    builder.property("waves", &lua::Binding::native<&getWaves>);
    builder.property("height", &lua::Binding::native<&getNumber<&WaveSpectrum3D::getHeight>>);
    builder.property("detailHeight", &lua::Binding::native<&getNumber<&WaveSpectrum3D::getDetailHeight>>);
    builder.property("detailWavelength", &lua::Binding::native<&getNumber<&WaveSpectrum3D::getDetailWavelength>>);
    builder.property("peakFrequency", &lua::Binding::native<&getNumber<&WaveSpectrum3D::getPeakFrequency>>);
    builder.property("scale", &lua::Binding::native<&getNumber<&WaveSpectrum3D::getScale>>);
    builder.install();
}

void WaveSpectrum3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&create>);
    lua_setfield(L, -2, "waveSpectrum3d");
}

} // namespace haylen::lua::math
