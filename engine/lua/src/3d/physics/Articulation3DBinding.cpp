#include "3d/physics/Articulation3DBinding.hpp"

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

Articulation3DBinding::Articulation& Articulation3DBinding::check(lua_State* L) {
    ScriptedArticulation& scripted = lua::Userdata::check<ScriptedArticulation>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the articulation was destroyed.");
    }

    if (!scripted.helper.isValid()) {
        throw std::runtime_error("The 3D articulation was destroyed.");
    }

    return scripted.helper;
}

// The parent of a link counts from one, as the links do.
Articulation3DBinding::Articulation::Link Articulation3DBinding::readLink(lua_State* L, int index) {
    const int table = lua_absindex(L, index);
    const lua::Options fields(L, table, {kLinkFields});
    Articulation::Link link;
    std::optional<lua_Integer> parent;
    fields.read("parent", parent);
    if (parent) {
        if (*parent < 1) {
            throw std::runtime_error("The \"parent\" of a link of a 3D articulation is the number of a link listed before it, counting from one.");
        }

        link.parent = static_cast<std::size_t>(*parent - 1);
    }

    fields.read("joint", link.joint);
    if (lua_getfield(L, table, "shape") != LUA_TNIL) {
        link.shape = CollisionShape3DBinding::check(L, -1);
    }

    lua_pop(L, 1);
    fields.read("position", link.position);
    fields.read("rotation", link.rotation);
    fields.read("mass", link.mass);
    fields.read("point", link.point);
    fields.read("axis", link.axis);
    fields.read("lower", link.lower);
    fields.read("upper", link.upper);
    fields.read("swingLimit", link.swingLimit);
    fields.read("damping", link.damping);
    fields.read("stiffness", link.stiffness);
    fields.read("friction", link.friction);
    return link;
}

std::size_t Articulation3DBinding::readLinkIndex(lua_State* L, int index, const Articulation& articulation) {
    const auto link = lua::Stack::read<lua_Integer>(L, index);
    luaL_argcheck(L, link >= 1 && static_cast<std::size_t>(link) <= articulation.getLinkCount(), index, "the link is outside the articulation");
    return static_cast<std::size_t>(link - 1);
}

// Makes an articulation with `world:addArticulation(options)`, whose links are a list of tables from the root down, and which keeps its world alive.
int Articulation3DBinding::addArticulation(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kOptionFields});
    Articulation::Options options;
    if (lua_getfield(L, 2, "links") != LUA_TNIL) {
        const int links = lua_gettop(L);
        luaL_checktype(L, links, LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, links));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, links, item);
            lua::Table::requireItemType(L, "links", item, LUA_TTABLE);
            options.links.push_back(readLink(L, -1));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    fields.read("substeps", options.substeps);
    fields.read("iterations", options.iterations);
    if (lua_getfield(L, 2, "category") != LUA_TNIL) {
        options.filter.category = Body3DBinding::readCategories(L, -1, "a 3D articulation", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.filter.mask = Body3DBinding::readCategories(L, -1, "a 3D articulation", "mask");
    }

    lua_pop(L, 1);
    fields.read("group", options.filter.group);
    fields.read("sleepEnabled", options.sleepEnabled);
    if (lua_getfield(L, 2, "parent") != LUA_TNIL) {
        options.parent = Body3DBinding::check(L, -1);
    }

    lua_pop(L, 1);
    lua::Userdata::emplace<ScriptedArticulation>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

// Returns the body of a link with `articulation:link(index)`.
int Articulation3DBinding::getLink(lua_State* L) {
    const Articulation& articulation = check(L);
    const haylen::physics3d::Body3D body = articulation.getLink(readLinkIndex(L, 2, articulation));
    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, body);
    return 1;
}

// Returns the type of the joint of a link with `articulation:jointType(index)`.
int Articulation3DBinding::getJointType(lua_State* L) {
    const Articulation& articulation = check(L);
    lua::Stack::push(L, articulation.getJointType(readLinkIndex(L, 2, articulation)));
    return 1;
}

int Articulation3DBinding::getJointPosition(lua_State* L) {
    const Articulation& articulation = check(L);
    lua::Stack::push(L, articulation.getJointPosition(readLinkIndex(L, 2, articulation)));
    return 1;
}

int Articulation3DBinding::setJointPosition(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.setJointPosition(readLinkIndex(L, 2, articulation), lua::Stack::read<float>(L, 3));
    return 0;
}

int Articulation3DBinding::getJointVelocity(lua_State* L) {
    const Articulation& articulation = check(L);
    lua::Stack::push(L, articulation.getJointVelocity(readLinkIndex(L, 2, articulation)));
    return 1;
}

int Articulation3DBinding::setJointVelocity(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.setJointVelocity(readLinkIndex(L, 2, articulation), lua::Stack::read<float>(L, 3));
    return 0;
}

int Articulation3DBinding::getJointRotation(lua_State* L) {
    const Articulation& articulation = check(L);
    lua::Stack::push(L, articulation.getJointRotation(readLinkIndex(L, 2, articulation)));
    return 1;
}

int Articulation3DBinding::setJointRotation(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.setJointRotation(readLinkIndex(L, 2, articulation), lua::Stack::read<haylen::math::Quat>(L, 3));
    return 0;
}

int Articulation3DBinding::getJointAngularVelocity(lua_State* L) {
    const Articulation& articulation = check(L);
    lua::Stack::push(L, articulation.getJointAngularVelocity(readLinkIndex(L, 2, articulation)));
    return 1;
}

int Articulation3DBinding::setJointAngularVelocity(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.setJointAngularVelocity(readLinkIndex(L, 2, articulation), lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

// Moves the target of the spring of a joint with `articulation:setJointTarget(index, value)`, a number for a revolute or prismatic joint and a quaternion for a spherical one.
int Articulation3DBinding::setJointTarget(lua_State* L) {
    Articulation& articulation = check(L);
    const std::size_t link = readLinkIndex(L, 2, articulation);
    if (lua_type(L, 3) == LUA_TNUMBER) {
        articulation.setJointTarget(link, lua::Stack::read<float>(L, 3));
        return 0;
    }

    articulation.setJointTarget(link, lua::Stack::read<haylen::math::Quat>(L, 3));
    return 0;
}

// Pushes a link in the next step with `articulation:applyForce(index, force[, point][, {wake}])`, at the world point when the call names one.
int Articulation3DBinding::applyForce(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.applyForce(readLinkIndex(L, 2, articulation), lua::Stack::read<haylen::math::Vec3>(L, 3), lua::Stack::read<std::optional<haylen::math::Vec3>>(L, 4), Body3DBinding::readWake(L, 5));
    return 0;
}

int Articulation3DBinding::applyTorque(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.applyTorque(readLinkIndex(L, 2, articulation), lua::Stack::read<haylen::math::Vec3>(L, 3), Body3DBinding::readWake(L, 4));
    return 0;
}

// Places a free root with `articulation:setRootTransform(position, rotation)`, which carries the whole tree.
int Articulation3DBinding::setRootTransform(lua_State* L) {
    Articulation& articulation = check(L);
    articulation.setRootTransform({.position = lua::Stack::read<haylen::math::Vec3>(L, 2), .rotation = lua::Stack::read<haylen::math::Quat>(L, 3)});
    return 0;
}

int Articulation3DBinding::getRootPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getRootTransform().position);
    return 1;
}

int Articulation3DBinding::setRootPosition(lua_State* L) {
    Articulation& articulation = check(L);
    Body::Transform transform = articulation.getRootTransform();
    transform.position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    articulation.setRootTransform(transform);
    return 0;
}

int Articulation3DBinding::getRootRotation(lua_State* L) {
    lua::Stack::push(L, check(L).getRootTransform().rotation);
    return 1;
}

int Articulation3DBinding::setRootRotation(lua_State* L) {
    Articulation& articulation = check(L);
    Body::Transform transform = articulation.getRootTransform();
    transform.rotation = lua::Stack::read<haylen::math::Quat>(L, 3);
    articulation.setRootTransform(transform);
    return 0;
}

int Articulation3DBinding::getRootLinearVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getRootLinearVelocity());
    return 1;
}

int Articulation3DBinding::setRootLinearVelocity(lua_State* L) {
    check(L).setRootLinearVelocity(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int Articulation3DBinding::getRootAngularVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getRootAngularVelocity());
    return 1;
}

int Articulation3DBinding::setRootAngularVelocity(lua_State* L) {
    check(L).setRootAngularVelocity(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int Articulation3DBinding::isAwake(lua_State* L) {
    lua::Stack::push(L, check(L).isAwake());
    return 1;
}

int Articulation3DBinding::setAwake(lua_State* L) {
    check(L).setAwake(lua::Stack::read<bool>(L, 3));
    return 0;
}

int Articulation3DBinding::getLinkCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getLinkCount()));
    return 1;
}

int Articulation3DBinding::isValid(lua_State* L) {
    const ScriptedArticulation& scripted = lua::Userdata::check<ScriptedArticulation>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

int Articulation3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedArticulation>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

void Articulation3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedArticulation>(L).function("link", &lua::Binding::native<&getLink>).function("jointType", &lua::Binding::native<&getJointType>).function("jointPosition", &lua::Binding::native<&getJointPosition>).function("setJointPosition", &lua::Binding::native<&setJointPosition>).function("jointVelocity", &lua::Binding::native<&getJointVelocity>).function("setJointVelocity", &lua::Binding::native<&setJointVelocity>).function("jointRotation", &lua::Binding::native<&getJointRotation>).function("setJointRotation", &lua::Binding::native<&setJointRotation>).function("jointAngularVelocity", &lua::Binding::native<&getJointAngularVelocity>).function("setJointAngularVelocity", &lua::Binding::native<&setJointAngularVelocity>).function("setJointTarget", &lua::Binding::native<&setJointTarget>).function("applyForce", &lua::Binding::native<&applyForce>).function("applyTorque", &lua::Binding::native<&applyTorque>).function("setRootTransform", &lua::Binding::native<&setRootTransform>).function("destroy", &lua::Binding::native<&destroy>).property("linkCount", &lua::Binding::native<&getLinkCount>).property("valid", &lua::Binding::native<&isValid>).property("rootPosition", &lua::Binding::native<&getRootPosition>, &lua::Binding::native<&setRootPosition>).property("rootRotation", &lua::Binding::native<&getRootRotation>, &lua::Binding::native<&setRootRotation>).property("rootLinearVelocity", &lua::Binding::native<&getRootLinearVelocity>, &lua::Binding::native<&setRootLinearVelocity>).property("rootAngularVelocity", &lua::Binding::native<&getRootAngularVelocity>, &lua::Binding::native<&setRootAngularVelocity>).property("awake", &lua::Binding::native<&isAwake>, &lua::Binding::native<&setAwake>).install();
}

} // namespace haylen::lua::physics3d
