#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Where a 2D character stands: the state, the point it touches, the normal of the ground, which faces the character, the velocity of the ground at that point, and the body it stands on, or nothing.
struct CharacterGround2D {
    // A character stands on ground it can climb, leans on ground steeper than its slope, or touches nothing under its feet.
    enum class State : std::uint8_t {
        OnGround,
        OnSteepGround,
        InAir,
    };

    State state = State::InAir;
    math::Vec2 position{};
    math::Vec2 normal{0.0F, -1.0F};
    math::Vec2 velocity{};
    std::optional<Body2D> body{};
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::CharacterGround2D::State> : EnumTable<haylen::physics2d::CharacterGround2D::State> {
    static constexpr std::array<Entry, 3> kNames{{{"onGround", Value::OnGround}, {"onSteepGround", Value::OnSteepGround}, {"inAir", Value::InAir}}};
};

} // namespace haylen::core
