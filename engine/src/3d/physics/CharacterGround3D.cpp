#include "haylen/3d/physics/CharacterGround3D.hpp"

#include <algorithm>

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, CharacterGround3D::State>, 4> CharacterGround3D::kStateNames{{{"onGround", State::OnGround}, {"onSteepGround", State::OnSteepGround}, {"notSupported", State::NotSupported}, {"inAir", State::InAir}}};

std::optional<CharacterGround3D::State> CharacterGround3D::stateFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kStateNames, name, &std::pair<std::string_view, State>::first);
    return found != kStateNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view CharacterGround3D::stateName(State value) noexcept {
    return std::ranges::find(kStateNames, value, &std::pair<std::string_view, State>::second)->first;
}

CharacterGround3D CharacterGround3D::resolve(World& world, const Found& found) {
    CharacterGround3D ground{.state = found.state, .position = found.position, .normal = found.normal, .velocity = found.velocity, .body = std::nullopt};
    if (found.body) {
        const Body standingOn{&world, world.getKey(), *found.body};
        if (standingOn.isValid()) {
            ground.body = standingOn;
        }
    }

    return ground;
}

} // namespace haylen::physics3d
