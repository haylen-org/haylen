#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics2d {

// Turns the lights and the occluders that plugins hand over the contract into those of the engine.
class ContractLights2D final {
  public:
    // Returns the light with the texture of its handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a texture that is gone, and as `core::ContractEnums` and `toLightMask` do.
    [[nodiscard]] static lighting2d::Light2D toLight(const core::Engine& engine, const Canvases2DClient::Light& light);

    // Writes the occluder into one that keeps the room of its points between calls, so a plugin that draws its occluders in every frame allocates nothing. Throws as `core::ContractEnums` does.
    static void writeOccluder(const Canvases2DClient::Occluder& occluder, lighting2d::Occluder2D& written);

    // Returns the 8 bits of a light mask, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a mask with a higher bit, with a sentence that names what the mask is, such as `item mask`.
    [[nodiscard]] static std::uint8_t toLightMask(std::uint32_t mask, std::string_view what);
};

} // namespace haylen::graphics2d
