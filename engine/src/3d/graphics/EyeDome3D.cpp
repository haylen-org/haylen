#include "haylen/3d/graphics/EyeDome3D.hpp"

#include <array>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void EyeDome3D::Options::check() const {
    if (!(strength >= 0.0F && strength <= kMaxStrength)) {
        throw std::invalid_argument(std::format("The strength of the eye-dome lighting must be a number from 0 to {}.", kMaxStrength));
    }

    if (!(radius > 0.0F && radius <= kMaxRadius)) {
        throw std::invalid_argument(std::format("The radius of the eye-dome lighting must be above 0 and at most {} points.", kMaxRadius));
    }
}

EyeDome3D::EyeDome3D(graphics::Device& device) : EyeDome3D(device, Options{}) {}

EyeDome3D::EyeDome3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "eyedome3d", .stage = Stage::Scene, .needs = {.depth = true}}), options(value) {
    options.check();
}

const EyeDome3D::Options& EyeDome3D::getOptions() const noexcept {
    return options;
}

void EyeDome3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void EyeDome3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool EyeDome3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.strength > 0.0F;
}

EyeDome3D::Result EyeDome3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    prepareMaterial(frame).set("shape", std::array{chosen.strength, chosen.radius, 0.0F, 0.0F});
    return draw(frame);
}

} // namespace haylen::graphics3d
