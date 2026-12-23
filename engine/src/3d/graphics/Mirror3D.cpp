#include "haylen/3d/graphics/Mirror3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Mirror3D::Options::check() const {
    if (wedges < 2 || wedges > kMaxWedges) {
        throw std::invalid_argument(std::format("The wedges of a kaleidoscope must be from 2 to {}.", kMaxWedges));
    }

    if (!std::isfinite(angle)) {
        throw std::invalid_argument("The angle of a kaleidoscope must be a finite number of radians.");
    }

    if (!(center.x >= 0.0F && center.x <= 1.0F && center.y >= 0.0F && center.y <= 1.0F)) {
        throw std::invalid_argument("The center of a mirror must lie in the view, from 0 to 1 along x and y.");
    }
}

Mirror3D::Mirror3D(graphics::Device& device) : Mirror3D(device, Options{}) {}

Mirror3D::Mirror3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "mirror3d", .stage = Stage::Display}), options(value) {
    options.check();
}

const Mirror3D::Options& Mirror3D::getOptions() const noexcept {
    return options;
}

void Mirror3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Mirror3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> Mirror3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {"The mirror shows the view as it is, since a tile holds only its own part of the view."};
}

Mirror3D::Result Mirror3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("fold", std::array{static_cast<float>(chosen.mode), static_cast<float>(chosen.wedges), chosen.angle, 0.0F});
    material.set("middle", std::array{chosen.center.x, chosen.center.y, 0.0F, 0.0F});
    return draw(frame);
}

} // namespace haylen::graphics3d
