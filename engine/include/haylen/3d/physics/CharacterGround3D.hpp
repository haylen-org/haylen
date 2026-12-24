#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// Where a 3D character stands: the state, the point it touches, the normal of the ground, which faces the character, the velocity of the ground at that point, and the body it stands on, or nothing. The virtual and the rigid characters report their ground alike.
struct CharacterGround3D {
    // A character stands on ground it can climb, leans on ground steeper than its slope, touches something that does not hold it, or touches nothing.
    enum class State : std::uint8_t {
        OnGround,
        OnSteepGround,
        NotSupported,
        InAir,
    };

    // The ground as a backend finds it, with the id of the body of the simulation.
    struct Found {
        State state = State::InAir;
        math::Vec3 position{};
        math::Vec3 normal{};
        math::Vec3 velocity{};
        std::optional<std::uint64_t> body{};
    };

    State state = State::InAir;
    math::Vec3 position{};
    math::Vec3 normal{};
    math::Vec3 velocity{};
    std::optional<Body3D> body{};

    // The ground that a backend found, with the body of the world under it, or no body when it is gone.
    [[nodiscard]] static CharacterGround3D resolve(PhysicsWorld3D& world, const Found& found);
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::CharacterGround3D::State> : EnumTable<haylen::physics3d::CharacterGround3D::State> {
    static constexpr std::array<Entry, 4> kNames{{{"onGround", Value::OnGround}, {"onSteepGround", Value::OnSteepGround}, {"notSupported", Value::NotSupported}, {"inAir", Value::InAir}}};
};

} // namespace haylen::core
