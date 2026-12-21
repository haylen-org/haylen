#include "3d/graphics/CameraControl3DBinding.hpp"

#include <lua.hpp>
#include <optional>

#include <stdexcept>
#include <utility>

#include "3d/graphics/Camera3DBinding.hpp"
#include "haylen/3d/graphics/FlyControl3D.hpp"
#include "haylen/3d/graphics/FollowControl3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/RailControl3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::CameraControl3D;
using haylen::graphics3d::CameraShake3D;
using haylen::graphics3d::CameraTransition3D;
using haylen::graphics3d::FlyControl3D;
using haylen::graphics3d::FollowControl3D;
using haylen::graphics3d::OrbitControl3D;
using haylen::graphics3d::RailControl3D;

// Lua counts gamepads from 1, like every other sequence in the language.
CameraControl3D::ReadOptions CameraControl3DBinding::readRead(const std::optional<lua::Options>& fields) {
    CameraControl3D::ReadOptions options;
    if (!fields) {
        return options;
    }

    std::size_t gamepad = 1;
    fields->read("gamepad", gamepad);
    if (gamepad < 1 || gamepad > haylen::input::Input::kMaxGamepads) {
        throw std::invalid_argument("The option \"gamepad\" of a camera control counts the gamepads from 1.");
    }

    options.gamepad = gamepad - 1;
    fields->read("rotateWithoutButton", options.rotateWithoutButton);
    fields->read("stickSpeed", options.stickSpeed);
    fields->read("triggerZoom", options.triggerZoom);
    return options;
}

CameraControl3DBinding::Control3D& CameraControl3DBinding::push(lua_State* L, Kind kind, int camera, int options, const std::optional<lua::Options>& fields) {
    luaL_checkudata(L, camera, lua::Type<Camera3D>::kName);
    Control3D& control = lua::Userdata::emplace<Control3D>(L, Control3D{.kind = kind, .read = readRead(fields)});
    lua::Userdata::setField(L, -1, "camera", camera);
    if (!lua_isnoneornil(L, options)) {
        lua_getfield(L, options, "follow");
        lua::Userdata::setField(L, -2, "follow", -1);
        lua_pop(L, 1);
    }
    return control;
}

int CameraControl3DBinding::createOrbit(lua_State* L) {
    OrbitControl3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kOrbitFields});
    if (fields) {
        fields->read("mode", options.mode);
        fields->read("target", options.target);
        fields->read("targetBounds", options.targetBounds);
        fields->read("distance", options.distance);
        fields->read("minDistance", options.minDistance);
        fields->read("maxDistance", options.maxDistance);
        fields->read("minPitch", options.minPitch);
        fields->read("maxPitch", options.maxPitch);
        fields->read("rotateSpeed", options.rotateSpeed);
        fields->read("panSpeed", options.panSpeed);
        fields->read("moveSpeed", options.moveSpeed);
        fields->read("zoomSpeed", options.zoomSpeed);
        fields->read("fastFactor", options.fastFactor);
        fields->read("smoothing", options.smoothing);
        fields->read("inertia", options.inertia);
    }

    // The control starts from the camera as it is, and a distance of the options then moves the camera to it.
    auto control = std::make_unique<OrbitControl3D>(options);
    control->attach(lua::Userdata::check<Camera3D>(L, 1));
    if (lua_istable(L, 2)) {
        const bool placed = lua_getfield(L, 2, "distance") != LUA_TNIL;
        lua_pop(L, 1);
        if (placed) {
            control->setDistance(options.distance);
        }
    }
    push(L, Kind::Orbit, 1, 2, fields).control = std::move(control);
    return 1;
}

int CameraControl3DBinding::createFly(lua_State* L) {
    FlyControl3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFlyFields});
    if (fields) {
        fields->read("mode", options.mode);
        fields->read("speed", options.speed);
        fields->read("fastFactor", options.fastFactor);
        fields->read("rotateSpeed", options.rotateSpeed);
        fields->read("minPitch", options.minPitch);
        fields->read("maxPitch", options.maxPitch);
        fields->read("zoomSpeed", options.zoomSpeed);
        fields->read("smoothing", options.smoothing);
    }

    auto control = std::make_unique<FlyControl3D>(options);
    control->attach(lua::Userdata::check<Camera3D>(L, 1));
    push(L, Kind::Fly, 1, 2, fields).control = std::move(control);
    return 1;
}

// The probe is a function of the options that takes a ray from the pivot toward the camera and returns the distance at which the ray hits something, or nil, such as a raycast of the physics of the app.
int CameraControl3DBinding::createFollow(lua_State* L) {
    FollowControl3D::Options options;
    bool probed = false;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFollowFields});
    if (fields) {
        fields->read("target", options.target);
        fields->read("pivot", options.pivot);
        fields->read("distance", options.distance);
        fields->read("minDistance", options.minDistance);
        fields->read("maxDistance", options.maxDistance);
        fields->read("minPitch", options.minPitch);
        fields->read("maxPitch", options.maxPitch);
        fields->read("rotateSpeed", options.rotateSpeed);
        fields->read("zoomSpeed", options.zoomSpeed);
        fields->read("margin", options.margin);
        fields->read("followSmoothing", options.followSmoothing);
        fields->read("turnSmoothing", options.turnSmoothing);
        fields->read("armSmoothing", options.armSmoothing);
        lua_getfield(L, 2, "probe");
        probed = !lua_isnil(L, -1);
        if (probed) {
            luaL_argexpected(L, lua_isfunction(L, -1), 2, "a function in \"probe\"");
        }
        lua_pop(L, 1);
    }

    Control3D& control = push(L, Kind::Follow, 1, 2, fields);
    if (probed) {
        lua_getfield(L, 2, "probe");
        lua::Userdata::setField(L, -2, "probe", -1);
        lua_pop(L, 1);
        options.probe = [&control](const haylen::math::Ray3D& ray) { return probe(control, ray); };
    }

    control.control = std::make_unique<FollowControl3D>(std::move(options));
    control.control->attach(lua::Userdata::check<Camera3D>(L, 1));
    return 1;
}

int CameraControl3DBinding::createRail(lua_State* L) {
    haylen::math::Spline3D rail = lua::Userdata::check<haylen::math::Spline3D>(L, 2);
    RailControl3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kRailFields});
    if (fields) {
        fields->read("distance", options.distance);
        fields->read("speed", options.speed);
        fields->read("target", options.target);
        fields->read("smoothing", options.smoothing);
    }

    auto control = std::make_unique<RailControl3D>(std::move(rail), options);
    control->attach(lua::Userdata::check<Camera3D>(L, 1));
    push(L, Kind::Rail, 1, 3, fields).control = std::move(control);
    return 1;
}

// The probe runs only inside the `update` of its control, whose Lua state and stack index it calls the function of the user value with.
std::optional<float> CameraControl3DBinding::probe(const Control3D& control, const haylen::math::Ray3D& ray) {
    lua_State* L = control.updating;
    if (L == nullptr) {
        throw std::logic_error("The probe of a follow control made in Lua runs only while its \"update\" runs.");
    }

    lua::Userdata::pushField(L, control.index, "probe");
    lua::Stack::push(L, ray);
    lua_call(L, 1, 1);
    std::optional<float> distance;
    if (!lua_isnil(L, -1)) {
        distance = static_cast<float>(luaL_checknumber(L, -1));
    }
    lua_pop(L, 1);
    return distance;
}

CameraControl3DBinding::Control3D& CameraControl3DBinding::check(lua_State* L) {
    return lua::Userdata::check<Control3D>(L, 1);
}

CameraControl3D::Input CameraControl3DBinding::readInput(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kInputFields});
    CameraControl3D::Input input;
    fields.read("rotate", input.rotate);
    fields.read("pan", input.pan);
    fields.read("zoom", input.zoom);
    fields.read("move", input.move);
    fields.read("fast", input.fast);
    return input;
}

// Moves the camera with `update(dt[, input])`, from the devices of the engine or from the input table of the app, after the target takes the world position of the object the control follows.
int CameraControl3DBinding::update(lua_State* L) {
    Control3D& control = check(L);
    const auto deltaTime = static_cast<float>(luaL_checknumber(L, 2));
    const CameraControl3D::Input input = lua_isnoneornil(L, 3) ? CameraControl3D::readInput(lua::Runtime::getEngine(L).getService<haylen::input::Input>(), control.read, deltaTime) : readInput(L, 3);

    lua::Userdata::pushField(L, 1, "follow");
    if (!lua_isnil(L, -1)) {
        lua_getfield(L, -1, "worldPosition");
        assignTarget(L, control, lua_gettop(L));
        lua_pop(L, 1);
    }
    lua_pop(L, 1);

    lua::Userdata::pushField(L, 1, "camera");
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, -1);
    control.updating = L;
    control.index = 1;
    control.control->update(camera, input, deltaTime);
    control.updating = nullptr;
    return 0;
}

// Takes the camera as it is now, such as after the app placed it in code.
int CameraControl3DBinding::attach(lua_State* L) {
    Control3D& control = check(L);
    lua::Userdata::pushField(L, 1, "camera");
    control.control->attach(lua::Userdata::check<Camera3D>(L, -1));
    return 0;
}

int CameraControl3DBinding::getTarget(lua_State* L) {
    const Control3D& control = check(L);
    switch (control.kind) {
    case Kind::Orbit:
        lua::Stack::push(L, static_cast<const OrbitControl3D&>(*control.control).getTarget());
        return 1;
    case Kind::Follow:
        lua::Stack::push(L, static_cast<const FollowControl3D&>(*control.control).getTarget());
        return 1;
    case Kind::Rail:
        lua::Stack::push(L, static_cast<const RailControl3D&>(*control.control).getTarget());
        return 1;
    case Kind::Fly:
        break;
    }
    return luaL_error(L, "A fly control has no \"target\". Use an orbit, follow or rail control to look at a point.");
}

int CameraControl3DBinding::setTarget(lua_State* L) {
    assignTarget(L, check(L), 3);
    return 0;
}

int CameraControl3DBinding::lookFrom(lua_State* L) {
    Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        return luaL_error(L, "Only an orbit control looks from a side of its target. Use \"graphics3d.newOrbitControl\" to turn a camera to an axis.");
    }

    static_cast<OrbitControl3D&>(*control.control).lookFrom(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

void CameraControl3DBinding::assignTarget(lua_State* L, Control3D& control, int value) {
    switch (control.kind) {
    case Kind::Orbit:
        static_cast<OrbitControl3D&>(*control.control).setTarget(lua::Stack::read<haylen::math::Vec3>(L, value));
        return;
    case Kind::Follow:
        static_cast<FollowControl3D&>(*control.control).setTarget(lua::Stack::read<haylen::math::Vec3>(L, value));
        return;
    case Kind::Rail:
        static_cast<RailControl3D&>(*control.control).setTarget(lua::Stack::read<std::optional<haylen::math::Vec3>>(L, value));
        return;
    case Kind::Fly:
        break;
    }
    luaL_error(L, "A fly control has no \"target\". Use an orbit, follow or rail control to look at a point.");
}

int CameraControl3DBinding::getFollow(lua_State* L) {
    luaL_checkudata(L, 1, lua::Type<Control3D>::kName);
    lua::Userdata::pushField(L, 1, "follow");
    return 1;
}

// Follows an object with a `worldPosition`, such as a node, or follows nothing with nil.
int CameraControl3DBinding::setFollow(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind == Kind::Fly) {
        return luaL_error(L, "A fly control follows nothing. Use an orbit, follow or rail control to follow an object.");
    }

    lua::Userdata::setField(L, 1, "follow", 3);
    return 0;
}

int CameraControl3DBinding::getTargetBounds(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        return luaL_error(L, "Only orbit controls have \"targetBounds\".");
    }

    lua::Stack::push(L, static_cast<const OrbitControl3D&>(*control.control).getTargetBounds());
    return 1;
}

// Keeps the target of an orbit control inside a box, or lets it go anywhere with nil.
int CameraControl3DBinding::setTargetBounds(lua_State* L) {
    Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        return luaL_error(L, "Only orbit controls have \"targetBounds\".");
    }

    static_cast<OrbitControl3D&>(*control.control).setTargetBounds(lua::Stack::read<std::optional<haylen::math::Box3D>>(L, 3));
    return 0;
}

int CameraControl3DBinding::getDistance(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind == Kind::Orbit) {
        lua_pushnumber(L, static_cast<const OrbitControl3D&>(*control.control).getDistance());
        return 1;
    }
    if (control.kind == Kind::Rail) {
        lua_pushnumber(L, static_cast<const RailControl3D&>(*control.control).getDistance());
        return 1;
    }
    return luaL_error(L, "Only orbit and rail controls have a \"distance\". A follow control has \"armLength\".");
}

int CameraControl3DBinding::setDistance(lua_State* L) {
    Control3D& control = check(L);
    const auto value = static_cast<float>(luaL_checknumber(L, 3));
    if (control.kind == Kind::Orbit) {
        static_cast<OrbitControl3D&>(*control.control).setDistance(value);
        return 0;
    }
    if (control.kind == Kind::Rail) {
        static_cast<RailControl3D&>(*control.control).setDistance(value);
        return 0;
    }
    return luaL_error(L, "Only orbit and rail controls have a \"distance\". A follow control has \"armLength\".");
}

int CameraControl3DBinding::getArmLength(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Follow) {
        return luaL_error(L, "Only follow controls have an \"armLength\".");
    }

    lua_pushnumber(L, static_cast<const FollowControl3D&>(*control.control).getArmLength());
    return 1;
}

int CameraControl3DBinding::getSpeed(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Fly) {
        return luaL_error(L, "Only fly controls have a \"speed\".");
    }

    lua_pushnumber(L, static_cast<const FlyControl3D&>(*control.control).getSpeed());
    return 1;
}

int CameraControl3DBinding::getCamera(lua_State* L) {
    luaL_checkudata(L, 1, lua::Type<Control3D>::kName);
    lua::Userdata::pushField(L, 1, "camera");
    return 1;
}

int CameraControl3DBinding::createShake(lua_State* L) {
    CameraShake3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kShakeFields});
    if (fields) {
        fields->read("maxAngles", options.maxAngles);
        fields->read("maxOffset", options.maxOffset);
        fields->read("decay", options.decay);
        fields->read("frequency", options.frequency);
        fields->read("seed", options.seed);
    }

    lua::Userdata::emplace<CameraShake3D>(L, options);
    return 1;
}

int CameraControl3DBinding::addTrauma(lua_State* L) {
    lua::Userdata::check<CameraShake3D>(L, 1).addTrauma(static_cast<float>(luaL_checknumber(L, 2)));
    return 0;
}

int CameraControl3DBinding::getTrauma(lua_State* L) {
    lua_pushnumber(L, lua::Userdata::check<CameraShake3D>(L, 1).getTrauma());
    return 1;
}

int CameraControl3DBinding::setTrauma(lua_State* L) {
    lua::Userdata::check<CameraShake3D>(L, 1).setTrauma(static_cast<float>(luaL_checknumber(L, 3)));
    return 0;
}

// Shakes the camera with `apply(camera, dt)` after its controls placed it.
int CameraControl3DBinding::applyShake(lua_State* L) {
    CameraShake3D& shake = lua::Userdata::check<CameraShake3D>(L, 1);
    shake.apply(lua::Userdata::check<Camera3D>(L, 2), static_cast<float>(luaL_checknumber(L, 3)));
    return 0;
}

int CameraControl3DBinding::createTransition(lua_State* L) {
    const Camera3D& from = lua::Userdata::check<Camera3D>(L, 1);
    CameraTransition3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kTransitionFields});
    if (fields) {
        fields->read("duration", options.duration);
        fields->read("easing", options.easing);
    }

    lua::Userdata::emplace<CameraTransition3D>(L, from, options);
    return 1;
}

// Blends the camera with `apply(camera, dt)` from where the transition started to where its controls placed it.
int CameraControl3DBinding::applyTransition(lua_State* L) {
    CameraTransition3D& transition = lua::Userdata::check<CameraTransition3D>(L, 1);
    transition.apply(lua::Userdata::check<Camera3D>(L, 2), static_cast<float>(luaL_checknumber(L, 3)));
    return 0;
}

int CameraControl3DBinding::getFinished(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<CameraTransition3D>(L, 1).isFinished() ? 1 : 0);
    return 1;
}

int CameraControl3DBinding::getProgress(lua_State* L) {
    lua_pushnumber(L, lua::Userdata::check<CameraTransition3D>(L, 1).getProgress());
    return 1;
}

int CameraControl3DBinding::framingDistance(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto sphere = lua::Stack::read<haylen::math::Sphere3D>(L, 2);
    const auto aspect = static_cast<float>(luaL_checknumber(L, 3));
    const auto padding = static_cast<float>(luaL_optnumber(L, 4, 0.1));
    lua_pushnumber(L, CameraControl3D::getFramingDistance(camera, sphere, aspect, padding));
    return 1;
}

int CameraControl3DBinding::framing(lua_State* L) {
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 1);
    const auto box = lua::Stack::read<haylen::math::Box3D>(L, 2);
    const auto aspect = static_cast<float>(luaL_checknumber(L, 3));
    CameraControl3D::FramingOptions options;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kFramingFields});
        fields.read("area", options.area);
        fields.read("padding", options.padding);
    }

    const CameraControl3D::Framing framed = CameraControl3D::getFraming(camera, box, aspect, options);
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, framed.target);
    lua_setfield(L, -2, "target");
    lua_pushnumber(L, framed.distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, framed.position);
    lua_setfield(L, -2, "position");
    lua_createtable(L, 0, 4);
    lua_pushnumber(L, framed.edges.left);
    lua_setfield(L, -2, "left");
    lua_pushnumber(L, framed.edges.right);
    lua_setfield(L, -2, "right");
    lua_pushnumber(L, framed.edges.bottom);
    lua_setfield(L, -2, "bottom");
    lua_pushnumber(L, framed.edges.top);
    lua_setfield(L, -2, "top");
    lua_setfield(L, -2, "edges");
    return 1;
}

void CameraControl3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Control3D>(L).property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>).property("follow", &lua::Binding::native<&getFollow>, &lua::Binding::native<&setFollow>).property("targetBounds", &lua::Binding::native<&getTargetBounds>, &lua::Binding::native<&setTargetBounds>).property("distance", &lua::Binding::native<&getDistance>, &lua::Binding::native<&setDistance>).property("armLength", &lua::Binding::native<&getArmLength>).property("speed", &lua::Binding::native<&getSpeed>).property("camera", &lua::Binding::native<&getCamera>).function("update", &lua::Binding::native<&update>).function("attach", &lua::Binding::native<&attach>).function("lookFrom", &lua::Binding::native<&lookFrom>).install();
    lua::ClassBuilder<CameraShake3D>(L).property("trauma", &lua::Binding::native<&getTrauma>, &lua::Binding::native<&setTrauma>).function("addTrauma", &lua::Binding::native<&addTrauma>).function("apply", &lua::Binding::native<&applyShake>).install();
    lua::ClassBuilder<CameraTransition3D>(L).property("finished", &lua::Binding::native<&getFinished>).property("progress", &lua::Binding::native<&getProgress>).function("apply", &lua::Binding::native<&applyTransition>).install();
}

} // namespace haylen::lua::graphics3d
