#include "2d/physics/Fluid2DBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <optional>
#include <span>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Owner2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "physics/SharedHelper.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Fluid2D>> {
    static constexpr const char* kName = "haylen.Fluid2D";
    using Storage = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Fluid2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

haylen::physics2d::Fluid2D& Fluid2DBinding::check(lua_State* L) {
    return Owner2DBinding<haylen::physics2d::Fluid2D>::check(L, "fluid");
}

// Creates a fluid with `world:addFluid({radius, smoothingRadius, density, friction, restitution, viscosity, iterations, gravityScale, maxLinearSpeed, maxParticles, category, mask, group})`. Its user value is the world object, which steps it.
int Fluid2DBinding::addFluid(lua_State* L) {
    const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, 1);
    haylen::physics2d::Fluid2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kFluidFields});
        fields.read("radius", options.radius);
        fields.read("smoothingRadius", options.smoothingRadius);
        fields.read("density", options.density);
        fields.read("friction", options.friction);
        fields.read("restitution", options.restitution);
        fields.read("viscosity", options.viscosity);
        fields.read("iterations", options.iterations);
        fields.read("gravityScale", options.gravityScale);
        fields.read("maxLinearSpeed", options.maxLinearSpeed);
        fields.read("maxParticles", options.maxParticles);
        options.filter = CollisionShape2DBinding::readFilter(L, 2, fields, {});
    }

    lua::Userdata::emplace<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Fluid2D>>(L, world, std::make_shared<haylen::physics2d::Fluid2D>(*world, options));
    Owner2DBinding<haylen::physics2d::Fluid2D>::keep(L);
    return 1;
}

// Adds a particle with `spawn(position[, velocity])`, which starts at rest without a velocity.
int Fluid2DBinding::spawn(lua_State* L) {
    haylen::physics2d::Fluid2D& fluid = check(L);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const auto velocity = lua::Stack::read<std::optional<haylen::math::Vec2>>(L, 3).value_or(haylen::math::Vec2{});
    lua::Stack::push(L, fluid.spawn(position, velocity));
    return 1;
}

int Fluid2DBinding::fill(lua_State* L) {
    haylen::physics2d::Fluid2D& fluid = check(L);
    const auto area = lua::Stack::read<haylen::math::Rect2D>(L, 2);
    const auto velocity = lua::Stack::read<std::optional<haylen::math::Vec2>>(L, 3).value_or(haylen::math::Vec2{});
    lua::Stack::push(L, fluid.fill(area, velocity));
    return 1;
}

int Fluid2DBinding::remove(lua_State* L) {
    const auto particle = lua::Stack::read<std::size_t>(L, 2);
    luaL_argcheck(L, particle >= 1, 2, "particles count from 1");
    check(L).remove(particle - 1);
    return 0;
}

int Fluid2DBinding::clear(lua_State* L) {
    check(L).clear();
    return 0;
}

// Reusing the buffer or the list from frame to frame keeps the bulk reads from allocating.
int Fluid2DBinding::pushPairs(lua_State* L, bool velocities) {
    const haylen::physics2d::Fluid2D& fluid = check(L);
    const std::span<const haylen::math::Vec2> values = velocities ? fluid.getVelocities() : fluid.getPositions();
    if (haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 2)) {
        const lua_Integer first = luaL_optinteger(L, 3, 1);
        const std::span<float> floats = buffer->getValues();
        luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first - 1) + values.size() * 2 <= floats.size(), 2, "the buffer needs two values for each particle");

        for (std::size_t index = 0; index < values.size(); ++index) {
            floats[static_cast<std::size_t>(first - 1) + index * 2] = values[index].x;
            floats[static_cast<std::size_t>(first - 1) + index * 2 + 1] = values[index].y;
        }

        lua_pushvalue(L, 2);
        return 1;
    }

    if (lua_isnoneornil(L, 2)) {
        lua_createtable(L, static_cast<int>(values.size() * 2), 0);
    } else {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua_pushvalue(L, 2);
    }

    for (std::size_t index = 0; index < values.size(); ++index) {
        lua_pushnumber(L, values[index].x);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index * 2 + 1));
        lua_pushnumber(L, values[index].y);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index * 2 + 2));
    }

    for (auto extra = static_cast<lua_Integer>(values.size() * 2 + 1); lua_rawgeti(L, -1, extra) != LUA_TNIL; ++extra) {
        lua_pop(L, 1);
        lua_pushnil(L);
        lua_rawseti(L, -2, extra);
    }

    lua_pop(L, 1);
    return 1;
}

int Fluid2DBinding::readPositions(lua_State* L) {
    return pushPairs(L, false);
}

int Fluid2DBinding::readVelocities(lua_State* L) {
    return pushPairs(L, true);
}

// Draws the particles as metaballs with `draw({radius, color, outlineColor, outlineWidth, threshold, layer, depth, ...})`, straight from the arrays of the fluid. The radius of the balls defaults to 0.6 smoothing radii.
int Fluid2DBinding::draw(lua_State* L) {
    const haylen::physics2d::Fluid2D& fluid = check(L);
    haylen::graphics2d::Renderer2D::MetaballStyle style;
    float ball = fluid.getOptions().smoothingRadius * kBallRadius;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kDrawFields, lua::TypeConverter2D::kDrawOrderFields});
        fields.read("radius", ball);
        fields.read("color", style.color);
        fields.read("outlineColor", style.outlineColor);
        fields.read("outlineWidth", style.outlineWidth);
        fields.read("threshold", style.threshold);
    }

    if (fluid.getCount() > 0) {
        lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawMetaballs(fluid.getPositions(), ball, style, lua::TypeConverter2D::readDrawOrder(L, 2, {kDrawFields}));
    }

    return 0;
}

int Fluid2DBinding::count(lua_State* L) {
    lua::Stack::push(L, check(L).getCount());
    return 1;
}

int Fluid2DBinding::radius(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().radius);
    return 1;
}

int Fluid2DBinding::stepMilliseconds(lua_State* L) {
    lua::Stack::push(L, check(L).getStepMilliseconds());
    return 1;
}

void Fluid2DBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::Fluid2D>>(L).function("destroy", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Fluid2D>::destroy>).property("valid", &lua::Binding::native<&Owner2DBinding<haylen::physics2d::Fluid2D>::isValid>).function("spawn", &lua::Binding::native<&spawn>).function("fill", &lua::Binding::native<&fill>).function("remove", &lua::Binding::native<&remove>).function("clear", &lua::Binding::native<&clear>).function("readPositions", &lua::Binding::native<&readPositions>).function("readVelocities", &lua::Binding::native<&readVelocities>).function("draw", &lua::Binding::native<&draw>).property("count", &lua::Binding::native<&count>).property("radius", &lua::Binding::native<&radius>).property("stepMilliseconds", &lua::Binding::native<&stepMilliseconds>).install();
}

} // namespace haylen::lua::physics2d
