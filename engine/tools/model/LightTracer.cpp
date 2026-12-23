#include "model/LightTracer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>

#include "haylen/math/Math.hpp"
#include "model/LightSampling.hpp"

namespace haylen::tools::model {

LightTracer::Gathered LightTracer::gather(math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed) const {
    std::array<double, 3> sum{};
    std::array<double, kBatches> batches{};
    std::uint32_t inside = 0;
    for (std::uint32_t sample = 0; sample < samples; ++sample) {
        const Path path = follow(point, normal, flat, seed, sample);
        sum[0] += path.light.x;
        sum[1] += path.light.y;
        sum[2] += path.light.z;
        batches[static_cast<std::size_t>(std::uint64_t{sample} * kBatches / samples)] += LightSampling::getLuminance(path.light);
        inside += path.inside ? 1U : 0U;
    }

    const auto count = static_cast<double>(samples);
    const double mean = (sum[0] * 0.2126 + sum[1] * 0.7152 + sum[2] * 0.0722) / count;
    double spread = 0.0;
    for (const double batch : batches) {
        const double difference = batch * kBatches / count - mean;
        spread += difference * difference;
    }

    return {.light = {static_cast<float>(sum[0] / count), static_cast<float>(sum[1] / count), static_cast<float>(sum[2] / count)}, .variance = static_cast<float>(spread / (kBatches * (kBatches - 1))), .inside = static_cast<float>(inside) / static_cast<float>(samples)};
}

// The light that a surface scatters toward the point before it is its illuminance times its color over pi, and the density of a direction is its cosine over pi, so the illuminance at each point of the path only takes the color of the surfaces between.
LightTracer::Path LightTracer::follow(math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed, std::uint32_t sample) const {
    SampleSequence numbers(seed, sample);
    std::uint32_t chance = SampleSequence::mix(seed ^ 0xA5A5A5A5U, sample);
    Path path;
    math::Vec3 share{1.0F, 1.0F, 1.0F};
    math::Vec3 origin = LightSampling::lift(point, flat);
    for (int bounce = 0;; ++bounce) {
        path.light = path.light + share * gatherDirect(origin, normal, numbers, chance, bounce == 0);

        const math::Vec3 direction = LightSampling::scatter(normal, numbers.next());
        const math::Vec2 survival = numbers.next();
        const float density = std::max(math::Vec3::dot(direction, normal), 0.0F) / math::Math::kPi;
        chance = SampleSequence::mix(chance, 1);
        if (density <= 0.0F) {
            return path;
        }

        const std::optional<BakeScene::Hit> hit = scene.trace({.origin = origin, .direction = direction}, chance, share);
        if (!hit) {
            const BakedSky& sky = scene.getSky();
            path.light = path.light + share * sky.getLight(direction) * (math::Math::kPi * LightSampling::weigh(density, sky.getDensity(direction)));
            return path;
        }

        const ModelSurfaces::Triangle& triangle = scene.getSurfaces().getTriangles()[hit->triangle];
        if (!hit->front && !scene.getSurfaces().isDoubleSided(triangle)) {
            path.inside = bounce == 0;
            return path;
        }

        const ModelSurfaces::Look look = scene.getLook(*hit);
        const float facing = std::max(-math::Vec3::dot(direction, hit->normal), 1.0e-6F);
        const float glowDensity = scene.getGlowDensity(hit->triangle) * hit->distance * hit->distance / facing;
        path.light = path.light + share * look.emission * (math::Math::kPi * LightSampling::weigh(density, glowDensity));
        if (bounce >= bounces) {
            return path;
        }

        share = share * look.color;
        const float strongest = std::max({share.x, share.y, share.z});
        const float stays = bounce < kSureBounces ? 1.0F : std::min(strongest, 0.95F);
        if (strongest <= 0.0F || survival.x >= stays) {
            return path;
        }

        share = share / stays;
        normal = hit->normal;
        origin = LightSampling::lift(hit->point, hit->normal);
    }
}

math::Vec3 LightTracer::gatherDirect(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool first) const {
    math::Vec3 light = gatherLights(point, normal, numbers, SampleSequence::mix(chance, 2), first);
    if (scene.hasGlow()) {
        light = light + gatherGlow(point, normal, numbers, SampleSequence::mix(chance, 3));
    }

    if (!scene.getSky().isBlack()) {
        light = light + gatherSky(point, normal, numbers, SampleSequence::mix(chance, 4));
    }

    return light;
}

math::Vec3 LightTracer::gatherLights(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool first) const {
    const std::span<const BakeScene::Light> lights = scene.getLights();
    if (lights.empty()) {
        return {};
    }

    const float choice = numbers.next().x;
    const math::Vec2 place = numbers.next();
    float whole = 0.0F;
    for (const BakeScene::Light& light : lights) {
        whole += first && light.mixed ? 0.0F : weighLight(light.light, point, normal);
    }

    // The sums go over the lights in one order, so the last light with a weight takes what the rounding leaves.
    float passed = 0.0F;
    float weight = 0.0F;
    const BakeScene::Light* chosen = nullptr;
    for (const BakeScene::Light& light : lights) {
        const float next = first && light.mixed ? 0.0F : weighLight(light.light, point, normal);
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

    const std::optional<BakeScene::Reach> reach = BakeScene::illuminate(chosen->light, point, normal, place);
    return reach ? reach->illuminance * scene.getPassage(reach->ray, chance) * (whole / weight) : math::Vec3{};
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
    const std::optional<BakeScene::Reach> reach = BakeScene::illuminate(light, point, direction, {});
    const float facing = std::max(math::Vec3::dot(direction, normal), 0.0F) + 0.01F;
    return reach ? LightSampling::getLuminance(reach->illuminance) * facing : 0.0F;
}

math::Vec3 LightTracer::gatherGlow(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const {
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
    return glow.light * scene.getPassage(ray, chance) * (facing * weight / density);
}

math::Vec3 LightTracer::gatherSky(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const {
    const BakedSky::Sample sample = scene.getSky().draw(numbers.next());
    const float facing = math::Vec3::dot(normal, sample.direction);
    if (facing <= 0.0F || sample.density <= 0.0F) {
        return {};
    }

    const float weight = LightSampling::weigh(sample.density, facing / math::Math::kPi);
    return sample.light * scene.getPassage({.origin = point, .direction = sample.direction}, chance) * (facing * weight / sample.density);
}

} // namespace haylen::tools::model
