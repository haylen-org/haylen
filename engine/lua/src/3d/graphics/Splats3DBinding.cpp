#include "3d/graphics/Splats3DBinding.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::SplatData3D;
using haylen::graphics3d::Splats3D;

void Splats3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Splats3D>(L).property("count", &lua::Binding::native<&getCount>).property("degree", &lua::Binding::native<&getDegree>).property("colorSpace", &lua::Binding::native<&getColorSpace>).property("bounds", &lua::Binding::native<&getBounds>).property("mesh", &lua::Binding::native<&getMesh>).property("material", &lua::Binding::native<&getMaterial>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Splats3D>>).install();
}

// The cloud reads the splats from the first table and the label of its images from the second, which is optional.
int Splats3DBinding::create(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kDataFields});
    SplatData3D data;
    readValues(L, 1, "positions", data.positions);
    readValues(L, 1, "rotations", data.rotations);
    readValues(L, 1, "scales", data.scales);
    readValues(L, 1, "opacities", data.opacities);
    readValues(L, 1, "harmonics", data.harmonics);
    fields.read("degree", data.degree);
    fields.read("colorSpace", data.colorSpace);

    std::string label;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options options(L, 2, {kOptionFields});
        options.read("label", label);
    }

    lua::Userdata::emplace<Splats3D>(L, Splats3D::create(lua::Runtime::getEngine(L).getGraphics(), data, {.label = label}));
    return 1;
}

int Splats3DBinding::setSplats(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const Splats3D& splats = lua::Userdata::check<Splats3D>(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setSplats(component, splats);
    return 0;
}

int Splats3DBinding::getSplats(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    const std::optional<Splats3D>& splats = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getSplats(component);
    if (!splats) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<Splats3D>(L, *splats);
    return 1;
}

void Splats3DBinding::push(lua_State* L, const std::optional<Splats3D>& splats) {
    if (!splats) {
        lua_pushboolean(L, 0);
        return;
    }

    lua::Userdata::emplace<Splats3D>(L, *splats);
}

void Splats3DBinding::pushAsset(lua_State* L, const Splats3D& splats) {
    lua::Userdata::emplace<Splats3D>(L, splats);
}

void Splats3DBinding::checkBytes(const char* field, std::size_t size, std::size_t valueSize) {
    if (size % valueSize != 0) {
        throw std::invalid_argument(std::format("The bytes of \"{}\" hold {} floats for each splat, and {} bytes are no whole number of splats.", field, valueSize / sizeof(float), size));
    }
}

int Splats3DBinding::getCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Splats3D>(L, 1).size());
    return 1;
}

int Splats3DBinding::getDegree(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Splats3D>(L, 1).getDegree());
    return 1;
}

int Splats3DBinding::getColorSpace(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Splats3D>(L, 1).getColorSpace());
    return 1;
}

int Splats3DBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Splats3D>(L, 1).getBounds());
    return 1;
}

int Splats3DBinding::getMesh(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, lua::Userdata::check<Splats3D>(L, 1).getMesh());
    return 1;
}

int Splats3DBinding::getMaterial(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Material3D>(L, lua::Userdata::check<Splats3D>(L, 1).getMaterial());
    return 1;
}

} // namespace haylen::lua::graphics3d
