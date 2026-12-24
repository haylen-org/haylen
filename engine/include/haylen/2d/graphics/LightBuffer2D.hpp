#pragma once

#include <array>
#include <cstddef>

#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics2d {

// Lights that the GPU writes, such as by a compute program, which `Renderer2D::drawLightBuffer` draws into a lit canvas while the CPU never learns how many there are. The records of the lights lie in `lights`, a buffer of the usage `vertex`, each `kRecordSize` bytes as `pack` writes it, and `arguments`, a buffer of the usage `indirect`, holds at `offset` the draw record of `gpu::Device::kDrawArgumentsSize` bytes whose four counts are the 4 corners of a quad, the count of lights, 0 and 0. Every record shares the blend, the texture, the item mask and the layers of `light`, which the canvas reads to group and light its draws.
struct LightBuffer2D {
    static constexpr std::size_t kRecordSize = 144;

    lighting2d::Light2D light{};
    graphics::Buffer lights{};
    graphics::Buffer arguments{};
    std::size_t offset = 0;

    // Returns the record of a point or spot light as the light program reads it, which `docs/2d/graphics.md` lays out. Throws `std::invalid_argument` for a directional light or a light with shadows, since a canvas places those for each light it draws, and what `Light::validate` throws.
    [[nodiscard]] static std::array<std::byte, kRecordSize> pack(const lighting2d::Light2D& light);
};

} // namespace haylen::graphics2d
