#include "3d/graphics/Material3DBinding.hpp"

#include <lua.hpp>

#include <type_traits>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Material3D;

int Material3DBinding::create(lua_State* L) {
    Material3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        lua::Table::checkFields(L, 1, {kFields});
        lua::Table::readField(L, 1, "model", options.model);
        lua::Table::readField(L, 1, "baseColor", options.baseColor);
        lua::Table::readField(L, 1, "baseColorTexture", options.baseColorTexture);
        lua::Table::readField(L, 1, "metallic", options.metallic);
        lua::Table::readField(L, 1, "roughness", options.roughness);
        lua::Table::readField(L, 1, "alphaMode", options.alphaMode);
        lua::Table::readField(L, 1, "alphaCutoff", options.alphaCutoff);
        lua::Table::readField(L, 1, "doubleSided", options.doubleSided);
    }

    lua::Userdata::emplace<Material3D>(L, Material3D::create(options));
    return 1;
}

template <auto Field> int Material3DBinding::getOption(lua_State* L) {
    const Material3D::Options& options = lua::Userdata::check<Material3D>(L, 1).getOptions();
    lua::Stack::push(L, options.*Field);
    return 1;
}

// The other options keep their values, and the new one takes the check of the options.
template <auto Field> int Material3DBinding::setOption(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    Material3D::Options options = material.getOptions();
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    material.setOptions(options);
    return 0;
}

int Material3DBinding::getBaseColorTexture(lua_State* L) {
    const graphics::Texture& texture = lua::Userdata::check<Material3D>(L, 1).getOptions().baseColorTexture;
    if (!texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, texture);
    return 1;
}

// Setting `nil` takes the texture away, so only the base color and the vertex colors give the surface its color.
int Material3DBinding::setBaseColorTexture(lua_State* L) {
    Material3D& material = lua::Userdata::check<Material3D>(L, 1);
    Material3D::Options options = material.getOptions();
    options.baseColorTexture = lua_isnil(L, 3) ? graphics::Texture() : lua::Stack::read<graphics::Texture>(L, 3);
    material.setOptions(options);
    return 0;
}

void Material3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Material3D>(L).property("model", &lua::Binding::native<&getOption<&Material3D::Options::model>>, &lua::Binding::native<&setOption<&Material3D::Options::model>>).property("metallic", &lua::Binding::native<&getOption<&Material3D::Options::metallic>>, &lua::Binding::native<&setOption<&Material3D::Options::metallic>>).property("roughness", &lua::Binding::native<&getOption<&Material3D::Options::roughness>>, &lua::Binding::native<&setOption<&Material3D::Options::roughness>>).property("baseColor", &lua::Binding::native<&getOption<&Material3D::Options::baseColor>>, &lua::Binding::native<&setOption<&Material3D::Options::baseColor>>).property("baseColorTexture", &lua::Binding::native<&getBaseColorTexture>, &lua::Binding::native<&setBaseColorTexture>).property("alphaMode", &lua::Binding::native<&getOption<&Material3D::Options::alphaMode>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaMode>>).property("alphaCutoff", &lua::Binding::native<&getOption<&Material3D::Options::alphaCutoff>>, &lua::Binding::native<&setOption<&Material3D::Options::alphaCutoff>>).property("doubleSided", &lua::Binding::native<&getOption<&Material3D::Options::doubleSided>>, &lua::Binding::native<&setOption<&Material3D::Options::doubleSided>>).meta("__eq", &lua::Userdata::equal<Material3D>).install();
}

} // namespace haylen::lua::graphics3d
