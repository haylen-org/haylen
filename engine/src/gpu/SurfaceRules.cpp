#include "gpu/SurfaceRules.hpp"

namespace haylen::gpu {

void SurfaceRules::requireContext(bool sameContext) {
    if (!sameContext) {
        throw ContractError(ContractError::Rule::Context);
    }
}

void SurfaceRules::requireAttached(bool attached, bool expected) {
    if (attached != expected) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void SurfaceRules::checkSize(const Surface::Size& size) {
    if (!size.hasArea() || size.windowWidth < size.width || size.windowHeight < size.height) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void SurfaceRules::checkPacing(int framesPerSecond) {
    if (framesPerSecond < 0) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

} // namespace haylen::gpu
