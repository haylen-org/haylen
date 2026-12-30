#include "2d/graphics/ContractOrder2D.hpp"

#include <cstdint>
#include <format>
#include <limits>

#include "haylen/core/ContractError.hpp"

namespace haylen::graphics2d {

DrawOrder2D ContractOrder2D::toOrder(const Canvases2DClient::Order& order) {
    if (order.lightMask > std::numeric_limits<std::uint8_t>::max()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The light mask of a draw list holds 8 bits, up to 255, and not {}.", order.lightMask));
    }

    return {
        .layer = order.layer,
        .depth = order.depth,
        .sortOffset = order.sortOffset,
        .sortId = order.sortId,
        .visibility = order.visibility,
        .specular = order.specular,
        .shininess = order.shininess,
        .emission = order.emission,
        .lightMask = static_cast<std::uint8_t>(order.lightMask),
        .unshaded = order.unshaded,
        .distortion = order.distortion,
    };
}

Canvases2DClient::Order ContractOrder2D::getDefault() noexcept {
    const DrawOrder2D order;
    return {.visibility = order.visibility, .shininess = order.shininess, .lightMask = order.lightMask};
}

} // namespace haylen::graphics2d
