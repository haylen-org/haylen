#include "2d/physics/Character2DBinding.hpp"

#include <lua.hpp>

#include <optional>

#include "2d/physics/BodyBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/ScriptedOwner.hpp"
#include "2d/physics/ShapeBinding.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics2d::ScriptedOwner<haylen::physics2d::Character2D>> {
    static constexpr const char* kName = "haylen.Character2D";
    using Storage = lua::physics2d::ScriptedOwner<haylen::physics2d::Character2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Character2D& Character2DBinding::check(lua_State* L) {
    haylen::physics2d::Character2D& mover = lua::Userdata::check<ScriptedOwner<haylen::physics2d::Character2D>>(L, 1).object;
    if (!mover.isValid()) {
        luaL_error(L, "The mover was destroyed.");
    }

    return mover;
}

// Creates a mover with `newMover(world, {x, y, radius, height, maxSlope, stepHeight, snapDistance, pushForce, category, mask, group})`. Its user value is the world object.
int Character2DBinding::newMover(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::World2D>& world = lua::Userdata::checkShared<haylen::physics2d::World2D>(L, 1);
    haylen::physics2d::Character2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kMoverFields});
        lua::Table::readField(L, 2, "x", options.position.x);
        lua::Table::readField(L, 2, "y", options.position.y);
        lua::Table::readField(L, 2, "radius", options.radius);
        lua::Table::readField(L, 2, "height", options.height);
        lua::Table::readField(L, 2, "maxSlope", options.maxSlope);
        lua::Table::readField(L, 2, "stepHeight", options.stepHeight);
        lua::Table::readField(L, 2, "snapDistance", options.snapDistance);
        lua::Table::readField(L, 2, "pushForce", options.pushForce);
        options.filter = ShapeBinding::readFilter(L, 2, {});
    }

    lua::Userdata::emplace<ScriptedOwner<haylen::physics2d::Character2D>>(L, world, options);
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

int Character2DBinding::move(lua_State* L) {
    lua::Stack::push(L, check(L).move({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}));
    return 1;
}

int Character2DBinding::clip(lua_State* L) {
    lua::Stack::push(L, check(L).clip({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)}));
    return 1;
}

// Lets the mover pass one-way platforms with `dropThrough([seconds])`, for 0.2 seconds by default.
int Character2DBinding::dropThrough(lua_State* L) {
    check(L).dropThrough(lua::Converter<float>::readOr(L, 2, BodyBinding::kDropSeconds));
    return 0;
}

int Character2DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedOwner<haylen::physics2d::Character2D>>(L, 1).object.destroy();
    return 0;
}

int Character2DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition());
    return 1;
}

int Character2DBinding::setPosition(lua_State* L) {
    check(L).setPosition(lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

int Character2DBinding::getX(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().x);
    return 1;
}

int Character2DBinding::getY(lua_State* L) {
    lua::Stack::push(L, check(L).getPosition().y);
    return 1;
}

int Character2DBinding::isGrounded(lua_State* L) {
    lua::Stack::push(L, check(L).isGrounded());
    return 1;
}

int Character2DBinding::getGroundNormal(lua_State* L) {
    lua::Stack::push(L, check(L).getGroundNormal());
    return 1;
}

int Character2DBinding::getGroundBody(lua_State* L) {
    const std::optional<haylen::physics2d::Body2D> ground = check(L).getGroundBody();
    if (!ground) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, *ground);
    return 1;
}

int Character2DBinding::getGroundVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getGroundVelocity());
    return 1;
}

int Character2DBinding::isOnWall(lua_State* L) {
    lua::Stack::push(L, check(L).isOnWall());
    return 1;
}

int Character2DBinding::isOnCeiling(lua_State* L) {
    lua::Stack::push(L, check(L).isOnCeiling());
    return 1;
}

int Character2DBinding::getBody(lua_State* L) {
    const haylen::physics2d::Body2D body = check(L).getBody();
    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, body);
    return 1;
}

int Character2DBinding::getRadius(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().radius);
    return 1;
}

int Character2DBinding::getHeight(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().height);
    return 1;
}

int Character2DBinding::getMaxSlope(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().maxSlope);
    return 1;
}

int Character2DBinding::setMaxSlope(lua_State* L) {
    check(L).setMaxSlope(lua::Stack::read<float>(L, 3));
    return 0;
}

int Character2DBinding::getStepHeight(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().stepHeight);
    return 1;
}

int Character2DBinding::getSnapDistance(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().snapDistance);
    return 1;
}

int Character2DBinding::setSnapDistance(lua_State* L) {
    check(L).setSnapDistance(lua::Stack::read<float>(L, 3));
    return 0;
}

int Character2DBinding::isValid(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<ScriptedOwner<haylen::physics2d::Character2D>>(L, 1).object.isValid());
    return 1;
}

void Character2DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedOwner<haylen::physics2d::Character2D>>(L).function("move", &lua::Binding::native<&move>).function("clip", &lua::Binding::native<&clip>).function("dropThrough", &lua::Binding::native<&dropThrough>).function("destroy", &lua::Binding::native<&destroy>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("x", &lua::Binding::native<&getX>).property("y", &lua::Binding::native<&getY>).property("grounded", &lua::Binding::native<&isGrounded>).property("groundNormal", &lua::Binding::native<&getGroundNormal>).property("groundBody", &lua::Binding::native<&getGroundBody>).property("groundVelocity", &lua::Binding::native<&getGroundVelocity>).property("onWall", &lua::Binding::native<&isOnWall>).property("onCeiling", &lua::Binding::native<&isOnCeiling>).property("body", &lua::Binding::native<&getBody>).property("radius", &lua::Binding::native<&getRadius>).property("height", &lua::Binding::native<&getHeight>).property("maxSlope", &lua::Binding::native<&getMaxSlope>, &lua::Binding::native<&setMaxSlope>).property("stepHeight", &lua::Binding::native<&getStepHeight>).property("snapDistance", &lua::Binding::native<&getSnapDistance>, &lua::Binding::native<&setSnapDistance>).property("valid", &lua::Binding::native<&isValid>).install();
}

void Character2DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newMover>);
    lua_setfield(L, -2, "newMover");
}

} // namespace haylen::lua::physics2d
