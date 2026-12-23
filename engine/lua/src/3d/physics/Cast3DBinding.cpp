#include "3d/physics/Cast3DBinding.hpp"

#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/World3DQueryBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Body;

template <typename Cast> Cast& Cast3DBinding::check(lua_State* L) {
    Cast& scripted = lua::Userdata::check<Cast>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the cast was destroyed.");
    }

    return scripted;
}

std::optional<Body> Cast3DBinding::readBody(lua_State* L, int index) {
    std::optional<Body> body;
    if (lua_getfield(L, index, "body") != LUA_TNIL) {
        body = lua::Userdata::check<ScriptedBody3D>(L, -1).body;
    }

    lua_pop(L, 1);
    return body;
}

// Makes a ray that its world casts after every step with `world:addRaycast({body, origin, direction, length, mask, sensors, ignore, enabled})`. Its user value is the world object.
int Cast3DBinding::addRaycast(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    haylen::physics3d::Raycast3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kRayFields, World3DQueryBinding::kFilterFields});
        options.body = readBody(L, 2);
        fields.read("origin", options.origin);
        fields.read("direction", options.direction);
        fields.read("length", options.length);
        fields.read("enabled", options.enabled);
        World3DQueryBinding::Filter filter;
        World3DQueryBinding::readFilterFields(L, 2, fields, filter);
        options.mask = filter.mask;
        options.sensors = filter.sensors;
        options.ignore = std::move(filter.ignore);
    }

    const std::optional<std::uint64_t> body = options.body ? std::optional<std::uint64_t>(options.body->getId()) : std::nullopt;
    lua::Userdata::emplace<Raycast3D>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1, body);
    return 1;
}

// Makes a shape that its world casts after every step with `world:addShapeCast({shape, body, position, rotation, motion, mask, sensors, ignore, enabled})`. Its user value is the world object.
int Cast3DBinding::addShapeCast(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kShapeFields, World3DQueryBinding::kFilterFields});
    haylen::physics3d::ShapeCast3D::Options options;
    if (lua_getfield(L, 2, "shape") == LUA_TNIL) {
        throw std::runtime_error("A shape cast needs the option \"shape\", such as \"physics3d.newSphere(0.3)\".");
    }

    options.shape = CollisionShape3DBinding::check(L, -1);
    lua_pop(L, 1);
    options.body = readBody(L, 2);
    fields.read("position", options.position);
    fields.read("rotation", options.rotation);
    fields.read("motion", options.motion);
    fields.read("enabled", options.enabled);
    World3DQueryBinding::Filter filter;
    World3DQueryBinding::readFilterFields(L, 2, fields, filter);
    options.mask = filter.mask;
    options.sensors = filter.sensors;
    options.ignore = std::move(filter.ignore);
    const std::optional<std::uint64_t> body = options.body ? std::optional<std::uint64_t>(options.body->getId()) : std::nullopt;
    lua::Userdata::emplace<ShapeCast3D>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1, body);
    return 1;
}

template <typename Cast, auto Field> int Cast3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check<Cast>(L).helper.getOptions().*Field);
    return 1;
}

template <typename Cast, auto Setter, typename Value> int Cast3DBinding::setOption(lua_State* L) {
    (check<Cast>(L).helper.*Setter)(lua::Stack::read<Value>(L, 3));
    return 0;
}

template <typename Cast> int Cast3DBinding::getHit(lua_State* L) {
    const Cast& scripted = check<Cast>(L);
    lua_getiuservalue(L, 1, 1);
    World3DQueryBinding::pushHit(L, -1, scripted.helper.getHit());
    return 1;
}

// Casts again at once with `update()`, as the step does.
template <typename Cast> int Cast3DBinding::update(lua_State* L) {
    check<Cast>(L).helper.update();
    return 0;
}

template <typename Cast> int Cast3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<Cast>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

template <typename Cast> int Cast3DBinding::isValid(lua_State* L) {
    const Cast& scripted = lua::Userdata::check<Cast>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

template <typename Cast> int Cast3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check<Cast>(L).helper.getOptions().mask));
    return 1;
}

template <typename Cast> int Cast3DBinding::setMask(lua_State* L) {
    check<Cast>(L).helper.setMask(BodyBinding::readCategories(L, 3, "a 3D physics query", "mask"));
    return 0;
}

template <typename Cast> int Cast3DBinding::getIgnore(lua_State* L) {
    const std::vector<Body>& ignore = check<Cast>(L).helper.getOptions().ignore;
    lua_getiuservalue(L, 1, 1);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(ignore.size()), 0);
    for (std::size_t index = 0; index < ignore.size(); ++index) {
        Physics3DBinding::pushBody(L, world, ignore[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Takes one body or a list of bodies, as the option `ignore` does.
template <typename Cast> int Cast3DBinding::setIgnore(lua_State* L) {
    Cast& scripted = check<Cast>(L);
    lua_createtable(L, 0, 1);
    lua_pushvalue(L, 3);
    lua_setfield(L, -2, "ignore");
    World3DQueryBinding::Filter filter;
    World3DQueryBinding::readFilterFields(L, lua_gettop(L), lua::Options::unchecked(L, -1), filter);
    scripted.helper.setIgnore(std::move(filter.ignore));
    return 0;
}

// Returns the ray in the world as it stands now, a `Ray3D`.
int Cast3DBinding::getRay(lua_State* L) {
    lua::Stack::push(L, check<Raycast3D>(L).helper.getRay());
    return 1;
}

int Cast3DBinding::getShape(lua_State* L) {
    CollisionShape3DBinding::push(L, check<ShapeCast3D>(L).helper.getOptions().shape);
    return 1;
}

int Cast3DBinding::setShape(lua_State* L) {
    check<ShapeCast3D>(L).helper.setShape(CollisionShape3DBinding::check(L, 3));
    return 0;
}

void Cast3DBinding::install(lua_State* L) {
    using Ray = haylen::physics3d::Raycast3D;
    using CollisionShape3D = haylen::physics3d::ShapeCast3D;
    lua::ClassBuilder<Raycast3D>(L).property("hit", &lua::Binding::native<&getHit<Raycast3D>>).property("valid", &lua::Binding::native<&isValid<Raycast3D>>).property("ray", &lua::Binding::native<&getRay>).property("enabled", &lua::Binding::native<&getOption<Raycast3D, &Ray::Options::enabled>>, &lua::Binding::native<&setOption<Raycast3D, &Ray::setEnabled, bool>>).property("origin", &lua::Binding::native<&getOption<Raycast3D, &Ray::Options::origin>>, &lua::Binding::native<&setOption<Raycast3D, &Ray::setOrigin, haylen::math::Vec3>>).property("direction", &lua::Binding::native<&getOption<Raycast3D, &Ray::Options::direction>>, &lua::Binding::native<&setOption<Raycast3D, &Ray::setDirection, haylen::math::Vec3>>).property("length", &lua::Binding::native<&getOption<Raycast3D, &Ray::Options::length>>, &lua::Binding::native<&setOption<Raycast3D, &Ray::setLength, float>>).property("sensors", &lua::Binding::native<&getOption<Raycast3D, &Ray::Options::sensors>>, &lua::Binding::native<&setOption<Raycast3D, &Ray::setSensors, bool>>).property("mask", &lua::Binding::native<&getMask<Raycast3D>>, &lua::Binding::native<&setMask<Raycast3D>>).property("ignore", &lua::Binding::native<&getIgnore<Raycast3D>>, &lua::Binding::native<&setIgnore<Raycast3D>>).function("update", &lua::Binding::native<&update<Raycast3D>>).function("destroy", &lua::Binding::native<&destroy<Raycast3D>>).install();
    lua::ClassBuilder<ShapeCast3D>(L).property("hit", &lua::Binding::native<&getHit<ShapeCast3D>>).property("valid", &lua::Binding::native<&isValid<ShapeCast3D>>).property("shape", &lua::Binding::native<&getShape>, &lua::Binding::native<&setShape>).property("enabled", &lua::Binding::native<&getOption<ShapeCast3D, &CollisionShape3D::Options::enabled>>, &lua::Binding::native<&setOption<ShapeCast3D, &CollisionShape3D::setEnabled, bool>>).property("position", &lua::Binding::native<&getOption<ShapeCast3D, &CollisionShape3D::Options::position>>, &lua::Binding::native<&setOption<ShapeCast3D, &CollisionShape3D::setPosition, haylen::math::Vec3>>).property("rotation", &lua::Binding::native<&getOption<ShapeCast3D, &CollisionShape3D::Options::rotation>>, &lua::Binding::native<&setOption<ShapeCast3D, &CollisionShape3D::setRotation, haylen::math::Quat>>).property("motion", &lua::Binding::native<&getOption<ShapeCast3D, &CollisionShape3D::Options::motion>>, &lua::Binding::native<&setOption<ShapeCast3D, &CollisionShape3D::setMotion, haylen::math::Vec3>>).property("sensors", &lua::Binding::native<&getOption<ShapeCast3D, &CollisionShape3D::Options::sensors>>, &lua::Binding::native<&setOption<ShapeCast3D, &CollisionShape3D::setSensors, bool>>).property("mask", &lua::Binding::native<&getMask<ShapeCast3D>>, &lua::Binding::native<&setMask<ShapeCast3D>>).property("ignore", &lua::Binding::native<&getIgnore<ShapeCast3D>>, &lua::Binding::native<&setIgnore<ShapeCast3D>>).function("update", &lua::Binding::native<&update<ShapeCast3D>>).function("destroy", &lua::Binding::native<&destroy<ShapeCast3D>>).install();
}

} // namespace haylen::lua::physics3d
