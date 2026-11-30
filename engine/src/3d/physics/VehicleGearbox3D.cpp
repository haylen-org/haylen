#include "haylen/3d/physics/VehicleGearbox3D.hpp"

#include <algorithm>

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, VehicleGearbox3D::Mode>, 2> VehicleGearbox3D::kModeNames{{{"automatic", Mode::Automatic}, {"manual", Mode::Manual}}};

std::optional<VehicleGearbox3D::Mode> VehicleGearbox3D::modeFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kModeNames, name, &std::pair<std::string_view, Mode>::first);
    return found != kModeNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view VehicleGearbox3D::modeName(Mode value) noexcept {
    return std::ranges::find(kModeNames, value, &std::pair<std::string_view, Mode>::second)->first;
}

} // namespace haylen::physics3d
