#include "3d/graphics/CameraControl3DBinding.hpp"

#include <algorithm>
#include <format>
#include <lua.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "3d/graphics/Camera3DBinding.hpp"
#include "haylen/3d/graphics/FlyControl3D.hpp"
#include "haylen/3d/graphics/FollowControl3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/PluginCameraControl3D.hpp"
#include "haylen/3d/graphics/RailControl3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::CameraControl3D;
using haylen::graphics3d::CameraShake3D;
using haylen::graphics3d::CameraTransition3D;
using haylen::graphics3d::FlyControl3D;
using haylen::graphics3d::FollowControl3D;
using haylen::graphics3d::Graphics3DPlugin;
using haylen::graphics3d::OrbitControl3D;
using haylen::graphics3d::PluginCameraControl3D;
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
    fields->read("view", options.view);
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
        fields->read("bobHeight", options.bobHeight);
        fields->read("bobSway", options.bobSway);
        fields->read("stepLength", options.stepLength);
        fields->read("rollSpeed", options.rollSpeed);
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

haylen::core::Json CameraControl3DBinding::readSetting(lua_State* L, std::string_view option) {
    haylen::core::Json value;
    lua::Table::readValue(L, option, value);
    try {
        haylen::core::JsonValidator::requireWritable(value);
    } catch (const std::invalid_argument& failure) {
        lua::Stack::push(L, std::string_view(failure.what()));
        lua::Table::raiseFieldError(L, option);
    }

    return value;
}

// The options that every control takes stay in the engine, and the others are the settings of the kind.
int CameraControl3DBinding::createNamed(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    haylen::core::Json settings = haylen::core::Json::object();
    std::optional<haylen::math::Vec3> target;
    std::optional<lua::Options> fields;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua_newtable(L);
        const int common = lua_gettop(L);
        for (lua_pushnil(L); lua_next(L, 3) != 0;) {
            luaL_argexpected(L, lua_type(L, -2) == LUA_TSTRING, 3, "a table of named options");
            const auto option = lua::Stack::read<std::string_view>(L, -2);
            if (std::ranges::find(kNamedFields, option) == kNamedFields.end()) {
                haylen::core::JsonValidator::requireWritableKey(option);
                settings[std::string(option)] = readSetting(L, option);
                lua_pop(L, 1);
                continue;
            }

            lua_pushvalue(L, -2);
            lua_insert(L, -2);
            lua_rawset(L, common);
        }

        fields = lua::Options(L, common, {kNamedFields});
        fields->read("target", target);
    }

    auto control = lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().createCameraControl(name, camera, settings.dump());
    control->setTarget(target);
    push(L, Kind::Plugin, 2, 3, fields).control = std::move(control);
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
        if (lua_isnumber(L, -1) == 0) {
            throw std::invalid_argument(std::format("The function \"probe\" of a camera control returns a distance or nil, and it returned a value of the type \"{}\".", luaL_typename(L, -1)));
        }

        distance = static_cast<float>(lua_tonumber(L, -1));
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
    input.reducedMotion = lua::Runtime::getEngine(L).getAccessibility().getSettings().reducedMotion;
    fields.read("rotate", input.rotate);
    fields.read("pan", input.pan);
    fields.read("zoom", input.zoom);
    fields.read("move", input.move);
    fields.read("roll", input.roll);
    fields.read("focus", input.focus);
    fields.read("aspect", input.aspect);
    fields.read("fast", input.fast);
    fields.read("reducedMotion", input.reducedMotion);
    return input;
}

CameraControl3D::Input CameraControl3DBinding::readDevices(lua_State* L, const CameraControl3D::ReadOptions& options, float deltaTime) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    CameraControl3D::Input input = CameraControl3D::readInput(engine.getService<haylen::input::Input>(), options, deltaTime);
    input.reducedMotion = engine.getAccessibility().getSettings().reducedMotion;
    return input;
}

// Moves the camera with `update(dt[, input])`, from the devices of the engine or from the input table of the app, after the target takes the world position of the object the control follows.
int CameraControl3DBinding::update(lua_State* L) {
    Control3D& control = check(L);
    const auto deltaTime = static_cast<float>(luaL_checknumber(L, 2));
    const CameraControl3D::Input input = lua_isnoneornil(L, 3) ? readDevices(L, control.read, deltaTime) : readInput(L, 3);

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

int CameraControl3DBinding::shiftOrigin(lua_State* L) {
    const Control3D& control = check(L);
    const auto offset = lua::Stack::read<haylen::math::DVec3>(L, 2);
    lua::Userdata::pushField(L, 1, "camera");
    lua::Userdata::check<Camera3D>(L, -1).shiftOrigin(offset);
    control.control->shiftOrigin(offset);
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
    case Kind::Plugin:
        lua::Stack::push(L, static_cast<const PluginCameraControl3D&>(*control.control).getTarget());
        return 1;
    case Kind::Fly:
        break;
    }
    throw std::runtime_error("A fly control has no \"target\". Use an orbit, follow or rail control to look at a point.");
}

int CameraControl3DBinding::setTarget(lua_State* L) {
    assignTarget(L, check(L), 3);
    return 0;
}

int CameraControl3DBinding::lookFrom(lua_State* L) {
    Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        throw std::runtime_error("Only an orbit control looks from a side of its target. Use \"graphics3d.newOrbitControl\" to turn a camera to an axis.");
    }

    static_cast<OrbitControl3D&>(*control.control).lookFrom(lua::Stack::read<haylen::math::Vec3>(L, 2));
    return 0;
}

int CameraControl3DBinding::frame(lua_State* L) {
    Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        throw std::runtime_error("Only an orbit control slides to frame a box. Use \"graphics3d.framing\" to place the camera of another control.");
    }

    const auto box = lua::Stack::read<haylen::math::Box3D>(L, 2);
    const auto aspect = static_cast<float>(luaL_checknumber(L, 3));
    const CameraControl3D::FramingOptions options = readFraming(L, 4);
    lua::Userdata::pushField(L, 1, "camera");
    static_cast<OrbitControl3D&>(*control.control).frame(lua::Userdata::check<Camera3D>(L, -1), box, aspect, options);
    return 0;
}

CameraControl3D::FramingOptions CameraControl3DBinding::readFraming(lua_State* L, int index) {
    CameraControl3D::FramingOptions options;
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kFramingFields});
        fields.read("area", options.area);
        fields.read("padding", options.padding);
    }

    return options;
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
    case Kind::Plugin:
        static_cast<PluginCameraControl3D&>(*control.control).setTarget(lua::Stack::read<std::optional<haylen::math::Vec3>>(L, value));
        return;
    case Kind::Fly:
        break;
    }
    throw std::runtime_error("A fly control has no \"target\". Use an orbit, follow or rail control to look at a point.");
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
        throw std::runtime_error("A fly control follows nothing. Use an orbit, follow or rail control to follow an object.");
    }

    lua::Userdata::setField(L, 1, "follow", 3);
    return 0;
}

int CameraControl3DBinding::getTargetBounds(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        throw std::runtime_error("Only orbit controls have \"targetBounds\".");
    }

    lua::Stack::push(L, static_cast<const OrbitControl3D&>(*control.control).getTargetBounds());
    return 1;
}

// Keeps the target of an orbit control inside a box, or lets it go anywhere with nil.
int CameraControl3DBinding::setTargetBounds(lua_State* L) {
    Control3D& control = check(L);
    if (control.kind != Kind::Orbit) {
        throw std::runtime_error("Only orbit controls have \"targetBounds\".");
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
    throw std::runtime_error("Only orbit and rail controls have a \"distance\". A follow control has \"armLength\".");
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
    throw std::runtime_error("Only orbit and rail controls have a \"distance\". A follow control has \"armLength\".");
}

int CameraControl3DBinding::getArmLength(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Follow) {
        throw std::runtime_error("Only follow controls have an \"armLength\".");
    }

    lua_pushnumber(L, static_cast<const FollowControl3D&>(*control.control).getArmLength());
    return 1;
}

int CameraControl3DBinding::getSpeed(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Fly) {
        throw std::runtime_error("Only fly controls have a \"speed\".");
    }

    lua_pushnumber(L, static_cast<const FlyControl3D&>(*control.control).getSpeed());
    return 1;
}

int CameraControl3DBinding::getPosition(lua_State* L) {
    const Control3D& control = check(L);
    if (control.kind != Kind::Fly) {
        throw std::runtime_error("Only fly controls have a \"position\".");
    }

    lua::Stack::push(L, static_cast<const FlyControl3D&>(*control.control).getPosition());
    return 1;
}

int CameraControl3DBinding::setPosition(lua_State* L) {
    Control3D& control = check(L);
    if (control.kind != Kind::Fly) {
        throw std::runtime_error("Only fly controls have a \"position\".");
    }

    static_cast<FlyControl3D&>(*control.control).setPosition(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int CameraControl3DBinding::getView(lua_State* L) {
    lua::Stack::push(L, check(L).read.view);
    return 1;
}

int CameraControl3DBinding::setView(lua_State* L) {
    check(L).read.view = lua::Stack::read<std::optional<haylen::math::Rect2D>>(L, 3);
    return 0;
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

// Shakes the camera with `apply(camera, dt, {reducedMotion})` after its controls placed it, which holds still while the person asked the system for less motion unless the option says otherwise.
int CameraControl3DBinding::applyShake(lua_State* L) {
    CameraShake3D& shake = lua::Userdata::check<CameraShake3D>(L, 1);
    Camera3D& camera = lua::Userdata::check<Camera3D>(L, 2);
    const auto deltaTime = static_cast<float>(luaL_checknumber(L, 3));
    bool reducedMotion = lua::Runtime::getEngine(L).getAccessibility().getSettings().reducedMotion;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 4, {kApplyShakeFields})) {
        fields->read("reducedMotion", reducedMotion);
    }

    shake.apply(camera, deltaTime, reducedMotion);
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
    const CameraControl3D::Framing framed = CameraControl3D::getFraming(camera, box, aspect, readFraming(L, 4));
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
    lua::ClassBuilder<Control3D>(L).property("target", &lua::Binding::native<&getTarget>, &lua::Binding::native<&setTarget>).property("follow", &lua::Binding::native<&getFollow>, &lua::Binding::native<&setFollow>).property("targetBounds", &lua::Binding::native<&getTargetBounds>, &lua::Binding::native<&setTargetBounds>).property("distance", &lua::Binding::native<&getDistance>, &lua::Binding::native<&setDistance>).property("armLength", &lua::Binding::native<&getArmLength>).property("speed", &lua::Binding::native<&getSpeed>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("view", &lua::Binding::native<&getView>, &lua::Binding::native<&setView>).property("camera", &lua::Binding::native<&getCamera>).function("update", &lua::Binding::native<&update>).function("attach", &lua::Binding::native<&attach>).function("shiftOrigin", &lua::Binding::native<&shiftOrigin>).function("lookFrom", &lua::Binding::native<&lookFrom>).function("frame", &lua::Binding::native<&frame>).install();
    lua::ClassBuilder<CameraShake3D>(L).property("trauma", &lua::Binding::native<&getTrauma>, &lua::Binding::native<&setTrauma>).function("addTrauma", &lua::Binding::native<&addTrauma>).function("apply", &lua::Binding::native<&applyShake>).install();
    lua::ClassBuilder<CameraTransition3D>(L).property("finished", &lua::Binding::native<&getFinished>).property("progress", &lua::Binding::native<&getProgress>).function("apply", &lua::Binding::native<&applyTransition>).method<&CameraTransition3D::shiftOrigin>("shiftOrigin").install();
}

} // namespace haylen::lua::graphics3d
