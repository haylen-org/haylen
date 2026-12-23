#include "3d/graphics/ClipGroup3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <type_traits>

#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/nodes/Component.hpp"
#include "nodes/ComponentBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::ClipGroup3D;
using haylen::graphics3d::ClipGroups3D;
using haylen::graphics3d::Material3D;
using haylen::graphics3d::MeshInstance3D;
using haylen::graphics3d::RenderWorld3D;

ClipGroup3D ClipGroup3DBinding::readGroup(lua_State* L, int index, int world) {
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, index);
    const int held = lua_absindex(L, world);
    lua::Userdata::pushField(L, index, "world");
    const bool own = lua_rawequal(L, -1, held) != 0;
    lua_pop(L, 1);
    if (!own) {
        throw std::runtime_error("This clip group belongs to another render world.");
    }

    return group;
}

std::optional<Material3D> ClipGroup3DBinding::readCap(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return std::nullopt;
    }

    return lua::Userdata::check<Material3D>(L, index);
}

void ClipGroup3DBinding::pushGroup(lua_State* L, ClipGroup3D group, int world) {
    if (!group.isValid()) {
        lua_pushnil(L);
        return;
    }

    const int held = lua_absindex(L, world);
    lua::Userdata::emplace<ClipGroup3D>(L, group);
    lua::Userdata::setField(L, -1, "world", held);
}

// Adds a group with `world:addClipGroup(options)`, whose options are the properties of a group.
int ClipGroup3DBinding::addClipGroup(lua_State* L) {
    RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kFields});
    ClipGroups3D::Options options;
    fields.read("planes", options.planes);
    fields.read("mode", options.mode);
    fields.read("shadows", options.shadows);
    fields.read("frame", options.frame);
    if (fields.push("cap")) {
        options.cap = readCap(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    if (fields.push("parent")) {
        options.parent = readGroup(L, lua_gettop(L), 1);
        lua_pop(L, 1);
    }

    pushGroup(L, world.addClipGroup(options), 1);
    return 1;
}

int ClipGroup3DBinding::removeClipGroup(lua_State* L) {
    RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    luaL_checktype(L, 2, LUA_TUSERDATA);
    world.removeClipGroup(readGroup(L, 2, 1));
    return 0;
}

int ClipGroup3DBinding::containsClipGroup(lua_State* L) {
    const RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, 1) != 0 && world.containsClipGroup(group) ? 1 : 0);
    return 1;
}

// Returns the group of the nearest `clipGroup3d` component at a node or above it with `world:findClipGroup(node)`, or nil without one and for a node that shows in another world.
int ClipGroup3DBinding::findClipGroup(lua_State* L) {
    const RenderWorld3D& world = RenderWorld3DBinding::checkWorld(L, 1);
    const haylen::nodes3d::Node3D& node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 2);
    const ClipGroup3D group = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().findClipGroup(node);
    pushGroup(L, world.containsClipGroup(group) ? group : ClipGroup3D{}, 1);
    return 1;
}

int ClipGroup3DBinding::getClipGroupCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(RenderWorld3DBinding::checkWorld(L, 1).getClipGroupCount()));
    return 1;
}

int ClipGroup3DBinding::setClipCap(lua_State* L) {
    const haylen::nodes::Component& component = lua::Userdata::check<haylen::nodes::Component>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().setClipCap(component, readCap(L, 2));
    return 0;
}

int ClipGroup3DBinding::getInstanceGroup(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    pushGroup(L, world.getJoinedClipGroup(instance), -1);
    return 1;
}

int ClipGroup3DBinding::setInstanceGroup(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    world.joinClipGroup(instance, readGroup(L, 3, -1));
    return 0;
}

void ClipGroup3DBinding::pushPartGroup(lua_State* L, const RenderWorld3D::Part& part) {
    const ClipGroup3D group = part.getClipGroup();
    if (!group.isValid()) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::pushField(L, 1, "clipGroup");
    const ClipGroup3D* kept = lua::Userdata::test<ClipGroup3D>(L, -1);
    if (kept != nullptr && *kept == group) {
        return;
    }

    lua::Userdata::pushField(L, 1, "world");
    if (lua_isnil(L, -1)) {
        throw std::runtime_error("A component of a node gives this part its clip group. Read the group with \"world:findClipGroup(node)\".");
    }

    pushGroup(L, group, -1);
}

void ClipGroup3DBinding::takePartGroup(lua_State* L, RenderWorld3D::Part& part) {
    if (part.isInWorld()) {
        lua::Userdata::pushField(L, 1, "world");
        if (!lua_isnil(L, -1)) {
            static_cast<void>(readGroup(L, 3, -1));
        }
    }

    part.setClipGroup(lua_isnil(L, 3) ? ClipGroup3D{} : lua::Userdata::check<ClipGroup3D>(L, 3));
    lua::Userdata::setField(L, 1, "clipGroup", 3);
}

template <auto Field> int ClipGroup3DBinding::getField(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    lua::Stack::push(L, RenderWorld3DBinding::pushWorldOf(L, 1).getClipGroup(group).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addClipGroup`.
template <auto Field> int ClipGroup3DBinding::setField(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    ClipGroups3D::Options options = world.getClipGroup(group);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setClipGroup(group, options);
    return 0;
}

int ClipGroup3DBinding::getCap(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    const ClipGroups3D::Options& options = RenderWorld3DBinding::pushWorldOf(L, 1).getClipGroup(group);
    if (options.cap) {
        Material3DBinding::push(L, *options.cap);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int ClipGroup3DBinding::setCap(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    ClipGroups3D::Options options = world.getClipGroup(group);
    options.cap = readCap(L, 3);
    world.setClipGroup(group, options);
    return 0;
}

int ClipGroup3DBinding::getParent(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    const RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    pushGroup(L, world.getClipGroup(group).parent, -1);
    return 1;
}

int ClipGroup3DBinding::setParent(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    RenderWorld3D& world = RenderWorld3DBinding::pushWorldOf(L, 1);
    ClipGroups3D::Options options = world.getClipGroup(group);
    options.parent = readGroup(L, 3, -1);
    world.setClipGroup(group, options);
    return 0;
}

int ClipGroup3DBinding::getValid(lua_State* L) {
    const ClipGroup3D group = lua::Userdata::check<ClipGroup3D>(L, 1);
    lua_pushboolean(L, RenderWorld3DBinding::pushWorldOf(L, 1).containsClipGroup(group) ? 1 : 0);
    return 1;
}

// Two userdata are the same group when they hold one handle, which names its world too.
int ClipGroup3DBinding::equal(lua_State* L) {
    const ClipGroup3D* first = lua::Userdata::test<ClipGroup3D>(L, 1);
    const ClipGroup3D* second = lua::Userdata::test<ClipGroup3D>(L, 2);
    lua_pushboolean(L, first != nullptr && second != nullptr && *first == *second ? 1 : 0);
    return 1;
}

void ClipGroup3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<ClipGroup3D>(L)
        .property("planes", &lua::Binding::native<&getField<&ClipGroups3D::Options::planes>>, &lua::Binding::native<&setField<&ClipGroups3D::Options::planes>>)
        .property("mode", &lua::Binding::native<&getField<&ClipGroups3D::Options::mode>>, &lua::Binding::native<&setField<&ClipGroups3D::Options::mode>>)
        .property("shadows", &lua::Binding::native<&getField<&ClipGroups3D::Options::shadows>>, &lua::Binding::native<&setField<&ClipGroups3D::Options::shadows>>)
        .property("cap", &lua::Binding::native<&getCap>, &lua::Binding::native<&setCap>)
        .property("frame", &lua::Binding::native<&getField<&ClipGroups3D::Options::frame>>, &lua::Binding::native<&setField<&ClipGroups3D::Options::frame>>)
        .property("parent", &lua::Binding::native<&getParent>, &lua::Binding::native<&setParent>)
        .property("valid", &lua::Binding::native<&getValid>)
        .meta("__eq", &lua::Binding::native<&equal>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
