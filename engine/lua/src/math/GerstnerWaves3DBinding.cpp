#include "math/GerstnerWaves3DBinding.hpp"

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::math {

using haylen::math::GerstnerWaves3D;

GerstnerWaves3D GerstnerWaves3DBinding::read(lua_State* L, int index) {
    const int list = lua_absindex(L, index);
    if (const GerstnerWaves3D* waves = lua::Userdata::test<GerstnerWaves3D>(L, list)) {
        return *waves;
    }

    luaL_checktype(L, list, LUA_TTABLE);
    std::vector<GerstnerWaves3D::Wave> waves;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        lua::Table::requireItemType(L, "waves", item, LUA_TTABLE);
        const int table = lua_gettop(L);
        lua::Table::checkFields(L, table, {kWaveFields});
        GerstnerWaves3D::Wave wave;
        lua::Table::readField(L, table, "direction", wave.direction);
        lua::Table::readField(L, table, "wavelength", wave.wavelength);
        lua::Table::readField(L, table, "amplitude", wave.amplitude);
        lua::Table::readField(L, table, "steepness", wave.steepness);
        lua::Table::readField(L, table, "phase", wave.phase);
        waves.push_back(wave);
        lua_pop(L, 1);
    }

    return GerstnerWaves3D(std::move(waves));
}

// Makes waves with `gerstnerWaves3d(waves)`.
int GerstnerWaves3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<GerstnerWaves3D>(L, read(L, 1));
    return 1;
}

// Returns the height, the normal and the velocity of the water over a point of the plane with `waves:sample(point, time)`.
int GerstnerWaves3DBinding::sample(lua_State* L) {
    const GerstnerWaves3D& waves = lua::Userdata::check<GerstnerWaves3D>(L, 1);
    const GerstnerWaves3D::Sample result = waves.sample(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<float>(L, 3));
    lua::Stack::push(L, result.height);
    lua::Stack::push(L, result.normal);
    lua::Stack::push(L, result.velocity);
    return 3;
}

// Returns where the water that rests at a point of the plane is with `waves:displacement(point, time)`.
int GerstnerWaves3DBinding::getDisplacement(lua_State* L) {
    const GerstnerWaves3D& waves = lua::Userdata::check<GerstnerWaves3D>(L, 1);
    lua::Stack::push(L, waves.getDisplacement(lua::Stack::read<haylen::math::Vec2>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

// Writes the places and the normals of a grid of the surface with `waves:sampleGrid(options)` into the buffers of `positions` and `normals`, or into new ones, and returns both.
int GerstnerWaves3DBinding::sampleGrid(lua_State* L) {
    const GerstnerWaves3D& waves = lua::Userdata::check<GerstnerWaves3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kGridFields});
    GerstnerWaves3D::Grid grid;
    for (const char* side : {"columns", "rows"}) {
        lua_getfield(L, 2, side);
        if (!lua_isinteger(L, -1) || lua_tointeger(L, -1) < 2 || lua_tointeger(L, -1) > static_cast<lua_Integer>(kMaxGridSide)) {
            luaL_error(L, "The option \"%s\" of a grid of the sea must be a whole number from 2 to %d.", side, static_cast<int>(kMaxGridSide));
        }

        (side[0] == 'c' ? grid.columns : grid.rows) = static_cast<std::size_t>(lua_tointeger(L, -1));
        lua_pop(L, 1);
    }

    lua::Table::readField(L, 2, "x", grid.origin.x);
    lua::Table::readField(L, 2, "z", grid.origin.y);
    lua_getfield(L, 2, "step");
    if (lua_type(L, -1) == LUA_TNUMBER) {
        const auto step = lua::Converter<float>::fromNumber(L, lua_tonumber(L, -1));
        grid.step = {step, step};
    } else if (!lua_isnil(L, -1)) {
        lua::Table::readValue(L, "step", grid.step);
    }

    lua_pop(L, 1);
    float time = 0.0F;
    lua::Table::readField(L, 2, "time", time);
    const std::size_t floats = grid.columns * grid.rows * 3;
    std::shared_ptr<haylen::core::FloatBuffer> positions = readInto(L, "positions", floats);
    std::shared_ptr<haylen::core::FloatBuffer> normals = readInto(L, "normals", floats);
    waves.sampleGrid(grid, time, positions->getValues(), normals->getValues());
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(positions));
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(normals));
    return 2;
}

// Returns the float buffer of the option, which must hold the floats of the grid, or a new one without it.
std::shared_ptr<haylen::core::FloatBuffer> GerstnerWaves3DBinding::readInto(lua_State* L, const char* key, std::size_t floats) {
    lua_getfield(L, 2, key);
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);
        return std::make_shared<haylen::core::FloatBuffer>(floats);
    }

    std::shared_ptr<haylen::core::FloatBuffer> buffer = lua::Userdata::checkShared<haylen::core::FloatBuffer>(L, -1);
    if (buffer->size() < floats) {
        luaL_error(L, "The buffer of \"%s\" holds %d floats, fewer than the %d of the three for each point of the grid.", key, static_cast<int>(buffer->size()), static_cast<int>(floats));
    }

    lua_pop(L, 1);
    return buffer;
}

int GerstnerWaves3DBinding::getMaxHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<GerstnerWaves3D>(L, 1).getMaxHeight());
    return 1;
}

int GerstnerWaves3DBinding::getWaveCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<GerstnerWaves3D>(L, 1).getWaves().size()));
    return 1;
}

void GerstnerWaves3DBinding::install(lua_State* L) {
    lua::ClassBuilder<GerstnerWaves3D>(L).function("sample", &lua::Binding::native<&sample>).function("displacement", &lua::Binding::native<&getDisplacement>).function("sampleGrid", &lua::Binding::native<&sampleGrid>).property("maxHeight", &lua::Binding::native<&getMaxHeight>).property("waveCount", &lua::Binding::native<&getWaveCount>).install();
}

void GerstnerWaves3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&create>);
    lua_setfield(L, -2, "gerstnerWaves3d");
}

} // namespace haylen::lua::math
