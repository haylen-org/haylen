#include "haylen/3d/graphics/Halftone3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void Halftone3D::Options::check() const {
    if (!(size >= kMinSize && size <= kMaxSize)) {
        throw std::invalid_argument(std::format("The size of the cells of a halftone must be from {} to {} points.", kMinSize, kMaxSize));
    }

    if (!std::isfinite(angle)) {
        throw std::invalid_argument("The angle of the grid of a halftone must be a finite number of radians.");
    }

    if (!(strength >= 0.0F && strength <= 1.0F)) {
        throw std::invalid_argument("The strength of a halftone must be a share from 0 to 1.");
    }

    math::ColorCheck::check(ink, "ink", "a halftone");
    math::ColorCheck::check(paper, "paper", "a halftone");
}

Halftone3D::Halftone3D(graphics::Device& device) : Halftone3D(device, Options{}) {}

Halftone3D::Halftone3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "halftone3d", .stage = Stage::Output}), options(value) {
    options.check();
}

const Halftone3D::Options& Halftone3D::getOptions() const noexcept {
    return options;
}

void Halftone3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Halftone3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Halftone3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.strength > 0.0F;
}

std::vector<std::string> Halftone3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The halftone joins dots of at most {} pixels across the tiles.", reach / 2)};
}

Halftone3D::Result Halftone3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("grid", std::array{chosen.mode == Mode::Dots ? 1.0F : 0.0F, chosen.size, chosen.angle, chosen.strength});
    material.set("ink_color", encodeOutput(frame, chosen.ink));
    material.set("paper_color", encodeOutput(frame, chosen.paper));
    return draw(frame);
}

} // namespace haylen::graphics3d
