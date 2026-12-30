#include "2d/graphics/Camera2DBinding.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray2D.hpp"

namespace haylen::lua::graphics2d {

haylen::math::Rect2D Camera2DBinding::getScreen(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect();
}

haylen::math::Vec2 Camera2DBinding::readPoint(lua_State* L, int index) {
    return {lua::Stack::read<float>(L, index), lua::Stack::read<float>(L, index + 1)};
}

int Camera2DBinding::pushPoint(lua_State* L, haylen::math::Vec2 point) {
    lua::Stack::push(L, point.x);
    lua::Stack::push(L, point.y);
    return 2;
}

float Camera2DBinding::readSeconds(lua_State* L, int index) {
    const auto seconds = lua::Stack::read<float>(L, index);
    if (!(seconds >= 0.0F && std::isfinite(seconds))) {
        throw std::invalid_argument("A camera moves forward by a number of seconds that is finite and not negative.");
    }

    return seconds;
}

void Camera2DBinding::readZoomLimits(const lua::Options& fields, haylen::graphics2d::Camera2D& camera) {
    float smallest = camera.getMinZoom();
    float largest = camera.getMaxZoom();
    fields.read("minZoom", smallest);
    fields.read("maxZoom", largest);
    if (largest < camera.getMinZoom()) {
        camera.setMinZoom(smallest);
        camera.setMaxZoom(largest);
        return;
    }

    camera.setMaxZoom(largest);
    camera.setMinZoom(smallest);
}

int Camera2DBinding::create(lua_State* L) {
    lua_settop(L, 1);
    haylen::graphics2d::Camera2D& camera = lua::Userdata::emplace<haylen::graphics2d::Camera2D>(L);
    if (lua_isnil(L, 1)) {
        return 1;
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    readZoomLimits(lua::Options(L, 1, {kZoomLimits, kFields}), camera);
    for (const std::string_view field : kFields) {
        lua_getfield(L, 1, field.data());
        if (lua_isnil(L, -1)) {
            lua_pop(L, 1);
            continue;
        }

        lua_setfield(L, 2, field.data());
    }

    return 1;
}

int Camera2DBinding::update(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).update(readSeconds(L, 2));
    return 0;
}

int Camera2DBinding::clampToLimits(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).clampToLimits(getScreen(L));
    return 0;
}

int Camera2DBinding::resetSmoothing(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).resetSmoothing();
    return 0;
}

int Camera2DBinding::snapTo(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).snapTo(readPoint(L, 2), getScreen(L));
    return 0;
}

int Camera2DBinding::zoomAt(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).zoomAt(lua::Stack::read<float>(L, 2), readPoint(L, 3), getScreen(L));
    return 0;
}

int Camera2DBinding::flash(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).flash(lua::Stack::read<haylen::math::Color>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

// Shakes along a direction with `shake(amount, dx, dy)`.
int Camera2DBinding::shake(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).shake(lua::Stack::read<float>(L, 2), readPoint(L, 3));
    return 0;
}

int Camera2DBinding::visibleBounds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).visibleBounds(getScreen(L)));
    return 1;
}

int Camera2DBinding::viewTransform(lua_State* L) {
    const haylen::graphics2d::Camera2D& camera = lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1);
    lua::Stack::push(L, camera.viewTransform(camera.getViewRect(getScreen(L)).getSize()));
    return 1;
}

int Camera2DBinding::viewSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).getViewRect(getScreen(L)).getSize());
    return 1;
}

int Camera2DBinding::worldToScreen(lua_State* L) {
    return pushPoint(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).worldToScreen(readPoint(L, 2), getScreen(L)));
}

int Camera2DBinding::screenToWorld(lua_State* L) {
    return pushPoint(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).screenToWorld(readPoint(L, 2), getScreen(L)));
}

// Returns the world ray from the center of the view to the point under a screen point with `screenRay(x, y)`, as a `Ray2D`.
int Camera2DBinding::screenRay(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).screenRay(readPoint(L, 2), getScreen(L)));
    return 1;
}

int Camera2DBinding::debugDraw(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).debugDraw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), getScreen(L), lua::TypeConverter2D::readDrawOrder(L, 2));
    return 0;
}

int Camera2DBinding::getX(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).position.x);
    return 1;
}

int Camera2DBinding::setX(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).position.x = lua::Stack::read<float>(L, 3);
    return 0;
}

int Camera2DBinding::getY(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).position.y);
    return 1;
}

int Camera2DBinding::setY(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 1).position.y = lua::Stack::read<float>(L, 3);
    return 0;
}

void Camera2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::Camera2D>(L).field<&haylen::graphics2d::Camera2D::position>("position").property("x", &lua::Binding::native<&getX>, &lua::Binding::native<&setX>).property("y", &lua::Binding::native<&getY>, &lua::Binding::native<&setY>).field<&haylen::graphics2d::Camera2D::offset>("offset").field<&haylen::graphics2d::Camera2D::anchor>("anchor").accessor<&haylen::graphics2d::Camera2D::getZoom, &haylen::graphics2d::Camera2D::setZoom>("zoom").accessor<&haylen::graphics2d::Camera2D::getMinZoom, &haylen::graphics2d::Camera2D::setMinZoom>("minZoom").accessor<&haylen::graphics2d::Camera2D::getMaxZoom, &haylen::graphics2d::Camera2D::setMaxZoom>("maxZoom").field<&haylen::graphics2d::Camera2D::rotation>("rotation").field<&haylen::graphics2d::Camera2D::rotationMode>("rotationMode").field<&haylen::graphics2d::Camera2D::viewport>("viewport").field<&haylen::graphics2d::Camera2D::limits>("limits").field<&haylen::graphics2d::Camera2D::rotationSmoothingSpeed>("rotationSmoothingSpeed").field<&haylen::graphics2d::Camera2D::maxShakeOffset>("maxShakeOffset").field<&haylen::graphics2d::Camera2D::maxShakeAngle>("maxShakeAngle").field<&haylen::graphics2d::Camera2D::shakeFrequency>("shakeFrequency").field<&haylen::graphics2d::Camera2D::traumaDecay>("traumaDecay").accessor<&haylen::graphics2d::Camera2D::getTrauma, &haylen::graphics2d::Camera2D::setTrauma>("trauma").field<&haylen::graphics2d::Camera2D::pixelSnap>("pixelSnap").property("viewSize", &lua::Binding::native<&viewSize>).function("update", &lua::Binding::native<&update>).function("clampToLimits", &lua::Binding::native<&clampToLimits>).function("resetSmoothing", &lua::Binding::native<&resetSmoothing>).function("snapTo", &lua::Binding::native<&snapTo>).function("zoomAt", &lua::Binding::native<&zoomAt>).method<&haylen::graphics2d::Camera2D::addTrauma>("addTrauma").function("shake", &lua::Binding::native<&shake>).function("flash", &lua::Binding::native<&flash>).method<&haylen::graphics2d::Camera2D::getFlashColor>("flashColor").method<&haylen::graphics2d::Camera2D::getShakeOffset>("shakeOffset").method<&haylen::graphics2d::Camera2D::getRenderPosition>("renderPosition").method<&haylen::graphics2d::Camera2D::getRenderRotation>("renderRotation").method<&haylen::graphics2d::Camera2D::getAudioListener>("audioListener").function("viewTransform", &lua::Binding::native<&viewTransform>).function("visibleBounds", &lua::Binding::native<&visibleBounds>).function("worldToScreen", &lua::Binding::native<&worldToScreen>).function("screenToWorld", &lua::Binding::native<&screenToWorld>).function("screenRay", &lua::Binding::native<&screenRay>).function("debugDraw", &lua::Binding::native<&debugDraw>).install();
}

} // namespace haylen::lua::graphics2d
