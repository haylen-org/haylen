#include "3d/graphics/Decal3DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <type_traits>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::DecalInstance3D;
using haylen::graphics3d::RenderWorld3D;

RenderWorld3D::DecalOptions Decal3DBinding::readOptions(lua_State* L, int index) {
    RenderWorld3D::DecalOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFields});
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("size", options.size);
    fields.read("color", options.color);
    fields.read("baseColorTexture", options.baseColorTexture);
    fields.read("coversColor", options.coversColor);
    fields.read("normalTexture", options.normalTexture);
    fields.read("normalScale", options.normalScale);
    fields.read("ormTexture", options.ormTexture);
    fields.read("metallic", options.metallic);
    fields.read("roughness", options.roughness);
    fields.read("emissiveColor", options.emissiveColor);
    fields.read("emissiveStrength", options.emissiveStrength);
    fields.read("emissiveTexture", options.emissiveTexture);
    fields.read("region", options.region);
    fields.read("maxAngle", options.maxAngle);
    fields.read("fadeAngle", options.fadeAngle);
    fields.read("maxDistance", options.maxDistance);
    fields.read("fadeDistance", options.fadeDistance);
    fields.read("layers", options.layers);
    fields.read("order", options.order);
    fields.read("visible", options.visible);
    return options;
}

// Adds a decal with `world:addDecal([options])`, whose options are the properties of a decal.
int Decal3DBinding::addDecal(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const DecalInstance3D decal = world.addDecal(readOptions(L, 2));
    lua::Userdata::emplace<DecalInstance3D>(L, decal);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int Decal3DBinding::removeDecal(lua_State* L) {
    RenderWorld3D& world = lua::Userdata::check<RenderWorld3D>(L, 1);
    const DecalInstance3D decal = lua::Userdata::check<DecalInstance3D>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    if (lua_rawequal(L, -1, 1) == 0) {
        throw std::runtime_error("This decal belongs to another render world.");
    }

    world.removeDecal(decal);
    return 0;
}

int Decal3DBinding::getDecalCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<RenderWorld3D>(L, 1).getDecalCount()));
    return 1;
}

int Decal3DBinding::setDecal(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setDecal(component, readOptions(L, 2));
    return 0;
}

template <auto Field> int Decal3DBinding::getField(lua_State* L) {
    const DecalInstance3D decal = lua::Userdata::check<DecalInstance3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    lua::Stack::push(L, world.getDecal(decal).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addDecal`.
template <auto Field> int Decal3DBinding::setField(lua_State* L) {
    const DecalInstance3D decal = lua::Userdata::check<DecalInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    RenderWorld3D::DecalOptions options = world.getDecal(decal);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setDecal(decal, options);
    return 0;
}

template <auto Field> int Decal3DBinding::getTexture(lua_State* L) {
    const DecalInstance3D decal = lua::Userdata::check<DecalInstance3D>(L, 1);
    const haylen::graphics::Texture& texture = RenderWorld3DBinding::pushWorldOf(L, 1).getDecal(decal).*Field;
    if (!texture.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, texture);
    return 1;
}

// Setting `nil` takes the texture away, so the value beside it alone draws the decal.
template <auto Field> int Decal3DBinding::setTexture(lua_State* L) {
    const DecalInstance3D decal = lua::Userdata::check<DecalInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    RenderWorld3D::DecalOptions options = world.getDecal(decal);
    options.*Field = lua_isnil(L, 3) ? haylen::graphics::Texture() : lua::Stack::read<haylen::graphics::Texture>(L, 3);
    world.setDecal(decal, options);
    return 0;
}

int Decal3DBinding::getValid(lua_State* L) {
    const DecalInstance3D decal = lua::Userdata::check<DecalInstance3D>(L, 1);
    lua_pushboolean(L, RenderWorld3DBinding::pushWorldOf(L, 1).containsDecal(decal) ? 1 : 0);
    return 1;
}

// Two userdata are the same decal when they hold one handle of one world.
int Decal3DBinding::equal(lua_State* L) {
    const DecalInstance3D* first = lua::Userdata::test<DecalInstance3D>(L, 1);
    const DecalInstance3D* second = lua::Userdata::test<DecalInstance3D>(L, 2);
    if (first == nullptr || second == nullptr || *first != *second) {
        lua_pushboolean(L, 0);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "world");
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, -2));
    return 1;
}

void Decal3DBinding::install(lua_State* L) {
    lua::ClassBuilder<DecalInstance3D>(L).property("position", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::position>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::position>>).property("rotation", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::rotation>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::rotation>>).property("size", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::size>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::size>>).property("color", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::color>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::color>>).property("coversColor", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::coversColor>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::coversColor>>).property("normalScale", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::normalScale>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::normalScale>>).property("metallic", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::metallic>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::metallic>>).property("roughness", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::roughness>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::roughness>>).property("emissiveColor", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::emissiveColor>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::emissiveColor>>).property("emissiveStrength", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::emissiveStrength>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::emissiveStrength>>).property("region", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::region>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::region>>).property("maxAngle", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::maxAngle>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::maxAngle>>).property("fadeAngle", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::fadeAngle>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::fadeAngle>>).property("maxDistance", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::maxDistance>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::maxDistance>>).property("fadeDistance", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::fadeDistance>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::fadeDistance>>).property("layers", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::layers>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::layers>>).property("order", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::order>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::order>>).property("visible", &lua::Binding::native<&getField<&RenderWorld3D::DecalOptions::visible>>, &lua::Binding::native<&setField<&RenderWorld3D::DecalOptions::visible>>).property("baseColorTexture", &lua::Binding::native<&getTexture<&RenderWorld3D::DecalOptions::baseColorTexture>>, &lua::Binding::native<&setTexture<&RenderWorld3D::DecalOptions::baseColorTexture>>).property("normalTexture", &lua::Binding::native<&getTexture<&RenderWorld3D::DecalOptions::normalTexture>>, &lua::Binding::native<&setTexture<&RenderWorld3D::DecalOptions::normalTexture>>).property("ormTexture", &lua::Binding::native<&getTexture<&RenderWorld3D::DecalOptions::ormTexture>>, &lua::Binding::native<&setTexture<&RenderWorld3D::DecalOptions::ormTexture>>).property("emissiveTexture", &lua::Binding::native<&getTexture<&RenderWorld3D::DecalOptions::emissiveTexture>>, &lua::Binding::native<&setTexture<&RenderWorld3D::DecalOptions::emissiveTexture>>).property("valid", &lua::Binding::native<&getValid>).meta("__eq", &lua::Binding::native<&equal>).install();
}

} // namespace haylen::lua::graphics3d
