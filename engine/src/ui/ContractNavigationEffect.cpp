#include "ui/ContractNavigationEffect.hpp"

namespace haylen::ui {

Transform ContractNavigationEffect::pose(const Frame& frame) const {
    const NavigationEffectClient::Frame asked{.distance = frame.distance, .across = frame.across, .below = frame.below, .above = frame.above, .reducedMotion = frame.reducedMotion};
    const NavigationEffectClient::Pose answer = effect.pose(asked);
    return {.offset = answer.offset, .scale = answer.scale, .opacity = answer.opacity, .tint = answer.tint};
}

} // namespace haylen::ui
