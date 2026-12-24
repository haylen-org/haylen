#pragma once

#include <array>
#include <cstddef>

#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics2d {

// Sprites that the GPU writes, such as by a compute program, which `Renderer2D::drawSpriteBuffer` draws while the CPU never learns how many there are. The records of the sprites lie in `instances`, a buffer of the usage `vertex`, each `kRecordSize` bytes as `pack` writes it, and `arguments`, a buffer of the usage `indirect`, holds at `offset` the draw record of `gpu::Device::kDrawArgumentsSize` bytes whose four counts are the 4 corners of a quad, the count of sprites, 0 and 0. A canvas that sorts by y sorts the whole draw by `standingY`.
struct SpriteBuffer2D {
    static constexpr std::size_t kRecordSize = 48;

    graphics::Buffer instances{};
    graphics::Buffer arguments{};
    std::size_t offset = 0;
    float standingY = 0.0F;

    // Returns the record of the sprite on the texture as the sprite program reads it: the position, the size, the source as four 16-bit shares of the texture, the color and the flash as four bytes of red, green, blue and alpha from the lowest byte, the rotation, four bytes of the flips with the range of a source past the texture and of the shortening of the tilt, and the pivot. Throws `std::invalid_argument` when the texture is not valid.
    [[nodiscard]] static std::array<std::byte, kRecordSize> pack(const graphics::Texture& texture, const SpriteInstance2D& sprite);
};

} // namespace haylen::graphics2d
