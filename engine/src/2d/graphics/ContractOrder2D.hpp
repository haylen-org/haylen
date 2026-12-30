#pragma once

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"

namespace haylen::graphics2d {

// Converts the order that a plugin gives a draw list into the order of its draws, whose blends, materials and normal maps stay those of the list.
class ContractOrder2D final {
  public:
    // Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a light mask past 255.
    [[nodiscard]] static DrawOrder2D toOrder(const Canvases2DClient::Order& order);

    // The order of a list in the layer 0 with the light that every draw takes.
    [[nodiscard]] static Canvases2DClient::Order getDefault() noexcept;
};

} // namespace haylen::graphics2d
