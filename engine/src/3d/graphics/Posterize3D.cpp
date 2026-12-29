#include "haylen/3d/graphics/Posterize3D.hpp"

#include <array>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Posterize3D::Options::check() const {
    if (levels < 2 || levels > kMaxLevels) {
        throw std::invalid_argument(std::format("The levels of a posterization must be from 2 to {}.", kMaxLevels));
    }

    if (!(size >= 1.0F && size <= kMaxSize)) {
        throw std::invalid_argument(std::format("The size of the cells of the dither of a posterization must be from 1 to {} points.", kMaxSize));
    }

    if (!(strength >= 0.0F && strength <= 1.0F)) {
        throw std::invalid_argument("The strength of a posterization must be a share from 0 to 1.");
    }
}

Posterize3D::Posterize3D(graphics::Device& device) : Posterize3D(device, Options{}) {}

Posterize3D::Posterize3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "posterize3d", .stage = Stage::Output}), options(value) {
    options.check();
}

const Posterize3D::Options& Posterize3D::getOptions() const noexcept {
    return options;
}

void Posterize3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Posterize3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Posterize3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.strength > 0.0F;
}

Posterize3D::Result Posterize3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("steps", std::array{static_cast<float>(chosen.levels), static_cast<float>(chosen.dither), chosen.size, chosen.strength});
    return draw(frame);
}

} // namespace haylen::graphics3d
