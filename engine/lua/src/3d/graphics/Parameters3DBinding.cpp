#include "3d/graphics/Parameters3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/Camera3DBinding.hpp"
#include "graphics/ShaderValueBinding.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::Parameters3D;
using haylen::graphics3d::Renderer3D;

template <typename Store> void Parameters3DBinding::readValues(lua_State* L, int index, Store&& store) {
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("Tables of parameters only accept string keys.");
        }

        const std::string_view name = lua_tostring(L, -2);
        const lua::graphics::ShaderValueBinding::Value value = lua::graphics::ShaderValueBinding::readNumbers(L, -1);
        if (value.color) {
            store(name, haylen::math::Color{value.numbers[0], value.numbers[1], value.numbers[2], value.numbers[3]});
        } else {
            store(name, value.numbers);
        }

        lua_pop(L, 1);
    }
}

// A single number returns as a number, a color as a color and every other uniform as the list of its numbers.
void Parameters3DBinding::pushValues(lua_State* L, const Parameters3D::Collection& collection) {
    lua_createtable(L, 0, static_cast<int>(collection.values.size()));
    for (const Parameters3D::Value& value : collection.values) {
        if (value.color) {
            lua::Stack::push(L, haylen::math::Color{value.numbers[0], value.numbers[1], value.numbers[2], value.numbers[3]});
        } else if (value.numbers.size() == 1) {
            lua::Stack::push(L, value.numbers.front());
        } else {
            lua::Stack::push(L, value.numbers);
        }

        lua_setfield(L, -2, value.name.c_str());
    }
}

int Parameters3DBinding::setParameters(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    Renderer3D& renderer = lua::Runtime::getEngine(L).getService<Renderer3D>();
    readValues(L, 2, [&](std::string_view uniform, const auto& value) { renderer.setParameters(name, uniform, value); });
    return 0;
}

int Parameters3DBinding::getParameters(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const Parameters3D::Collection* collection = lua::Runtime::getEngine(L).getService<Renderer3D>().getParameters().find(name);
    if (collection == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    pushValues(L, *collection);
    return 1;
}

int Parameters3DBinding::removeParameters(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<Renderer3D>().removeParameters(lua::Stack::read<std::string>(L, 1)));
    return 1;
}

int Parameters3DBinding::updateCameraParameters(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const std::string name = lua::Stack::read<std::string>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    readValues(L, 3, [&](std::string_view uniform, const auto& value) { camera.parameters.set(name, uniform, value); });
    return 0;
}

int Parameters3DBinding::removeCameraParameters(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Camera3D>(L, 1).parameters.remove(lua::Stack::read<std::string>(L, 2)));
    return 1;
}

int Parameters3DBinding::getCameraCollections(lua_State* L) {
    const std::vector<Parameters3D::Collection>& collections = lua::Userdata::check<Camera3D>(L, 1).parameters.getCollections();
    lua_createtable(L, 0, static_cast<int>(collections.size()));
    for (const Parameters3D::Collection& collection : collections) {
        pushValues(L, collection);
        lua_setfield(L, -2, collection.name.c_str());
    }

    return 1;
}

int Parameters3DBinding::setCameraCollections(lua_State* L) {
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    luaL_checktype(L, 3, LUA_TTABLE);
    Parameters3D parameters;
    lua_pushnil(L);
    while (lua_next(L, 3) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("Tables of parameters only accept string keys.");
        }

        const std::string name = lua_tostring(L, -2);
        if (!lua_istable(L, -1)) {
            throw std::runtime_error(std::format("The parameters \"{}\" of a camera take a table of values, such as {{ point = m.vec3(0, 1, 0) }}.", name));
        }

        readValues(L, -1, [&](std::string_view uniform, const auto& value) { parameters.set(name, uniform, value); });
        lua_pop(L, 1);
    }

    camera.parameters = std::move(parameters);
    return 0;
}

} // namespace haylen::lua::graphics3d
