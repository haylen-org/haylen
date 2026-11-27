#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/3d/physics/Body.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class World;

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
        std::optional<std::uint32_t> body{};
    };

    State state = State::InAir;
    math::Vec3 position{};
    math::Vec3 normal{};
    math::Vec3 velocity{};
    std::optional<Body> body{};

    [[nodiscard]] static std::optional<State> stateFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view stateName(State value) noexcept;

    // The ground that a backend found, with the body of the world under it, or no body when it is gone.
    [[nodiscard]] static CharacterGround3D resolve(World& world, const Found& found);

  private:
    static const std::array<std::pair<std::string_view, State>, 4> kStateNames;
};

} // namespace haylen::physics3d
