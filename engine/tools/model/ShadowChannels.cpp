#include "model/ShadowChannels.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <tuple>

#include "haylen/math/Math.hpp"

namespace haylen::tools::model {

// The light with the fewest channels left takes the next one, and of several such lights the one that meets the most others, since it is the hardest to place later.
void ShadowChannels::assign(std::span<Light> lights, std::string_view file) {
    std::vector<std::vector<std::size_t>> neighbors(lights.size());
    for (std::size_t one = 0; one < lights.size(); ++one) {
        lights[one].channel = kNone;
        for (std::size_t other = 0; other < lights.size(); ++other) {
            if (one != other && overlap(lights[one], lights[other])) {
                neighbors[one].push_back(other);
            }
        }
    }

    for (std::size_t step = 0; step < lights.size(); ++step) {
        std::optional<std::size_t> next;
        std::array<std::optional<std::size_t>, kChannels> takers{};
        std::tuple<std::size_t, std::size_t> hardest{};
        for (std::size_t light = 0; light < lights.size(); ++light) {
            if (lights[light].channel != kNone) {
                continue;
            }

            std::array<std::optional<std::size_t>, kChannels> taken{};
            for (const std::size_t neighbor : neighbors[light]) {
                if (lights[neighbor].channel != kNone && !taken[lights[neighbor].channel]) {
                    taken[lights[neighbor].channel] = neighbor;
                }
            }

            const auto count = static_cast<std::size_t>(std::ranges::count_if(taken, [](const std::optional<std::size_t>& taker) { return taker.has_value(); }));
            const std::tuple hardness{count, neighbors[light].size()};
            if (!next || hardness > hardest) {
                next = light;
                hardest = hardness;
                takers = taken;
            }
        }

        const auto free = std::ranges::find(takers, std::optional<std::size_t>{});
        if (free == takers.end()) {
            throw std::invalid_argument(std::format("The light \"{}\" of the glTF file \"{}\" reaches into the light of \"{}\", \"{}\", \"{}\" and \"{}\", and a lightmap keeps the shadows of four mixed lights that meet. Shorten the range of one of them, or leave it out of \"--mixed\", which bakes it whole.", lights[*next].name, file, lights[*takers[0]].name, lights[*takers[1]].name, lights[*takers[2]].name, lights[*takers[3]].name));
        }

        lights[*next].channel = static_cast<std::size_t>(free - takers.begin());
    }
}

// The cone of a spot light with a half angle of more than 45 degrees fits the sphere around the circle where it ends, and a narrower one the sphere that also passes through its tip.
ShadowChannels::Bounds ShadowChannels::getBounds(const lighting3d::Light3D& light) {
    if (!light.isPositional()) {
        return {.everywhere = true};
    }

    if (light.type != lighting3d::Light3D::Type::Spot) {
        return {.center = light.position, .radius = light.range};
    }

    const float cosine = math::Math::cos(light.outerConeAngle);
    if (light.outerConeAngle > math::Math::kPi / 4.0F) {
        return {.center = light.position + light.direction * (light.range * std::max(cosine, 0.0F)), .radius = light.range * math::Math::sin(std::min(light.outerConeAngle, math::Math::kPi / 2.0F))};
    }

    const float radius = light.range / (2.0F * cosine);
    return {.center = light.position + light.direction * radius, .radius = radius};
}

bool ShadowChannels::overlap(const Light& one, const Light& other) {
    for (const lighting3d::Light3D& first : one.lights) {
        for (const lighting3d::Light3D& second : other.lights) {
            const Bounds a = getBounds(first);
            const Bounds b = getBounds(second);
            if (a.everywhere || b.everywhere || (a.center - b.center).getLength() < a.radius + b.radius) {
                return true;
            }
        }
    }

    return false;
}

} // namespace haylen::tools::model
