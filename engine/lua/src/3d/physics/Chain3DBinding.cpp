#include "3d/physics/Chain3DBinding.hpp"

#include <memory>
#include <optional>
#include <utility>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/JointBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

Chain3DBinding::Chain& Chain3DBinding::check(lua_State* L) {
    ScriptedChain& scripted = lua::Userdata::check<ScriptedChain>(L, 1);
    if (scripted.world->isDestroyed()) {
        luaL_error(L, "The 3D physics world of the chain was destroyed.");
    }

    if (!scripted.helper.isValid()) {
        luaL_error(L, "The 3D chain was destroyed.");
    }

    return scripted.helper;
}

// Makes a chain with `world:addChain(options)`, which keeps its world alive.
int Chain3DBinding::addChain(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kOptionFields});
    Chain::Options options;
    lua::Table::readField(L, 2, "start", options.start);
    lua::Table::readField(L, 2, "end", options.end);
    lua::Table::readField(L, 2, "links", options.links);
    if (lua_getfield(L, 2, "shape") != LUA_TNIL) {
        options.shape = CollisionShape3DBinding::check(L, -1);
    }

    lua_pop(L, 1);
    for (const auto& [field, target] : {std::pair{"startBody", &options.startBody}, std::pair{"endBody", &options.endBody}}) {
        if (lua_getfield(L, 2, field) != LUA_TNIL) {
            *target = BodyBinding::check(L, -1);
        }

        lua_pop(L, 1);
    }

    lua::Table::readField(L, 2, "radius", options.radius);
    lua::Table::readField(L, 2, "mass", options.mass);
    lua::Table::readField(L, 2, "linearDamping", options.linearDamping);
    lua::Table::readField(L, 2, "angularDamping", options.angularDamping);
    lua::Table::readField(L, 2, "pinStart", options.pinStart);
    lua::Table::readField(L, 2, "pinEnd", options.pinEnd);
    lua::Table::readField(L, 2, "tethers", options.tethers);
    lua::Table::readField(L, 2, "breakForce", options.breakForce);
    if (lua_getfield(L, 2, "category") != LUA_TNIL) {
        options.filter.category = BodyBinding::readCategories(L, -1, "a 3D chain", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.filter.mask = BodyBinding::readCategories(L, -1, "a 3D chain", "mask");
    }

    lua_pop(L, 1);
    lua::Table::readField(L, 2, "group", options.filter.group);
    lua::Userdata::emplace<ScriptedChain>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    WorldBinding::keepHelper(L, 1, -1);
    return 1;
}

// Returns a link counted from one with `chain:link(index)`.
int Chain3DBinding::getLink(lua_State* L) {
    const Chain& chain = check(L);
    const auto index = lua::Stack::read<lua_Integer>(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= chain.getLinkCount(), 2, "the link is outside the chain");
    const haylen::physics3d::Body body = chain.getLink(static_cast<std::size_t>(index - 1));
    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, body);
    return 1;
}

// Returns the joint before a link with `chain:joint(index)`, and the joint to the end with the index one past the last link, or `nil` where the chain hangs free.
int Chain3DBinding::getJoint(lua_State* L) {
    const Chain& chain = check(L);
    const auto index = lua::Stack::read<lua_Integer>(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= chain.getLinkCount() + 1, 2, "the joint is outside the chain");
    const std::optional<haylen::physics3d::Joint> joint = chain.getJoint(static_cast<std::size_t>(index - 1));
    if (!joint) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    JointBinding::push(L, -1, *joint);
    return 1;
}

int Chain3DBinding::getLinkCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getLinkCount()));
    return 1;
}

int Chain3DBinding::getLinkLength(lua_State* L) {
    lua::Stack::push(L, check(L).getLinkLength());
    return 1;
}

int Chain3DBinding::getLength(lua_State* L) {
    lua::Stack::push(L, check(L).getLength());
    return 1;
}

int Chain3DBinding::getStretch(lua_State* L) {
    lua::Stack::push(L, check(L).getStretch());
    return 1;
}

int Chain3DBinding::isTethered(lua_State* L) {
    lua::Stack::push(L, check(L).isTethered());
    return 1;
}

int Chain3DBinding::setTethered(lua_State* L) {
    check(L).setTethered(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Chain3DBinding::isValid(lua_State* L) {
    const ScriptedChain& scripted = lua::Userdata::check<ScriptedChain>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

int Chain3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedChain>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    WorldBinding::releaseHelper(L, -1, 1);
    return 0;
}

void Chain3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedChain>(L).function("link", &lua::Binding::native<&getLink>).function("joint", &lua::Binding::native<&getJoint>).function("destroy", &lua::Binding::native<&destroy>).property("linkCount", &lua::Binding::native<&getLinkCount>).property("linkLength", &lua::Binding::native<&getLinkLength>).property("length", &lua::Binding::native<&getLength>).property("stretch", &lua::Binding::native<&getStretch>).property("tethered", &lua::Binding::native<&isTethered>, &lua::Binding::native<&setTethered>).property("valid", &lua::Binding::native<&isValid>).install();
}

} // namespace haylen::lua::physics3d
