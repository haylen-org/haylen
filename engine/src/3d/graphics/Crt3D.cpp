#include "haylen/3d/graphics/Crt3D.hpp"

#include <array>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Crt3D::Options::check() const {
    if (!(scanlines >= 0.0F && scanlines <= 1.0F && phosphors >= 0.0F && phosphors <= 1.0F && corners >= 0.0F && corners <= 1.0F)) {
        throw std::invalid_argument("The scanlines, the phosphors and the corners of a tube must be shares from 0 to 1.");
    }

    if (!(lineHeight >= 1.0F && lineHeight <= kMaxSize && phosphorWidth >= 1.0F && phosphorWidth <= kMaxSize)) {
        throw std::invalid_argument(std::format("The line height and the phosphor width of a tube must be from 1 to {} points.", kMaxSize));
    }

    if (!(curvature >= 0.0F && curvature <= kMaxCurvature)) {
        throw std::invalid_argument(std::format("The curvature of a tube must be from 0 to {}.", kMaxCurvature));
    }
}

Crt3D::Crt3D(graphics::Device& device) : Crt3D(device, Options{}) {}

Crt3D::Crt3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "crt3d", .stage = Stage::Output}), options(value) {
    options.check();
}

const Crt3D::Options& Crt3D::getOptions() const noexcept {
    return options;
}

void Crt3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Crt3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Crt3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.scanlines > 0.0F || chosen.phosphors > 0.0F || chosen.curvature > 0.0F || chosen.corners > 0.0F;
}

std::vector<std::string> Crt3D::getTileChanges(int reach, const PostSettings3D& settings) const {
    if (reach <= 0 || pickOptions(settings, options).curvature == 0.0F) {
        return {};
    }

    return {"The glass of the tube stays flat, since a tile holds only its own part of the view."};
}

Crt3D::Result Crt3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("beam", std::array{chosen.scanlines, chosen.lineHeight, chosen.phosphors, chosen.phosphorWidth});
    material.set("glass", std::array{chosen.curvature, chosen.corners, 0.0F, 0.0F});
    return draw(frame);
}

} // namespace haylen::graphics3d
