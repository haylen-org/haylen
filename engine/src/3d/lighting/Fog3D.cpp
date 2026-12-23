#include "haylen/3d/lighting/Fog3D.hpp"

#include <array>
#include <atomic>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>

namespace haylen::lighting3d {

// The options of a fog, its number and the version of its last change.
struct Fog3D::State {
    Options options;
    std::uint32_t id = 0;
    std::uint32_t version = 1;

    // The numbers taken so far, from any thread that makes fogs.
    static std::atomic<std::uint32_t> lastId;
};

std::atomic<std::uint32_t> Fog3D::State::lastId{0};

Fog3D Fog3D::create(const Options& options) {
    check(options);
    auto made = std::make_shared<State>();
    made->options = options;
    made->id = ++State::lastId;
    return Fog3D(std::move(made));
}

void Fog3D::setOptions(const Options& value) {
    check(value);
    if (state->options == value) {
        return;
    }

    state->options = value;
    ++state->version;
}

const Fog3D::Options& Fog3D::getOptions() const noexcept {
    return state->options;
}

std::uint32_t Fog3D::getId() const noexcept {
    return state->id;
}

std::uint32_t Fog3D::getVersion() const noexcept {
    return state->version;
}

void Fog3D::check(const Options& options) {
    struct Bound {
        std::string_view name;
        float value = 0.0F;
        float least = 0.0F;
        float most = 0.0F;
    };

    const std::array<Bound, 7> bounds{{
        {.name = "density", .value = options.density, .most = kMaxDensity},
        {.name = "height falloff", .value = options.heightFalloff, .most = kMaxHeightFalloff},
        {.name = "share of the environment", .value = options.environment, .most = 1.0F},
        {.name = "largest opacity", .value = options.maxOpacity, .most = 1.0F},
        {.name = "opacity over the background", .value = options.backgroundOpacity, .most = 1.0F},
        {.name = "scattering", .value = options.scattering, .most = 1.0F},
        {.name = "anisotropy", .value = options.anisotropy, .least = -kMaxAnisotropy, .most = kMaxAnisotropy},
    }};
    for (const Bound& bound : bounds) {
        if (!(bound.value >= bound.least && bound.value <= bound.most)) {
            throw std::invalid_argument(std::format("The {} of a fog must be a number from {} to {}.", bound.name, bound.least, bound.most));
        }
    }

    const math::Color& color = options.color;
    if (!std::isfinite(color.r) || !std::isfinite(color.g) || !std::isfinite(color.b) || !std::isfinite(options.intensity) || options.intensity < 0.0F) {
        throw std::invalid_argument("The color of a fog must hold finite numbers, and its intensity must be a finite number of 0 or more.");
    }

    if (!std::isfinite(options.height)) {
        throw std::invalid_argument("The height of a fog must be a finite number of meters.");
    }

    if (!std::isfinite(options.startDistance) || options.startDistance < 0.0F || !std::isfinite(options.endDistance)) {
        throw std::invalid_argument("The start of a fog must be a finite number of meters of 0 or more, and its end a finite number of meters.");
    }

    if (!std::isfinite(options.volumetricDistance) || options.volumetricDistance <= 0.0F) {
        throw std::invalid_argument("The distance of a volumetric fog must be a finite number of meters above 0.");
    }

    if (options.falloff == Falloff::Linear && !(options.endDistance > options.startDistance)) {
        throw std::invalid_argument("A linear fog must end farther from the eye than it starts.");
    }

    if (options.falloff == Falloff::Linear && options.heightFalloff > 0.0F) {
        throw std::invalid_argument("A linear fog is the same at any height. Give a fog that thins out with the height the exponential falloff.");
    }
}

} // namespace haylen::lighting3d
