#pragma once

#include <lua.hpp>

#include "haylen/audio/Emitter.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::audio {

// A position or a size of a sound with the space that its type tells: a value of two numbers lies on the plane of a 2D scene and a value of three in the world of a 3D scene.
struct AudioPlace {
    haylen::math::Vec3 value{};
    haylen::audio::Emitter::Space space = haylen::audio::Emitter::Space::World;
};

} // namespace haylen::lua::audio

namespace haylen::lua {

template <> struct Converter<audio::AudioPlace> {
    static void push(lua_State* L, const audio::AudioPlace& place) {
        if (place.space == haylen::audio::Emitter::Space::Plane) {
            Stack::push(L, haylen::math::Vec2{place.value.x, place.value.y});
            return;
        }

        Stack::push(L, place.value);
    }

    static audio::AudioPlace read(lua_State* L, int index) {
        if (Stack::is<haylen::math::Vec2>(L, index)) {
            const haylen::math::Vec2 point = Stack::read<haylen::math::Vec2>(L, index);
            return {.value = {point.x, point.y, 0.0F}, .space = haylen::audio::Emitter::Space::Plane};
        }

        if (!Stack::is<haylen::math::Vec3>(L, index)) {
            ValueCheck::failType(L, index, "Vec2 in a 2D scene or Vec3 in a 3D scene");
        }

        return {.value = Stack::read<haylen::math::Vec3>(L, index), .space = haylen::audio::Emitter::Space::World};
    }

    static bool is(lua_State* L, int index) {
        return Stack::is<haylen::math::Vec2>(L, index) || Stack::is<haylen::math::Vec3>(L, index);
    }
};

} // namespace haylen::lua
