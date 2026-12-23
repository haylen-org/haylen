#include "3d/graphics/VertexAnimation3DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/VertexAnimationData3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Material3D;
using haylen::graphics3d::VertexAnimation3D;
using haylen::graphics3d::VertexAnimationData3D;

void VertexAnimation3DBinding::install(lua_State* L) {
    lua::ClassBuilder<VertexAnimation3D>(L).property("mesh", &lua::Binding::native<&getMesh>).property("texture", &lua::Binding::native<&getTexture>).property("clips", &lua::Binding::native<&getClips>).property("materials", &lua::Binding::native<&getMaterials>).function("customData", &lua::Binding::native<&customData>).function("newMaterial", &lua::Binding::native<&newMaterial>).function("newMaterials", &lua::Binding::native<&newMaterials>).function("writeTo", &lua::Binding::native<&writeTo>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<VertexAnimation3D>>).install();
}

int VertexAnimation3DBinding::create(lua_State* L) {
    const VertexAnimationData3D& data = lua::Userdata::check<VertexAnimationData3D>(L, 1);
    const std::string name = lua_isnoneornil(L, 2) ? std::string() : lua::Stack::read<std::string>(L, 2);
    push(L, VertexAnimation3D::create(lua::Runtime::getEngine(L).getGraphics(), data, name));
    return 1;
}

void VertexAnimation3DBinding::push(lua_State* L, const VertexAnimation3D& animation) {
    lua::Userdata::emplace<VertexAnimation3D>(L, animation);
}

const haylen::graphics::Shader& VertexAnimation3DBinding::getSurface(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("vertexAnimation");
}

int VertexAnimation3DBinding::getMesh(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VertexAnimation3D>(L, 1).getMesh());
    return 1;
}

int VertexAnimation3DBinding::getTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<VertexAnimation3D>(L, 1).getTexture());
    return 1;
}

int VertexAnimation3DBinding::getClips(lua_State* L) {
    VertexAnimationData3DBinding::pushClips(L, lua::Userdata::check<VertexAnimation3D>(L, 1).getClips());
    return 1;
}

int VertexAnimation3DBinding::getMaterials(lua_State* L) {
    VertexAnimationData3DBinding::pushMaterials(L, lua::Userdata::check<VertexAnimation3D>(L, 1).getMaterials());
    return 1;
}

int VertexAnimation3DBinding::customData(lua_State* L) {
    const VertexAnimation3D& animation = lua::Userdata::check<VertexAnimation3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kPlaybackFields});
    std::string clip;
    fields.read("clip", clip);
    if (clip.empty()) {
        throw std::invalid_argument("An instance of a vertex animation needs the name of the \"clip\" that it plays.");
    }

    VertexAnimation3D::Playback playback{.clip = VertexAnimationData3DBinding::findClip(animation.getClips(), clip)};
    fields.read("speed", playback.speed);
    fields.read("time", playback.time);
    fields.read("worldTime", playback.worldTime);
    lua::Stack::push(L, animation.getCustomData(playback));
    return 1;
}

int VertexAnimation3DBinding::newMaterial(lua_State* L) {
    const VertexAnimation3D& animation = lua::Userdata::check<VertexAnimation3D>(L, 1);
    const Material3D source = lua_isnoneornil(L, 2) ? Material3D::create({}) : lua::Userdata::check<Material3D>(L, 2);
    lua::Stack::push(L, animation.makeMaterial(getSurface(L), source));
    return 1;
}

int VertexAnimation3DBinding::newMaterials(lua_State* L) {
    const VertexAnimation3D& animation = lua::Userdata::check<VertexAnimation3D>(L, 1);
    std::vector<Material3D> made = animation.makeMaterials(getSurface(L), RenderWorld3DBinding::readMaterials(L, 2, "materials"));
    lua_createtable(L, static_cast<int>(made.size()), 0);
    for (std::size_t slot = 0; slot < made.size(); ++slot) {
        lua::Stack::push(L, std::move(made[slot]));
        lua_rawseti(L, -2, static_cast<lua_Integer>(slot + 1));
    }

    return 1;
}

int VertexAnimation3DBinding::writeTo(lua_State* L) {
    lua::Userdata::check<VertexAnimation3D>(L, 1).writeTo(lua::Userdata::check<Material3D>(L, 2));
    return 0;
}

} // namespace haylen::lua::graphics3d
