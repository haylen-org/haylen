#include "xr/RigBinding.hpp"

#include <lua.hpp>

#include <optional>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::xr {

using haylen::xr::Rig;

int RigBinding::create(lua_State* L) {
    Rig::Options options;
    bool reduced = lua::Runtime::getEngine(L).getAccessibility().getSettings().reducedMotion;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("turning", options.turning);
        fields.read("snapAngle", options.snapAngle);
        fields.read("turnSpeed", options.turnSpeed);
        fields.read("moveSpeed", options.moveSpeed);
        fields.read("eyeHeight", options.eyeHeight);
        fields.read("vignetteStrength", options.vignetteStrength);
        fields.read("reducedMotion", reduced);
    }

    Rig& rig = lua::Userdata::emplace<Rig>(L, options);
    rig.setReducedMotion(reduced);
    return 1;
}

template <float Rig::Options::* Field> int RigBinding::getOption(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getOptions().*Field);
    return 1;
}

template <float Rig::Options::* Field> int RigBinding::setOption(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    Rig::Options options = rig.getOptions();
    options.*Field = lua::Stack::read<float>(L, 2);
    rig.setOptions(options);
    return 0;
}

int RigBinding::turning(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<Rig::Turning>::name(lua::Userdata::check<Rig>(L, 1).getOptions().turning));
    return 1;
}

int RigBinding::setTurning(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    Rig::Options options = rig.getOptions();
    options.turning = lua::Stack::read<Rig::Turning>(L, 2);
    rig.setOptions(options);
    return 0;
}

int RigBinding::position(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getPosition());
    return 1;
}

int RigBinding::setPosition(lua_State* L) {
    lua::Userdata::check<Rig>(L, 1).setPosition(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

int RigBinding::yaw(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getYaw());
    return 1;
}

int RigBinding::setYaw(lua_State* L) {
    lua::Userdata::check<Rig>(L, 1).setYaw(lua::Stack::read<float>(L, 2));
    return 0;
}

int RigBinding::heightOffset(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getHeightOffset());
    return 1;
}

int RigBinding::setHeightOffset(lua_State* L) {
    lua::Userdata::check<Rig>(L, 1).setHeightOffset(lua::Stack::read<float>(L, 2));
    return 0;
}

int RigBinding::reducedMotion(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).isReducedMotion());
    return 1;
}

int RigBinding::setReducedMotion(lua_State* L) {
    lua::Userdata::check<Rig>(L, 1).setReducedMotion(lua::Stack::read<bool>(L, 2));
    return 0;
}

int RigBinding::origin(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getOrigin());
    return 1;
}

int RigBinding::rotation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getRotation());
    return 1;
}

int RigBinding::vignette(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Rig>(L, 1).getVignette());
    return 1;
}

// Answers `{position, orientation}` of the head of the person in the world, or nil before the session drew its first frame.
int RigBinding::viewer(lua_State* L) {
    const Rig& rig = lua::Userdata::check<Rig>(L, 1);
    const std::optional<haylen::xr::Session::Pose> pose = rig.getViewerPose(lua::Userdata::check<haylen::xr::Session>(L, 2));
    if (!pose) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    SessionBinding::pushPose(L, *pose);
    return 1;
}

// Places a pose of the space of the session, such as a view, a location or the aim of a source of input, in the world, and answers `{position, orientation}`.
int RigBinding::toWorld(lua_State* L) {
    const Rig& rig = lua::Userdata::check<Rig>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getfield(L, 2, "position");
    lua_getfield(L, 2, "orientation");
    const haylen::xr::Session::Pose pose{.position = lua::Stack::read<haylen::math::Vec3>(L, -2), .orientation = lua::Stack::read<haylen::math::Quat>(L, -1)};
    lua_pop(L, 2);
    lua_createtable(L, 0, 2);
    SessionBinding::pushPose(L, rig.toWorld(pose));
    return 1;
}

int RigBinding::turn(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    rig.turn(lua::Userdata::check<haylen::xr::Session>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

int RigBinding::updateTurn(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    rig.updateTurn(lua::Userdata::check<haylen::xr::Session>(L, 2), lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4));
    return 0;
}

int RigBinding::move(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    rig.move(lua::Userdata::check<haylen::xr::Session>(L, 2), lua::Stack::read<haylen::math::Vec2>(L, 3), lua::Stack::read<float>(L, 4));
    return 0;
}

int RigBinding::teleport(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    rig.teleport(lua::Userdata::check<haylen::xr::Session>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), lua::Stack::read<std::optional<float>>(L, 4));
    return 0;
}

int RigBinding::recenter(lua_State* L) {
    Rig& rig = lua::Userdata::check<Rig>(L, 1);
    rig.recenter(lua::Userdata::check<haylen::xr::Session>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<Rig::Posture>(L, 5));
    return 0;
}

int RigBinding::calibrateHeight(lua_State* L) {
    lua::Userdata::check<Rig>(L, 1).calibrateHeight(lua::Userdata::check<haylen::xr::Session>(L, 2));
    return 0;
}

int RigBinding::update(lua_State* L) {
    lua::Userdata::check<Rig>(L, 1).update(lua::Stack::read<float>(L, 2));
    return 0;
}

void RigBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<Rig>(L)
        .property("turning", &lua::Binding::native<&turning>, &lua::Binding::native<&setTurning>)
        .property("snapAngle", &lua::Binding::native<&getOption<&Rig::Options::snapAngle>>, &lua::Binding::native<&setOption<&Rig::Options::snapAngle>>)
        .property("turnSpeed", &lua::Binding::native<&getOption<&Rig::Options::turnSpeed>>, &lua::Binding::native<&setOption<&Rig::Options::turnSpeed>>)
        .property("moveSpeed", &lua::Binding::native<&getOption<&Rig::Options::moveSpeed>>, &lua::Binding::native<&setOption<&Rig::Options::moveSpeed>>)
        .property("eyeHeight", &lua::Binding::native<&getOption<&Rig::Options::eyeHeight>>, &lua::Binding::native<&setOption<&Rig::Options::eyeHeight>>)
        .property("vignetteStrength", &lua::Binding::native<&getOption<&Rig::Options::vignetteStrength>>, &lua::Binding::native<&setOption<&Rig::Options::vignetteStrength>>)
        .property("position", &lua::Binding::native<&position>, &lua::Binding::native<&setPosition>)
        .property("yaw", &lua::Binding::native<&yaw>, &lua::Binding::native<&setYaw>)
        .property("heightOffset", &lua::Binding::native<&heightOffset>, &lua::Binding::native<&setHeightOffset>)
        .property("reducedMotion", &lua::Binding::native<&reducedMotion>, &lua::Binding::native<&setReducedMotion>)
        .property("origin", &lua::Binding::native<&origin>)
        .property("rotation", &lua::Binding::native<&rotation>)
        .property("vignette", &lua::Binding::native<&vignette>)
        .function("viewer", &lua::Binding::native<&viewer>)
        .function("toWorld", &lua::Binding::native<&toWorld>)
        .function("turn", &lua::Binding::native<&turn>)
        .function("updateTurn", &lua::Binding::native<&updateTurn>)
        .function("move", &lua::Binding::native<&move>)
        .function("teleport", &lua::Binding::native<&teleport>)
        .function("recenter", &lua::Binding::native<&recenter>)
        .function("calibrateHeight", &lua::Binding::native<&calibrateHeight>)
        .function("update", &lua::Binding::native<&update>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::xr
