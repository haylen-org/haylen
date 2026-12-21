#include "haylen/nodes/ComponentType.hpp"

#include <algorithm>

namespace haylen::nodes {

void ComponentType::finishPhase(Phase, float) const {}

bool ComponentType::runsIn(Phase phase) const noexcept {
    const std::span<const Phase> phases = getPhases();
    return std::ranges::find(phases, phase) != phases.end();
}

bool ComponentType::supports(Dimension dimension) const noexcept {
    const std::span<const Dimension> dimensions = getDimensions();
    return std::ranges::find(dimensions, dimension) != dimensions.end();
}

} // namespace haylen::nodes
