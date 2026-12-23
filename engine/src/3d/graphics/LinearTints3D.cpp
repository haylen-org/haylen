#include "3d/graphics/LinearTints3D.hpp"

namespace haylen::graphics3d {

void LinearTints3D::resize(std::size_t count) {
    encoded.resize(count, math::Color::white());
    linear.resize(count, math::Color::white());
}

void LinearTints3D::set(std::size_t index, const math::Color& tint) {
    if (encoded[index] != tint) {
        encoded[index] = tint;
        linear[index] = tint.getLinear();
    }
}

void LinearTints3D::assign(std::span<const math::Color> tints) {
    resize(tints.size());
    for (std::size_t index = 0; index < tints.size(); ++index) {
        set(index, tints[index]);
    }
}

} // namespace haylen::graphics3d
