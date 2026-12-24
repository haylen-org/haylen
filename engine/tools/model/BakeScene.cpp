#include "model/BakeScene.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "model/LightSampling.hpp"
#include "model/SampleSequence.hpp"

namespace haylen::tools::model {

BakeScene::BakeScene(const ModelSurfaces& model, std::vector<Light> placed, BakedSky around) : surfaces(model), lights(std::move(placed)), sky(std::move(around)), tree(makeTree(model)) {
    const std::span<const ModelSurfaces::Triangle> triangles = surfaces.getTriangles();
    areas.reserve(triangles.size());
    for (std::size_t triangle = 0; triangle < triangles.size(); ++triangle) {
        const math::Vec3 first = getCorner(triangle, 0);
        areas.push_back(math::Vec3::cross(getCorner(triangle, 1) - first, getCorner(triangle, 2) - first).getLength() * 0.5F);
        solid = solid && isSolid(triangles[triangle]);
    }

    collectGlow();
}

spatial3d::MeshBvh3D BakeScene::makeTree(const ModelSurfaces& model) {
    std::vector<float> positions;
    positions.reserve(model.getPositions().size() * 3);
    for (const math::Vec3& position : model.getPositions()) {
        positions.insert(positions.end(), {position.x, position.y, position.z});
    }

    std::vector<std::uint32_t> indices;
    indices.reserve(model.getTriangles().size() * 3);
    for (const ModelSurfaces::Triangle& triangle : model.getTriangles()) {
        indices.insert(indices.end(), triangle.vertices.begin(), triangle.vertices.end());
    }

    return spatial3d::MeshBvh3D(std::move(positions), std::move(indices));
}

bool BakeScene::isSolid(const ModelSurfaces::Triangle& triangle) const noexcept {
    const graphics3d::Material3D::Options& material = surfaces.getMaterial(triangle);
    return material.alphaMode == graphics3d::Material3D::AlphaMode::Opaque && material.transmission <= 0.0F;
}

math::Vec3 BakeScene::getCorner(std::size_t triangle, std::size_t corner) const noexcept {
    return surfaces.getPositions()[surfaces.getTriangles()[triangle].vertices[corner]];
}

// The light of a triangle is that of its middle in the level of its textures where the whole triangle covers one texel.
void BakeScene::collectGlow() {
    if (surfaces.getEmissionStrength() <= 0.0F) {
        return;
    }

    constexpr float kThird = 1.0F / 3.0F;
    double whole = 0.0;
    std::vector<double> sums;
    sums.reserve(areas.size());
    glows.reserve(areas.size());
    for (std::size_t triangle = 0; triangle < areas.size(); ++triangle) {
        const ModelSurfaces::Look look = surfaces.getLook({.triangle = triangle, .shares = {kThird, kThird, kThird}, .samples = 1.0F});
        glows.push_back(LightSampling::getLuminance(look.emission));
        whole += static_cast<double>(glows.back()) * static_cast<double>(areas[triangle]);
        sums.push_back(whole);
    }

    if (whole <= 0.0) {
        return;
    }

    glowSums.reserve(sums.size());
    for (std::size_t triangle = 0; triangle < sums.size(); ++triangle) {
        glowSums.push_back(static_cast<float>(sums[triangle] / whole));
        glows[triangle] = static_cast<float>(static_cast<double>(glows[triangle]) / whole);
    }
}

BakeScene::Glow BakeScene::drawGlow(math::Vec2 choice, math::Vec2 numbers) const {
    const auto found = static_cast<std::size_t>(std::ranges::upper_bound(glowSums, choice.x) - glowSums.begin());
    std::size_t place = std::min(found, glowSums.size() - 1);
    while (place > 0 && glows[place] <= 0.0F) {
        --place;
    }

    const float root = std::sqrt(numbers.x);
    const math::Vec3 shares{1.0F - root, root * (1.0F - numbers.y), root * numbers.y};
    const math::Vec3 first = getCorner(place, 0);
    const math::Vec3 second = getCorner(place, 1);
    const math::Vec3 third = getCorner(place, 2);
    const math::Vec3 across = math::Vec3::cross(second - first, third - first);
    const float length = across.getLength();
    Glow glow{.point = first * shares.x + second * shares.y + third * shares.z, .normal = length > 0.0F ? across / length : math::Vec3::up(), .density = glows[place], .doubleSided = surfaces.isDoubleSided(surfaces.getTriangles()[place])};
    glow.light = surfaces.getLook({.triangle = place, .shares = shares, .samples = 1.0F}).emission;
    return glow;
}

float BakeScene::getGlowDensity(std::size_t triangle) const noexcept {
    return glowSums.empty() ? 0.0F : glows[triangle];
}

std::optional<BakeScene::Hit> BakeScene::trace(math::Ray3D ray, std::uint32_t seed, math::Vec3& tint) const {
    float travelled = 0.0F;
    for (int layer = 0; layer < kMaxLayers; ++layer) {
        const std::optional<spatial3d::MeshBvh3D::Hit> found = tree.raycast(ray);
        if (!found) {
            return std::nullopt;
        }

        const ModelSurfaces::Triangle& triangle = surfaces.getTriangles()[found->triangle];
        const Hit hit{.triangle = found->triangle, .point = found->point, .normal = found->normal, .shares = found->barycentric, .distance = travelled + found->distance, .front = found->front};
        if (solid || isSolid(triangle)) {
            return hit;
        }

        const ModelSurfaces::Point point{.triangle = hit.triangle, .shares = hit.shares, .front = hit.front, .samples = std::numeric_limits<float>::max()};
        const std::uint32_t chance = SampleSequence::mix(SampleSequence::mix(seed, found->triangle), static_cast<std::uint32_t>(layer));
        const float transmission = surfaces.getMaterial(triangle).transmission;
        if (surfaces.covers(point, SampleSequence::toShare(chance))) {
            if (SampleSequence::toShare(SampleSequence::mix(chance, 1)) >= transmission) {
                return hit;
            }

            tint = tint * surfaces.getLook(point).color;
        }

        // The ray goes on right behind the surface.
        const math::Vec3 behind = LightSampling::lift(found->point, -found->normal);
        ray = {.origin = behind, .direction = ray.direction, .length = ray.length - found->distance};
        travelled += found->distance;
        if (!(ray.length > 0.0F)) {
            return std::nullopt;
        }
    }

    return std::nullopt;
}

bool BakeScene::isInside(const Hit& hit) const noexcept {
    return !hit.front && !surfaces.isDoubleSided(surfaces.getTriangles()[hit.triangle]);
}

math::Vec3 BakeScene::getPassage(math::Ray3D ray, std::uint32_t seed) const {
    math::Vec3 tint{1.0F, 1.0F, 1.0F};
    if (solid) {
        return tree.intersects(ray) ? math::Vec3{} : tint;
    }

    return trace(ray, seed, tint) ? math::Vec3{} : tint;
}

ModelSurfaces::Look BakeScene::getLook(const Hit& hit, float solidAngle) const {
    const float footprint = std::max(hit.distance * hit.distance * solidAngle, 1.0e-12F);
    return surfaces.getLook({.triangle = hit.triangle, .shares = hit.shares, .front = hit.front, .samples = areas[hit.triangle] / footprint});
}

// The light fades with its distance, its cone and its profile as the shader of the surfaces of the engine fades it, so a baked light looks as it does when the app draws it.
std::optional<BakeScene::Reach> BakeScene::illuminate(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal, math::Vec2 numbers) {
    using Type = lighting3d::Light3D::Type;
    const math::Vec2 disk = LightSampling::fill(numbers);
    const math::Color color = light.getLinearColor();
    const math::Vec3 strength = math::Vec3{color.r, color.g, color.b} * light.getStandardIntensity();
    if (light.type == Type::Directional) {
        const auto [across, along] = LightSampling::getFrame(light.direction);
        const float radius = static_cast<float>(math::Math::tan(static_cast<double>(light.sourceAngle) * 0.5));
        const math::Vec3 toLight = (across * (disk.x * radius) + along * (disk.y * radius) - light.direction).getNormalized();
        const float facing = math::Vec3::dot(normal, toLight);
        if (facing <= 0.0F) {
            return std::nullopt;
        }

        return Reach{.illuminance = strength * facing, .ray = {.origin = point, .direction = toLight}};
    }

    const math::Vec3 middle = light.position - point;
    const float distance = middle.getLength();
    if (distance >= light.range || distance <= 0.0F) {
        return std::nullopt;
    }

    const math::Vec3 toLight = middle / distance;
    const float share = distance / light.range;
    const float window = std::clamp(1.0F - share * share * share * share, 0.0F, 1.0F);
    float fade = window * window / std::max(distance * distance, 1.0e-4F);
    const float along = math::Vec3::dot(-toLight, light.direction);
    if (light.type == Type::Spot) {
        const float outer = math::Math::cos(light.outerConeAngle);
        const float inner = math::Math::cos(light.innerConeAngle);
        const float inside = std::clamp((along - outer) / std::max(inner - outer, 1.0e-4F), 0.0F, 1.0F);
        fade *= inside * inside;
    } else if (light.profile) {
        const math::Vec3 side = math::Vec3::cross(light.direction, light.widthAxis);
        const float turn = math::Math::atan2(math::Vec3::dot(-toLight, side), math::Vec3::dot(-toLight, light.widthAxis));
        fade *= light.profile->sample(math::Math::acos(std::clamp(along, -1.0F, 1.0F)), turn);
    }

    // The source is a disk that faces the point, as a sphere looks from there, which never reaches past the point itself.
    const float radius = std::min(light.sourceRadius, distance * 0.5F);
    const auto [right, up] = LightSampling::getFrame(toLight);
    const math::Ray3D ray = math::Ray3D::between(point, light.position + right * (disk.x * radius) + up * (disk.y * radius));
    const float facing = math::Vec3::dot(normal, ray.direction);
    if (facing <= 0.0F || fade <= 0.0F) {
        return std::nullopt;
    }

    return Reach{.illuminance = strength * (fade * facing), .ray = ray};
}

} // namespace haylen::tools::model
