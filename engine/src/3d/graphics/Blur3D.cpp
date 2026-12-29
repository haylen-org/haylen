#include "haylen/3d/graphics/Blur3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Blur3D::Options::check() const {
    if (!(radius >= 0.0F && radius <= kMaxRadius)) {
        throw std::invalid_argument(std::format("The radius of a blur must be from 0 to {} points.", kMaxRadius));
    }

    if (!(std::isfinite(tolerance) && tolerance > 0.0F)) {
        throw std::invalid_argument("The tolerance of a bilateral blur must be a finite number above 0.");
    }
}

Blur3D::Blur3D(graphics::Device& device) : Blur3D(device, Options{}) {}

Blur3D::Blur3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "blur3d", .stage = Stage::Display, .passes = {{.features = {}}, {.features = {"vertical"}}}}), options(value) {
    options.check();
}

const Blur3D::Options& Blur3D::getOptions() const noexcept {
    return options;
}

void Blur3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Blur3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Blur3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.radius > 0.0F;
}

std::vector<std::string> Blur3D::getTileChanges(int reach, const PostSettings3D& settings) const {
    if (reach <= 0 || pickOptions(settings, options).radius == 0.0F) {
        return {};
    }

    return {std::format("The blur reads at most {} pixels around each pixel.", reach)};
}

Blur3D::Result Blur3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    if (chosen.radius == 0.0F) {
        return keep(frame);
    }

    PostMaterial3D& material = prepareMaterial(frame);
    material.set("blur", std::array{static_cast<float>(chosen.mode), chosen.radius, chosen.tolerance, static_cast<float>(frame.tile.reach)});
    return draw(frame);
}

} // namespace haylen::graphics3d
