#include "math/SpringBinding.hpp"

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Spring.hpp"

namespace haylen::lua {

template <> struct Type<haylen::math::Spring> {
    static constexpr const char* kName = "haylen.Spring";
    using Storage = haylen::math::Spring;
};

} // namespace haylen::lua

namespace haylen::lua::math {

// Creates a spring with `newSpring(value, smoothTime)`, both optional.
int SpringBinding::newSpring(lua_State* L) {
    lua::Userdata::emplace<haylen::math::Spring>(L, lua::Converter<float>::readOr(L, 1, 0.0), lua::Converter<float>::readOr(L, 2, 0.2));
    return 1;
}

int SpringBinding::update(lua_State* L) {
    haylen::math::Spring& spring = lua::Userdata::check<haylen::math::Spring>(L, 1);
    lua::Stack::push(L, spring.update(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

// Returns the next value and velocity with `smoothDamp(current, target, velocity, smoothTime, dt)`, for numbers or vectors.
int SpringBinding::smoothDamp(lua_State* L) {
    const auto smoothTime = lua::Stack::read<float>(L, 4);
    const auto deltaSeconds = lua::Stack::read<float>(L, 5);
    if (lua_type(L, 1) == LUA_TNUMBER) {
        auto velocity = lua::Stack::read<float>(L, 3);
        lua::Stack::push(L, haylen::math::Spring::smoothDamp(lua::Stack::read<float>(L, 1), lua::Stack::read<float>(L, 2), velocity, smoothTime, deltaSeconds));
        lua::Stack::push(L, velocity);
        return 2;
    }

    auto velocity = lua::Stack::read<haylen::math::Vec2>(L, 3);
    lua::Stack::push(L, haylen::math::Spring::smoothDamp(lua::Stack::read<haylen::math::Vec2>(L, 1), lua::Stack::read<haylen::math::Vec2>(L, 2), velocity, smoothTime, deltaSeconds));
    lua::Stack::push(L, velocity);
    return 2;
}

void SpringBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::math::Spring>(L).function("update", &lua::Binding::native<&update>).accessor<&haylen::math::Spring::getValue, &haylen::math::Spring::setValue>("value").accessor<&haylen::math::Spring::getVelocity, &haylen::math::Spring::setVelocity>("velocity").accessor<&haylen::math::Spring::getSmoothTime, &haylen::math::Spring::setSmoothTime>("smoothTime").install();
}

void SpringBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newSpring>);
    lua_setfield(L, -2, "newSpring");
    lua_pushcfunction(L, &lua::Binding::native<&smoothDamp>);
    lua_setfield(L, -2, "smoothDamp");
}

} // namespace haylen::lua::math
