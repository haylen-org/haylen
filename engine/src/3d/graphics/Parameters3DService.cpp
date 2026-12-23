#include "3d/graphics/Parameters3DService.hpp"

#include <stdexcept>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::graphics3d {

void Parameters3DService::set(std::string_view collection, std::string_view uniform, std::span<const float> values) {
    try {
        renderer.setParameters(collection, uniform, values);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

bool Parameters3DService::remove(std::string_view collection) noexcept {
    return renderer.removeParameters(collection);
}

} // namespace haylen::graphics3d
