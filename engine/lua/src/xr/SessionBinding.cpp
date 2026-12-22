#include "xr/SessionBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "runtime/Owners.hpp"
#include "xr/LayerBinding.hpp"

namespace haylen::lua::xr {

void SessionBinding::pushPose(lua_State* L, const haylen::xr::Session::Pose& pose) {
    lua::Stack::push(L, pose.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, pose.orientation);
    lua_setfield(L, -2, "orientation");
}

void SessionBinding::pushLocation(lua_State* L, const haylen::xr::Session::Location& location) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, location.tracked);
    lua_setfield(L, -2, "tracked");
    pushPose(L, location.pose);
}

int SessionBinding::mode(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Mode>::name(lua::Userdata::check<haylen::xr::Session>(L, 1).getMode()));
    return 1;
}

int SessionBinding::space(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Space>::name(lua::Userdata::check<haylen::xr::Session>(L, 1).getSpace()));
    return 1;
}

int SessionBinding::state(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::State>::name(lua::Userdata::check<haylen::xr::Session>(L, 1).getState()));
    return 1;
}

int SessionBinding::runtime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getRuntime());
    return 1;
}

int SessionBinding::running(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).isRunning());
    return 1;
}

int SessionBinding::displayTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getDisplayTime());
    return 1;
}

int SessionBinding::shown(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).isShown());
    return 1;
}

// Each view is `{position, orientation, fov = {left, right, top, bottom}, width, height, scale}`, with the angles of the field of view in radians from the direction the view looks along.
int SessionBinding::views(lua_State* L) {
    const std::span<const haylen::xr::Session::View> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getViews();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Session::View& view = all[index];
        lua_createtable(L, 0, 6);
        pushPose(L, view.pose);
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, view.fov.x);
        lua_setfield(L, -2, "left");
        lua::Stack::push(L, view.fov.y);
        lua_setfield(L, -2, "right");
        lua::Stack::push(L, view.fov.z);
        lua_setfield(L, -2, "top");
        lua::Stack::push(L, view.fov.w);
        lua_setfield(L, -2, "bottom");
        lua_setfield(L, -2, "fov");
        lua::Stack::push(L, view.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, view.height);
        lua_setfield(L, -2, "height");
        lua::Stack::push(L, view.scale);
        lua_setfield(L, -2, "scale");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::frameRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getFrameRate());
    return 1;
}

int SessionBinding::frameRates(lua_State* L) {
    const std::vector<float> rates = lua::Userdata::check<haylen::xr::Session>(L, 1).getFrameRates();
    lua::Stack::push(L, rates);
    return 1;
}

// Answers `{tracked, position, orientation}` of the space in the space of the session.
int SessionBinding::locate(lua_State* L) {
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const auto target = lua::Stack::read<haylen::xr::Session::Space>(L, 2);
    pushLocation(L, session.locate(target));
    return 1;
}

// Answers `{position, orientation}` of the head in the space of the session, or nil before the first frame.
int SessionBinding::viewer(lua_State* L) {
    const std::optional<haylen::xr::Session::Pose> pose = lua::Userdata::check<haylen::xr::Session>(L, 1).getViewerPose();
    if (!pose) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    pushPose(L, *pose);
    return 1;
}

// The bounds are a list of points on the floor of the space `stage`, each its `x` and its `z`.
int SessionBinding::bounds(lua_State* L) {
    const std::span<const haylen::math::Vec2> points = lua::Userdata::check<haylen::xr::Session>(L, 1).getBounds();
    lua_createtable(L, static_cast<int>(points.size()), 0);
    for (std::size_t index = 0; index < points.size(); ++index) {
        lua::Stack::push(L, points[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::boundsDistance(lua_State* L) {
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    lua::Stack::push(L, session.getBoundsDistance(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

// Each source is `{id, device, handedness, targetRayMode, hand, profile, aim, grip}`, where `aim` and `grip` are `{tracked, position, orientation}` and a source that nobody holds has no `grip`, while its buttons, triggers, sticks and touches reach the action map through its input device.
int SessionBinding::inputSources(lua_State* L) {
    const std::span<const haylen::xr::Session::InputSource> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getInputSources();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Session::InputSource& source = all[index];
        lua_createtable(L, 0, 8);
        lua::Stack::push(L, source.state.id);
        lua_setfield(L, -2, "id");
        if (source.device != 0) {
            lua::Stack::push(L, source.device);
            lua_setfield(L, -2, "device");
        }

        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Handedness>::name(source.state.handedness));
        lua_setfield(L, -2, "handedness");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::TargetRayMode>::name(source.state.targetRayMode));
        lua_setfield(L, -2, "targetRayMode");
        lua::Stack::push(L, source.state.hand);
        lua_setfield(L, -2, "hand");
        lua::Stack::push(L, source.profile);
        lua_setfield(L, -2, "profile");
        pushLocation(L, source.state.aim);
        lua_setfield(L, -2, "aim");
        if (source.state.hasGrip) {
            pushLocation(L, source.state.grip);
            lua_setfield(L, -2, "grip");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::requestFrameRate(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).requestFrameRate(lua::Stack::read<float>(L, 2));
    return 0;
}

int SessionBinding::requestViewScale(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).requestViewScale(lua::Stack::read<float>(L, 2));
    return 0;
}

int SessionBinding::foveation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getFoveation());
    return 1;
}

int SessionBinding::setFoveation(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).setFoveation(lua::Stack::read<float>(L, 3));
    return 0;
}

// Answers `{frames, missedFrames, frameSeconds}` of the frames since the session began.
int SessionBinding::stats(lua_State* L) {
    const haylen::xr::Session::FrameStats& stats = lua::Userdata::check<haylen::xr::Session>(L, 1).getFrameStats();
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, static_cast<lua_Integer>(stats.frames));
    lua_setfield(L, -2, "frames");
    lua::Stack::push(L, static_cast<lua_Integer>(stats.missedFrames));
    lua_setfield(L, -2, "missedFrames");
    lua::Stack::push(L, stats.frameSeconds);
    lua_setfield(L, -2, "frameSeconds");
    return 1;
}

// The layer belongs to the owner of the options, or to the default owner, and ends with it.
int SessionBinding::addLayer(lua_State* L) {
    haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {LayerBinding::kShapeOptions, kOwnerOptions});
    haylen::xr::Layer::Shape shape = haylen::xr::Layer::getDefaultShape(haylen::xr::Layer::Kind::Quad, session.getSpace());
    if (fields) {
        shape = LayerBinding::readShape(*fields, session.getSpace());
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    lua::Userdata::emplace<haylen::xr::Layer>(L, session.addLayer(shape, lifetime));
    return 1;
}

int SessionBinding::layers(lua_State* L) {
    const std::span<const std::shared_ptr<haylen::xr::Layer>> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getLayers();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua::Userdata::emplace<haylen::xr::Layer>(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).close();
    return 0;
}

void SessionBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::xr::Session>(L).property("mode", &mode).property("space", &space).property("state", &state).property("runtime", &runtime).property("running", &running).property("displayTime", &displayTime).property("shown", &shown).property("views", &views).property("frameRate", &frameRate).property("frameRates", &frameRates).property("layers", &layers).property("inputSources", &inputSources).property("viewer", &viewer).property("bounds", &bounds).property("foveation", &foveation, &lua::Binding::native<&setFoveation>).function("locate", &lua::Binding::native<&locate>).function("boundsDistance", &lua::Binding::native<&boundsDistance>).function("requestFrameRate", &lua::Binding::native<&requestFrameRate>).function("requestViewScale", &lua::Binding::native<&requestViewScale>).function("stats", &lua::Binding::native<&stats>).function("addLayer", &lua::Binding::native<&addLayer>).function("close", &lua::Binding::native<&close>).meta("__eq", &lua::Userdata::equal<haylen::xr::Session>).install();
}

} // namespace haylen::lua::xr
