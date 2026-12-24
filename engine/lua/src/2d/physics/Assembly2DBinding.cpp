#include "2d/physics/Assembly2DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <string_view>
#include <vector>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/HandleObjects2D.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/Rope2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics2d::ScriptedHandle2D<haylen::physics2d::Rope2D>> {
    static constexpr const char* kName = "haylen.Rope2D";
    using Storage = lua::physics2d::ScriptedHandle2D<haylen::physics2d::Rope2D>;
};

template <> struct Type<lua::physics2d::ScriptedHandle2D<haylen::physics2d::Ragdoll2D>> {
    static constexpr const char* kName = "haylen.Ragdoll2D";
    using Storage = lua::physics2d::ScriptedHandle2D<haylen::physics2d::Ragdoll2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

void Assembly2DBinding::pushWorld(lua_State* L) {
    lua_getiuservalue(L, 1, 1);
}

// Builds a rope with `world:addRope({start, end, segments, thickness, density, friction, linearDamping, angularDamping, planks, pinStart, pinEnd, limitLength, startBody, endBody, category, mask, group})`.
int Assembly2DBinding::createRope(lua_State* L, bool bridge) {
    haylen::physics2d::PhysicsWorld2D& world = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kRopeFields});
    haylen::physics2d::Rope2D::Options options;
    fields.read("start", options.start);
    fields.read("end", options.end);
    fields.read("segments", options.segments);
    fields.read("thickness", options.thickness);
    fields.read("density", options.density);
    fields.read("friction", options.friction);
    fields.read("linearDamping", options.linearDamping);
    fields.read("angularDamping", options.angularDamping);
    fields.read("planks", options.planks);
    fields.read("pinStart", options.pinStart);
    fields.read("pinEnd", options.pinEnd);
    fields.read("limitLength", options.limitLength);
    options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, {});
    if (lua_getfield(L, 2, "startBody") != LUA_TNIL) {
        options.startBody = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, -1).handle;
    }

    if (lua_getfield(L, 2, "endBody") != LUA_TNIL) {
        options.endBody = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Body2D>>(L, -1).handle;
    }

    Physics2DBinding::push(L, 1, bridge ? haylen::physics2d::Rope2D::createBridge(world, options) : haylen::physics2d::Rope2D::create(world, options));
    return 1;
}

int Assembly2DBinding::addRope(lua_State* L) {
    return createRope(L, false);
}

int Assembly2DBinding::addBridge(lua_State* L) {
    return createRope(L, true);
}

int Assembly2DBinding::ropeBodies(lua_State* L) {
    const haylen::physics2d::Rope2D& rope = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle;
    pushWorld(L);
    Physics2DBinding::pushList(L, -1, rope.getBodies());
    return 1;
}

int Assembly2DBinding::ropeJoints(lua_State* L) {
    const haylen::physics2d::Rope2D& rope = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle;
    pushWorld(L);
    Physics2DBinding::pushList(L, -1, rope.getJoints());
    return 1;
}

// Returns `{position, rotation, length}` for each segment, which places a sprite on it.
int Assembly2DBinding::ropeSegments(lua_State* L) {
    const std::vector<haylen::physics2d::Rope2D::Segment> segments = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle.getSegments();
    lua_createtable(L, static_cast<int>(segments.size()), 0);
    for (std::size_t index = 0; index < segments.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, segments[index].position);
        lua_setfield(L, -2, "position");
        lua::Stack::push(L, segments[index].rotation);
        lua_setfield(L, -2, "rotation");
        lua::Stack::push(L, segments[index].length);
        lua_setfield(L, -2, "length");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Assembly2DBinding::ropePoints(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle.getPoints());
    return 1;
}

int Assembly2DBinding::ropeDestroy(lua_State* L) {
    lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle.destroy();
    return 0;
}

int Assembly2DBinding::ropeValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle.isValid());
    return 1;
}

int Assembly2DBinding::ropeSegmentLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L, 1).handle.getSegmentLength());
    return 1;
}

// Builds a ragdoll with `world:addRagdoll({position, height, density, friction, stiffness, category, mask, group, linearVelocity})`.
int Assembly2DBinding::addRagdoll(lua_State* L) {
    haylen::physics2d::PhysicsWorld2D& world = lua::Userdata::check<haylen::physics2d::PhysicsWorld2D>(L, 1);
    haylen::physics2d::Ragdoll2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kRagdollFields});
        fields.read("position", options.position);
        fields.read("height", options.height);
        fields.read("density", options.density);
        fields.read("friction", options.friction);
        fields.read("stiffness", options.stiffness);
        options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, options.filter);
        fields.read("linearVelocity", options.linearVelocity);
    }

    Physics2DBinding::push(L, 1, haylen::physics2d::Ragdoll2D::create(world, options));
    return 1;
}

haylen::physics2d::Ragdoll2D::Part Assembly2DBinding::readPart(lua_State* L) {
    const std::optional<haylen::physics2d::Ragdoll2D::Part> part = haylen::core::EnumNames<haylen::physics2d::Ragdoll2D::Part>::fromName(lua::Stack::read<std::string_view>(L, 2));
    if (!part) {
        luaL_argerror(L, 2, "unknown ragdoll part");
    }

    return *part;
}

int Assembly2DBinding::ragdollBody(lua_State* L) {
    const haylen::physics2d::Ragdoll2D& ragdoll = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle;
    const haylen::physics2d::Body2D body = ragdoll.getBody(readPart(L));
    pushWorld(L);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

// Returns the joint that holds a part to its parent part, or nil for the chest, which holds the others.
int Assembly2DBinding::ragdollJoint(lua_State* L) {
    const haylen::physics2d::Ragdoll2D& ragdoll = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle;
    const std::optional<haylen::physics2d::Joint2D> joint = ragdoll.getJoint(readPart(L));
    if (!joint) {
        lua_pushnil(L);
        return 1;
    }

    pushWorld(L);
    Physics2DBinding::push(L, -1, *joint);
    return 1;
}

// Returns the bodies keyed by part name, such as `head`, `chest` and `lowerLegLeft`.
int Assembly2DBinding::ragdollBodies(lua_State* L) {
    const haylen::physics2d::Ragdoll2D& ragdoll = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle;
    pushWorld(L);
    const int world = lua_gettop(L);
    lua_createtable(L, 0, static_cast<int>(haylen::physics2d::Ragdoll2D::kPartCount));
    for (std::size_t part = 0; part < haylen::physics2d::Ragdoll2D::kPartCount; ++part) {
        Physics2DBinding::push(L, world, ragdoll.getBodies()[part]);
        lua_setfield(L, -2, haylen::core::EnumNames<haylen::physics2d::Ragdoll2D::Part>::name(static_cast<haylen::physics2d::Ragdoll2D::Part>(part)).data());
    }

    return 1;
}

int Assembly2DBinding::ragdollJoints(lua_State* L) {
    const haylen::physics2d::Ragdoll2D& ragdoll = lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle;
    pushWorld(L);
    Physics2DBinding::pushList(L, -1, ragdoll.getJoints());
    return 1;
}

int Assembly2DBinding::ragdollDestroy(lua_State* L) {
    lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle.destroy();
    return 0;
}

int Assembly2DBinding::ragdollValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle.isValid());
    return 1;
}

int Assembly2DBinding::ragdollMass(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L, 1).handle.getMass());
    return 1;
}

void Assembly2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedHandle2D<haylen::physics2d::Rope2D>>(L).function("bodies", &lua::Binding::native<&ropeBodies>).function("joints", &lua::Binding::native<&ropeJoints>).function("segments", &lua::Binding::native<&ropeSegments>).function("points", &lua::Binding::native<&ropePoints>).function("destroy", &lua::Binding::native<&ropeDestroy>).property("valid", &lua::Binding::native<&ropeValid>).property("segmentLength", &lua::Binding::native<&ropeSegmentLength>).install();
    lua::ClassBuilder<ScriptedHandle2D<haylen::physics2d::Ragdoll2D>>(L).function("body", &lua::Binding::native<&ragdollBody>).function("bodies", &lua::Binding::native<&ragdollBodies>).function("joint", &lua::Binding::native<&ragdollJoint>).function("joints", &lua::Binding::native<&ragdollJoints>).function("destroy", &lua::Binding::native<&ragdollDestroy>).property("valid", &lua::Binding::native<&ragdollValid>).property("mass", &lua::Binding::native<&ragdollMass>).meta("__eq", &lua::Binding::native<&HandleObjects2D<haylen::physics2d::Ragdoll2D>::equal>).install();
    HandleObjects2D<haylen::physics2d::Ragdoll2D>::add(L);
}

} // namespace haylen::lua::physics2d
