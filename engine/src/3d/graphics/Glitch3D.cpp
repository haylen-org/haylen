#include "haylen/3d/graphics/Glitch3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void Glitch3D::Options::check() const {
    if (!(strength >= 0.0F && strength <= 1.0F && slip >= 0.0F && slip <= 1.0F)) {
        throw std::invalid_argument("The strength and the slip of a glitch must be shares from 0 to 1.");
    }

    if (!(std::isfinite(rate) && rate >= 0.0F)) {
        throw std::invalid_argument("The rate of a glitch must be a finite number from 0, the changes of its faults in a second.");
    }

    if (!(std::isfinite(bandHeight) && bandHeight >= 1.0F)) {
        throw std::invalid_argument("The band height of a glitch must be a finite number of 1 point or more.");
    }
}

Glitch3D::Glitch3D(graphics::Device& device) : Glitch3D(device, Options{}) {}

Glitch3D::Glitch3D(graphics::Device& device, const Options& value) : ShaderEffect3D(device, {.package = "glitch3d", .stage = Stage::Output}), options(value) {
    options.check();
}

const Glitch3D::Options& Glitch3D::getOptions() const noexcept {
    return options;
}

void Glitch3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Glitch3D::checkSettings(const PostSettings3D& settings) const {
    checkOptions<Options>(settings);
}

bool Glitch3D::changesView(const PostSettings3D& settings) const {
    const Options& chosen = pickOptions(settings, options);
    return chosen.strength > 0.0F;
}

std::vector<std::string> Glitch3D::getTileChanges(int reach, const PostSettings3D&) const {
    if (reach <= 0) {
        return {};
    }

    return {std::format("The glitch slips a band by at most {} pixels.", reach)};
}

Glitch3D::Result Glitch3D::render(const Frame& frame) {
    const Options& chosen = pickOptions(frame.settings, options);
    if (chosen.strength == 0.0F) {
        return keep(frame);
    }

    if (frame.view >= times.size()) {
        times.resize(frame.view + 1);
    }

    // The faults of a view follow the time that its frames took, within a cycle that keeps the seed exact as a float, and those of a capture hold still, so its tiles join.
    float& time = times[frame.view];
    const bool moves = !frame.reducedMotion && chosen.rate > 0.0F && frame.tile.capture == 0;
    time = moves ? std::fmod(time + frame.seconds * chosen.rate, kSeedCycle) : 0.0F;

    // A tile of a capture holds the pixels within its reach alone, so a band slips no farther there.
    const auto width = static_cast<float>(frame.width);
    const auto whole = static_cast<float>(frame.tile.width);
    const auto reach = static_cast<float>(frame.tile.reach);
    const float slip = reach > 0.0F ? std::min(chosen.slip * whole, reach) : chosen.slip * whole;
    PostMaterial3D& material = prepareMaterial(frame);
    material.set("fault", std::array{chosen.strength, std::floor(time), chosen.bandHeight, slip / width});
    Result result = draw(frame);
    result.settling = moves;
    return result;
}

} // namespace haylen::graphics3d
