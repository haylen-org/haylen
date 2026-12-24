#include "haylen/2d/graphics/SpriteBuffer2D.hpp"

#include <bit>
#include <stdexcept>

#include "2d/graphics/GpuInstance2D.hpp"

namespace haylen::graphics2d {

std::array<std::byte, SpriteBuffer2D::kRecordSize> SpriteBuffer2D::pack(const graphics::Texture& texture, const SpriteInstance2D& sprite) {
    static_assert(sizeof(GpuInstance2D) == kRecordSize);
    if (!texture.isValid()) {
        throw std::invalid_argument("A sprite record needs the texture that the sprite buffer draws with.");
    }

    return std::bit_cast<std::array<std::byte, kRecordSize>>(GpuInstance2D::make(*texture.getResource(), sprite));
}

} // namespace haylen::graphics2d
