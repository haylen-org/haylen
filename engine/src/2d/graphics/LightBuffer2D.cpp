#include "haylen/2d/graphics/LightBuffer2D.hpp"

#include <bit>
#include <stdexcept>

#include "2d/graphics/LightInstance.hpp"

namespace haylen::graphics2d {

std::array<std::byte, LightBuffer2D::kRecordSize> LightBuffer2D::pack(const lighting2d::Light& light) {
    static_assert(sizeof(LightInstance) == kRecordSize);
    light.validate();
    if (light.type == lighting2d::Light::Type::Directional || light.castsShadows) {
        throw std::invalid_argument("A light of a light buffer is a point or spot light without shadows, since a canvas places directional lights and shadows for each light it draws.");
    }

    return std::bit_cast<std::array<std::byte, kRecordSize>>(LightInstance::make({.light = light}, {}));
}

} // namespace haylen::graphics2d
