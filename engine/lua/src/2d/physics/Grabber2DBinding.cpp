#include "2d/physics/Grabber2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "haylen/2d/physics/Grabber2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Grabber2D>> {
    static constexpr const char* kName = "haylen.Grabber2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Grabber2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Grabber2D& Grabber2DBinding::check(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::Grabber2D>::check(L, "grabber");
}

// Creates a grabber with `world:addGrabber({pickRadius, strength, hertz, dampingRatio, mask})`. Its user value is the world object.
int Grabber2DBinding::addGrabber(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    haylen::physics2d::Grabber2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kGrabberFields});
        fields.read("pickRadius", options.pickRadius);
        fields.read("strength", options.strength);
        fields.read("hertz", options.hertz);
        fields.read("dampingRatio", options.dampingRatio);
        if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
            options.mask = CollisionShape2DBinding::readCategories(L, -1, "a grabber", "mask");
        }

        lua_pop(L, 1);
    }

    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Grabber2D>>(L, world, std::make_shared<haylen::physics2d::Grabber2D>(*world, options));
    Owner2DBinding<haylen::physics2d::Grabber2D>::keep(L);
    return 1;
}

// Takes the body nearest to a world point with `grab(point)` and returns it, or `nil` when nothing is within the pick radius.
int Grabber2DBinding::grab(lua_State* L) {
    const std::optional<haylen::physics2d::Body2D> body = check(L).grab(lua::Stack::read<haylen::math::Vec2>(L, 2));
    if (!body) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, *body);
    return 1;
}

int Grabber2DBinding::moveTo(lua_State* L) {
    check(L).moveTo(lua::Stack::read<haylen::math::Vec2>(L, 2));
    return 0;
}

int Grabber2DBinding::release(lua_State* L) {
    check(L).release();
    return 0;
}

int Grabber2DBinding::isHolding(lua_State* L) {
    lua::Stack::push(L, check(L).isHolding());
    return 1;
}

int Grabber2DBinding::getBody(lua_State* L) {
    const std::optional<haylen::physics2d::Body2D> body = check(L).getBody();
    if (!body) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics2DBinding::push(L, -1, *body);
    return 1;
}

int Grabber2DBinding::getTarget(lua_State* L) {
    lua::Stack::push(L, check(L).getTarget());
    return 1;
}

int Grabber2DBinding::getHandle(lua_State* L) {
    lua::Stack::push(L, check(L).getHandle());
    return 1;
}

int Grabber2DBinding::getForce(lua_State* L) {
    lua::Stack::push(L, check(L).getForce());
    return 1;
}

int Grabber2DBinding::getPickRadius(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().pickRadius);
    return 1;
}

int Grabber2DBinding::setPickRadius(lua_State* L) {
    check(L).setPickRadius(lua::Stack::read<float>(L, 3));
    return 0;
}

int Grabber2DBinding::getStrength(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().strength);
    return 1;
}

int Grabber2DBinding::setStrength(lua_State* L) {
    check(L).setStrength(lua::Stack::read<float>(L, 3));
    return 0;
}

int Grabber2DBinding::getHertz(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().hertz);
    return 1;
}

int Grabber2DBinding::setHertz(lua_State* L) {
    check(L).setHertz(lua::Stack::read<float>(L, 3));
    return 0;
}

int Grabber2DBinding::getDampingRatio(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().dampingRatio);
    return 1;
}

int Grabber2DBinding::setDampingRatio(lua_State* L) {
    check(L).setDampingRatio(lua::Stack::read<float>(L, 3));
    return 0;
}

void Grabber2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Grabber2D>>(L).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Grabber2D>::destroy>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Grabber2D>::isValid>).function("grab", &lua::Binding::native<&grab>).function("moveTo", &lua::Binding::native<&moveTo>).function("release", &lua::Binding::native<&release>).property("holding", &lua::Binding::native<&isHolding>).property("body", &lua::Binding::native<&getBody>).property("target", &lua::Binding::native<&getTarget>).property("handle", &lua::Binding::native<&getHandle>).property("force", &lua::Binding::native<&getForce>).property("pickRadius", &lua::Binding::native<&getPickRadius>, &lua::Binding::native<&setPickRadius>).property("strength", &lua::Binding::native<&getStrength>, &lua::Binding::native<&setStrength>).property("hertz", &lua::Binding::native<&getHertz>, &lua::Binding::native<&setHertz>).property("dampingRatio", &lua::Binding::native<&getDampingRatio>, &lua::Binding::native<&setDampingRatio>).install();
}

} // namespace haylen::lua::physics2d
