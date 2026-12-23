#include "model/LightTracer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

#include "haylen/math/Math.hpp"
#include "model/LightSampling.hpp"

namespace haylen::tools::model {

// The mean of the directions tells where the light comes from, and its length how much of the light agrees on it.
LightTracer::Gathered LightTracer::gather(math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed) const {
    Tally tally(samples);
    std::array<double, 4> directions{};
    std::uint32_t inside = 0;
    const Start start{.origin = LightSampling::lift(point, flat), .normal = normal};
    for (std::uint32_t sample = 0; sample < samples; ++sample) {
        math::Vec3 light;
        math::Vec4 toward;
        // clang-format off
        const bool met = follow(start, seed, sample, [&](const Arrival& arrival) {
            const float weight = LightSampling::getLuminance(arrival.light) / std::max(math::Vec3::dot(arrival.direction, normal), kLeastFacing);
            light = light + arrival.light;
            toward += {arrival.direction.x * weight, arrival.direction.y * weight, arrival.direction.z * weight, weight};
        });
        // clang-format on
        tally.add(sample, light);
        directions[0] += toward.x;
        directions[1] += toward.y;
        directions[2] += toward.z;
        directions[3] += toward.w;
        inside += met ? 1U : 0U;
    }

    const auto count = static_cast<double>(samples);
    Gathered gathered{.light = tally.getLight(), .variance = tally.getVariance(), .inside = static_cast<float>(inside) / static_cast<float>(samples)};
    gathered.directions = {static_cast<float>(directions[0] / count), static_cast<float>(directions[1] / count), static_cast<float>(directions[2] / count), static_cast<float>(directions[3] / count)};
    return gathered;
}

// Surfaces that face every way in turn take a quarter of the light of a direction on average, so four times what they gather is the light of all directions.
LightTracer::Around LightTracer::gatherAround(math::Vec3 place, const math::Quat& rotation, std::uint32_t seed) const {
    Around around;
    std::uint32_t inside = 0;
    const math::Quat back = rotation.getInverse();
    const std::uint32_t ways = SampleSequence::mix(seed, 1);
    const float share = 4.0F / static_cast<float>(samples);
    for (std::uint32_t sample = 0; sample < samples; ++sample) {
        const Start start{.origin = place, .normal = LightSampling::spread(SampleSequence(ways, sample).next())};
        const bool met = follow(start, seed, sample, [&](const Arrival& arrival) { around.harmonics.addLight(back.rotate(arrival.direction), arrival.light, share); });
        inside += met ? 1U : 0U;
    }

    around.inside = static_cast<float>(inside) / static_cast<float>(samples);
    return around;
}

// A surface sends its color over pi of its illuminance to the eye, besides the light that it gives off.
LightTracer::Gathered LightTracer::see(math::Vec3 eye, const Window& window, std::uint32_t seed) const {
    Tally tally(samples);
    std::uint32_t inside = 0;
    const std::uint32_t places = SampleSequence::mix(seed, 1);
    const float distance = (window.corner + (window.across + window.down) * 0.5F).getLength();
    const float solidAngle = math::Vec3::cross(window.across, window.down).getLength() / (distance * distance * distance);
    for (std::uint32_t sample = 0; sample < samples; ++sample) {
        const math::Vec2 place = SampleSequence(places, sample).next();
        const math::Vec3 direction = (window.corner + window.across * place.x + window.down * place.y).getNormalized();
        math::Vec3 tint{1.0F, 1.0F, 1.0F};
        const std::optional<BakeScene::Hit> hit = scene.trace({.origin = eye, .direction = direction}, SampleSequence::mix(places, sample), tint);
        if (!hit) {
            tally.add(sample, tint * scene.getSky().getLight(direction));
            continue;
        }

        if (scene.isInside(*hit)) {
            ++inside;
            continue;
        }

        const ModelSurfaces::Look seen = scene.getLook(*hit, solidAngle);
        math::Vec3 illuminance;
        const Start start{.origin = LightSampling::lift(hit->point, hit->normal), .normal = hit->normal, .mixed = true};
        follow(start, seed, sample, [&](const Arrival& arrival) { illuminance = illuminance + arrival.light; });
        tally.add(sample, tint * (seen.emission + seen.color * illuminance / math::Math::kPi));
    }

    return {.light = tally.getLight(), .variance = tally.getVariance(), .inside = static_cast<float>(inside) / static_cast<float>(samples)};
}

void LightTracer::Tally::add(std::uint32_t sample, math::Vec3 light) noexcept {
    sum[0] += light.x;
    sum[1] += light.y;
    sum[2] += light.z;
    batches[static_cast<std::size_t>(std::uint64_t{sample} * kBatches / samples)] += LightSampling::getLuminance(light);
}

math::Vec3 LightTracer::Tally::getLight() const noexcept {
    const auto count = static_cast<double>(samples);
    return {static_cast<float>(sum[0] / count), static_cast<float>(sum[1] / count), static_cast<float>(sum[2] / count)};
}

float LightTracer::Tally::getVariance() const noexcept {
    const auto count = static_cast<double>(samples);
    const double mean = (sum[0] * 0.2126 + sum[1] * 0.7152 + sum[2] * 0.0722) / count;
    double spread = 0.0;
    for (const double batch : batches) {
        const double difference = batch * kBatches / count - mean;
        spread += difference * difference;
    }

    return static_cast<float>(spread / (kBatches * (kBatches - 1)));
}

LightTracer::Reached LightTracer::reach(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed) const {
    double arrived = 0.0;
    double whole = 0.0;
    const math::Vec3 origin = LightSampling::lift(point, flat);
    for (std::uint32_t sample = 0; sample < samples; ++sample) {
        SampleSequence numbers(seed, sample);
        const std::optional<BakeScene::Reach> found = BakeScene::illuminate(light, origin, normal, numbers.next());
        if (found) {
            whole += LightSampling::getLuminance(found->illuminance);
            arrived += LightSampling::getLuminance(found->illuminance * scene.getPassage(found->ray, SampleSequence::mix(seed, sample)));
        }
    }

    return {.light = static_cast<float>(arrived / samples), .whole = static_cast<float>(whole / samples)};
}

// The light that a surface scatters toward the point before it is its illuminance times its color over pi, and the density of a direction is its cosine over pi, so the illuminance at each point of the path only takes the color of the surfaces between.
template <typename Listener> bool LightTracer::follow(const Start& start, std::uint32_t seed, std::uint32_t sample, const Listener& hear) const {
    SampleSequence numbers(seed, sample);
    std::uint32_t chance = SampleSequence::mix(seed ^ 0xA5A5A5A5U, sample);
    math::Vec3 share{1.0F, 1.0F, 1.0F};
    math::Vec3 origin = start.origin;
    math::Vec3 normal = start.normal;

    // What the first ray meets sends its light along that ray, whatever way the light took before.
    math::Vec3 first;
    for (int bounce = 0;; ++bounce) {
        for (const Arrival& arrival : gatherDirect(origin, normal, numbers, chance, bounce > 0 || start.mixed)) {
            hear({.light = share * arrival.light, .direction = bounce == 0 ? arrival.direction : first});
        }

        const math::Vec3 direction = LightSampling::scatter(normal, numbers.next());
        const math::Vec2 survival = numbers.next();
        const float density = std::max(math::Vec3::dot(direction, normal), 0.0F) / math::Math::kPi;
        first = bounce == 0 ? direction : first;
        chance = SampleSequence::mix(chance, 1);
        if (density <= 0.0F) {
            return false;
        }

        const std::optional<BakeScene::Hit> hit = scene.trace({.origin = origin, .direction = direction}, chance, share);
        if (!hit) {
            const BakedSky& sky = scene.getSky();
            hear({.light = share * sky.getLight(direction) * (math::Math::kPi * LightSampling::weigh(density, sky.getDensity(direction))), .direction = first});
            return false;
        }

        if (scene.isInside(*hit)) {
            return bounce == 0;
        }

        const ModelSurfaces::Look look = scene.getLook(*hit, kScattered);
        const float facing = std::max(-math::Vec3::dot(direction, hit->normal), 1.0e-6F);
        const float glowDensity = scene.getGlowDensity(hit->triangle) * hit->distance * hit->distance / facing;
        hear({.light = share * look.emission * (math::Math::kPi * LightSampling::weigh(density, glowDensity)), .direction = first});
        if (bounce >= bounces) {
            return false;
        }

        share = share * look.color;
        const float strongest = std::max({share.x, share.y, share.z});
        const float stays = bounce < kSureBounces ? 1.0F : std::min(strongest, 0.95F);
        if (strongest <= 0.0F || survival.x >= stays) {
            return false;
        }

        share = share / stays;
        normal = hit->normal;
        origin = LightSampling::lift(hit->point, hit->normal);
    }
}

std::array<LightTracer::Arrival, 3> LightTracer::gatherDirect(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool withMixed) const {
    std::array<Arrival, 3> arrivals{};
    arrivals[0] = gatherLights(point, normal, numbers, SampleSequence::mix(chance, 2), withMixed);
    if (scene.hasGlow()) {
        arrivals[1] = gatherGlow(point, normal, numbers, SampleSequence::mix(chance, 3));
    }

    if (!scene.getSky().isBlack()) {
        arrivals[2] = gatherSky(point, normal, numbers, SampleSequence::mix(chance, 4));
    }

    return arrivals;
}

LightTracer::Arrival LightTracer::gatherLights(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool withMixed) const {
    const std::span<const BakeScene::Light> lights = scene.getLights();
    if (lights.empty()) {
        return {};
    }

    const float choice = numbers.next().x;
    const math::Vec2 place = numbers.next();
    float whole = 0.0F;
    for (const BakeScene::Light& light : lights) {
        whole += light.mixed && !withMixed ? 0.0F : weighLight(light.light, point, normal);
    }

    // The sums go over the lights in one order, so the last light with a weight takes what the rounding leaves.
    float passed = 0.0F;
    float weight = 0.0F;
    const BakeScene::Light* chosen = nullptr;
    for (const BakeScene::Light& light : lights) {
        const float next = light.mixed && !withMixed ? 0.0F : weighLight(light.light, point, normal);
        if (next <= 0.0F) {
            continue;
        }

        chosen = &light;
        weight = next;
        passed += next;
        if (choice * whole < passed) {
            break;
        }
    }

    if (chosen == nullptr) {
        return {};
    }

    const std::optional<BakeScene::Reach> found = BakeScene::illuminate(chosen->light, point, normal, place);
    return found ? Arrival{.light = found->illuminance * scene.getPassage(found->ray, chance) * (whole / weight), .direction = found->ray.direction} : Arrival{};
}

// A light behind the surface keeps a small weight, since a part of a wide source may still stand in front of it.
float LightTracer::weighLight(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal) {
    const bool positional = light.isPositional();
    const math::Vec3 toLight = positional ? light.position - point : -light.direction;
    const float distance = toLight.getLength();
    if (distance <= 0.0F || (positional && distance >= light.range)) {
        return 0.0F;
    }

    const math::Vec3 direction = toLight / distance;
    const std::optional<BakeScene::Reach> found = BakeScene::illuminate(light, point, direction, {});
    const float facing = std::max(math::Vec3::dot(direction, normal), 0.0F) + 0.01F;
    return found ? LightSampling::getLuminance(found->illuminance) * facing : 0.0F;
}

LightTracer::Arrival LightTracer::gatherGlow(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const {
    const math::Vec2 choice = numbers.next();
    const BakeScene::Glow glow = scene.drawGlow(choice, numbers.next());
    const math::Ray3D ray = math::Ray3D::between(point, LightSampling::lift(glow.point, glow.normal));
    const float facing = math::Vec3::dot(normal, ray.direction);
    const float turned = -math::Vec3::dot(glow.normal, ray.direction);
    const float shown = glow.doubleSided ? std::abs(turned) : turned;
    if (facing <= 0.0F || shown <= 0.0F || ray.length <= 0.0F || glow.density <= 0.0F) {
        return {};
    }

    const float density = glow.density * ray.length * ray.length / shown;
    const float weight = LightSampling::weigh(density, facing / math::Math::kPi);
    return {.light = glow.light * scene.getPassage(ray, chance) * (facing * weight / density), .direction = ray.direction};
}

LightTracer::Arrival LightTracer::gatherSky(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const {
    const BakedSky::Sample sample = scene.getSky().draw(numbers.next());
    const float facing = math::Vec3::dot(normal, sample.direction);
    if (facing <= 0.0F || sample.density <= 0.0F) {
        return {};
    }

    const float weight = LightSampling::weigh(sample.density, facing / math::Math::kPi);
    return {.light = sample.light * scene.getPassage({.origin = point, .direction = sample.direction}, chance) * (facing * weight / sample.density), .direction = sample.direction};
}

} // namespace haylen::tools::model
