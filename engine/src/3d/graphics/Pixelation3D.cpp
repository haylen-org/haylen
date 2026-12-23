#include "haylen/3d/graphics/Pixelation3D.hpp"

#include <array>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Pixelation3D::Options::check() const {
    if (!(size >= 1.0F && size <= kMaxSize)) {
        throw std::invalid_argument(std::format("The size of the cells of a pixelation must be from 1 to {} points.", kMaxSize));
    }

    if (!(depthEdge >= 0.0F && depthEdge <= 1.0F && normalEdge >= 0.0F && normalEdge <= 1.0F)) {
        throw std::invalid_argument("The edges of depth and of the normals of a pixelation must be shares from 0 to 1.");
    }
}

Pixelation3D::Pixelation3D(graphics::Device& device) : Pixelation3D(device, Options{}) {}

Pixelation3D::Pixelation3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "pixelation3d", .stage = Stage::Display, .needs = {.depth = true, .normals = true}}), options(value) {
    options.check();
}

const Pixelation3D::Options& Pixelation3D::getOptions() const noexcept {
    return options;
}

void Pixelation3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Pixelation3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

std::vector<std::string> Pixelation3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The pixelation joins cells of at most {} pixels across the tiles.", reach / 2)};
}

Pixelation3D::Result Pixelation3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("cells", std::array{chosen.size, chosen.depthEdge, chosen.normalEdge, 0.0F});
    return draw(frame);
}

} // namespace haylen::graphics3d
