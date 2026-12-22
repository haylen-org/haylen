#include "haylen/2d/graphics/SpriteBuffer2D.hpp"

#include <bit>
#include <stdexcept>

#include "2d/graphics/GpuInstance.hpp"

namespace haylen::graphics2d {

std::array<std::byte, SpriteBuffer2D::kRecordSize> SpriteBuffer2D::pack(const graphics::Texture& texture, const SpriteInstance& sprite) {
    static_assert(sizeof(GpuInstance) == kRecordSize);
    if (!texture.isValid()) {
        throw std::invalid_argument("A sprite record needs the texture that the sprite buffer draws with.");
    }

    return std::bit_cast<std::array<std::byte, kRecordSize>>(GpuInstance::make(*texture.getResource(), sprite));
}

} // namespace haylen::graphics2d
