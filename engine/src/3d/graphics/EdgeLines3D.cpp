#include "haylen/3d/graphics/EdgeLines3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/AngleLimit.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void EdgeLines3D::Options::check() const {
    if (!(width > 0.0F && width <= kMaxWidth)) {
        throw std::invalid_argument(std::format("The width of the edge lines must be above 0 and at most {} points.", kMaxWidth));
    }

    if (!math::AngleLimit::halfTurn().holds(normal)) {
        throw std::invalid_argument("The turn of the normals that draws an edge line must be an angle from 0 to half a turn, in radians.");
    }

    const std::array steps{depth, brightness, maxDistance};
    if (!std::ranges::all_of(steps, [](float value) { return std::isfinite(value) && value >= 0.0F; })) {
        throw std::invalid_argument("The steps of depth and brightness and the farthest distance of the edge lines must be finite numbers from 0.");
    }

    math::ColorCheck::check(color, "color", "the edge lines");
    math::ColorCheck::check(background, "background", "the edge lines");
}

EdgeLines3D::EdgeLines3D(graphics::Device& device) : EdgeLines3D(device, Options{}) {}

EdgeLines3D::EdgeLines3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "edgelines3d", .stage = Stage::Scene, .needs = {.depth = true, .normals = true}}), options(value) {
    options.check();
}

const EdgeLines3D::Options& EdgeLines3D::getOptions() const noexcept {
    return options;
}

void EdgeLines3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void EdgeLines3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool EdgeLines3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.color.a > 0.0F || chosen.background.a > 0.0F;
}

EdgeLines3D::Result EdgeLines3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("line_color", encodeLight(frame, chosen.color));
    material.set("background_color", encodeLight(frame, chosen.background));
    material.set("thresholds", std::array{chosen.depth, chosen.normal > 0.0F ? 1.0F - std::cos(chosen.normal) : 0.0F, chosen.brightness, chosen.instances ? 1.0F : 0.0F});
    material.set("shape", std::array{chosen.width, chosen.maxDistance, 0.0F, 0.0F});
    return draw(frame);
}

} // namespace haylen::graphics3d
