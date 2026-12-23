#include "3d/graphics/LodGroup3DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <type_traits>

#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::LodGroup3D;
using haylen::graphics3d::LodGroups3D;
using haylen::graphics3d::MeshInstance3D;
using haylen::graphics3d::RenderWorld3D;

LodGroup3D LodGroup3DBinding::readGroup(lua_State* L, int index, int world) {
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, index);
    const int held = lua_absindex(L, world);
    lua::Userdata::pushField(L, index, "world");
    const bool own = lua_rawequal(L, -1, held) != 0;
    lua_pop(L, 1);
    if (!own) {
        throw std::runtime_error("This group of levels of detail belongs to another render world.");
    }

    return group;
}

void LodGroup3DBinding::pushGroup(lua_State* L, LodGroup3D group, int world) {
    if (!group.isValid()) {
        lua_pushnil(L);
        return;
    }

    const int held = lua_absindex(L, world);
    lua::Userdata::emplace<LodGroup3D>(L, group);
    lua::Userdata::setField(L, -1, "world", held);
}

// Adds a group with `world:addLodGroup(options)`, whose options are the properties of a group.
int LodGroup3DBinding::addLodGroup(lua_State* L) {
    RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields});
    LodGroups3D::Options options;
    fields.read("screenSizes", options.screenSizes);
    fields.read("lodBias", options.lodBias);
    fields.read("minLodLevel", options.minLodLevel);
    fields.read("bounds", options.bounds);
    fields.read("lodGroupLevel", options.lodGroupLevel);
    if (fields.push("lodGroup")) {
        options.lodGroup = readGroup(L, lua_gettop(L), 1);
        lua_pop(L, 1);
    }

    pushGroup(L, world.addLodGroup(options), 1);
    return 1;
}

int LodGroup3DBinding::removeLodGroup(lua_State* L) {
    RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    luaL_checktype(L, 2, LUA_TUSERDATA);
    world.removeLodGroup(readGroup(L, 2, 1));
    return 0;
}

int LodGroup3DBinding::containsLodGroup(lua_State* L) {
    const RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, 1) != 0 && world.containsLodGroup(group) ? 1 : 0);
    return 1;
}

int LodGroup3DBinding::getLodGroupCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(RenderWorld3DBinding::checkWorld(L, 1).getLodGroupCount()));
    return 1;
}

int LodGroup3DBinding::getInstanceGroup(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    pushGroup(L, world.getMembership(instance).group, -1);
    return 1;
}

// An instance keeps its level as it goes from one group to another.
int LodGroup3DBinding::setInstanceGroup(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    const LodGroup3D group = readGroup(L, 3, -1);
    world.joinLodGroup(instance, {.group = group, .level = group.isValid() ? world.getMembership(instance).level : 0});
    return 0;
}

int LodGroup3DBinding::getInstanceLevel(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    lua::Stack::push(L, RenderWorld3DBinding::pushWorldOf(L, 1).getMembership(instance).level);
    return 1;
}

int LodGroup3DBinding::setInstanceLevel(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const auto level = lua::Stack::read<std::uint32_t>(L, 3);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    world.joinLodGroup(instance, {.group = world.getMembership(instance).group, .level = level});
    return 0;
}

template <auto Field> int LodGroup3DBinding::getField(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    lua::Stack::push(L, RenderWorld3DBinding::pushWorldOf(L, 1).getLodGroup(group).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addLodGroup`.
template <auto Field> int LodGroup3DBinding::setField(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    LodGroups3D::Options options = world.getLodGroup(group);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setLodGroup(group, options);
    return 0;
}

int LodGroup3DBinding::getBounds(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    lua::Stack::push(L, RenderWorld3DBinding::pushWorldOf(L, 1).getLodGroupBounds(group));
    return 1;
}

int LodGroup3DBinding::getGroup(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    pushGroup(L, world.getLodGroup(group).lodGroup, -1);
    return 1;
}

int LodGroup3DBinding::setGroup(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    LodGroups3D::Options options = world.getLodGroup(group);
    options.lodGroup = readGroup(L, 3, -1);
    options.lodGroupLevel = options.lodGroup.isValid() ? options.lodGroupLevel : 0;
    world.setLodGroup(group, options);
    return 0;
}

int LodGroup3DBinding::getLodLevel(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    lua::Stack::push(L, RenderWorld3DBinding::pushWorldOf(L, 1).getLodGroupLevel(group));
    return 1;
}

int LodGroup3DBinding::getValid(lua_State* L) {
    const LodGroup3D group = lua::Userdata::check<LodGroup3D>(L, 1);
    lua_pushboolean(L, RenderWorld3DBinding::pushWorldOf(L, 1).containsLodGroup(group) ? 1 : 0);
    return 1;
}

// Two userdata are the same group when they hold one handle of one world.
int LodGroup3DBinding::equal(lua_State* L) {
    const LodGroup3D* first = lua::Userdata::test<LodGroup3D>(L, 1);
    const LodGroup3D* second = lua::Userdata::test<LodGroup3D>(L, 2);
    if (first == nullptr || second == nullptr || *first != *second) {
        lua_pushboolean(L, 0);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "world");
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, -2));
    return 1;
}

void LodGroup3DBinding::install(lua_State* L) {
    lua::ClassBuilder<LodGroup3D>(L).property("screenSizes", &lua::Binding::native<&getField<&LodGroups3D::Options::screenSizes>>, &lua::Binding::native<&setField<&LodGroups3D::Options::screenSizes>>).property("lodBias", &lua::Binding::native<&getField<&LodGroups3D::Options::lodBias>>, &lua::Binding::native<&setField<&LodGroups3D::Options::lodBias>>).property("minLodLevel", &lua::Binding::native<&getField<&LodGroups3D::Options::minLodLevel>>, &lua::Binding::native<&setField<&LodGroups3D::Options::minLodLevel>>).property("bounds", &lua::Binding::native<&getBounds>, &lua::Binding::native<&setField<&LodGroups3D::Options::bounds>>).property("lodGroup", &lua::Binding::native<&getGroup>, &lua::Binding::native<&setGroup>).property("lodGroupLevel", &lua::Binding::native<&getField<&LodGroups3D::Options::lodGroupLevel>>, &lua::Binding::native<&setField<&LodGroups3D::Options::lodGroupLevel>>).property("lodLevel", &lua::Binding::native<&getLodLevel>).property("valid", &lua::Binding::native<&getValid>).meta("__eq", &lua::Binding::native<&equal>).install();
}

} // namespace haylen::lua::graphics3d
