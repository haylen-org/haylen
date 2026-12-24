#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/BakedSky.hpp"
#include "model/ModelSurfaces.hpp"

namespace haylen::tools::model {

// What the rays of a bake of light meet: the surfaces of the parts of a model that stand still, its lights, the surfaces that give light off and the sky around it.
class BakeScene final {
  public:
    // A light of the scene where its node places it, by the name of that node. The surfaces around a point see a mixed light only after it bounced, since the app draws its direct light while it runs.
    struct Light {
        std::string name{};
        lighting3d::Light3D light{};
        bool mixed = false;
    };

    // Where a ray meets a surface: the triangle, the point, the normal of the flat side that the ray hits, which faces the ray, and whether that side is the front.
    struct Hit {
        std::size_t triangle = 0;
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 shares{};
        float distance = 0.0F;
        bool front = true;
    };

    // The light of a light at a surface: its illuminance without what stands between them, and the ray that finds what does.
    struct Reach {
        math::Vec3 illuminance{};
        math::Ray3D ray{};
    };

    // A point of a surface that gives light off, as often as the surface is large and bright, with its luminance and how often that point draws for each square meter.
    struct Glow {
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 light{};
        float density = 0.0F;
        bool doubleSided = false;
    };

    // The surfaces outlive the scene.
    BakeScene(const ModelSurfaces& model, std::vector<Light> placed, BakedSky around);

    [[nodiscard]] const ModelSurfaces& getSurfaces() const noexcept {
        return surfaces;
    }
    [[nodiscard]] std::span<const Light> getLights() const noexcept {
        return lights;
    }
    [[nodiscard]] const BakedSky& getSky() const noexcept {
        return sky;
    }
    [[nodiscard]] bool hasGlow() const noexcept {
        return !glowSums.empty();
    }

    // The first surface that a ray meets, past those that it goes through: the holes of masked surfaces, blended ones as often as their alpha lets it, and transmissive ones, whose color tints what the ray brings back. The seed decides what a ray goes through.
    [[nodiscard]] std::optional<Hit> trace(math::Ray3D ray, std::uint32_t seed, math::Vec3& tint) const;

    // Whether the ray met the back of a surface that shows none, so it started inside a wall.
    [[nodiscard]] bool isInside(const Hit& hit) const noexcept;

    // The share of each color of light that comes through along a ray, 0 for a ray that a surface stops.
    [[nodiscard]] math::Vec3 getPassage(math::Ray3D ray, std::uint32_t seed) const;

    // What the surface shows at a hit, blurred over the part of it that the ray stands for, by the steradians that the ray covers.
    [[nodiscard]] ModelSurfaces::Look getLook(const Hit& hit, float solidAngle) const;

    // The light of a light at a point whose surface faces along the normal, from the point of the source of the light that the numbers pick, or nothing for a point that it does not reach.
    [[nodiscard]] static std::optional<Reach> illuminate(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal, math::Vec2 numbers);

    [[nodiscard]] Glow drawGlow(math::Vec2 choice, math::Vec2 numbers) const;

    // How often `drawGlow` draws a point of a triangle for each square meter.
    [[nodiscard]] float getGlowDensity(std::size_t triangle) const noexcept;

  private:
    // The most surfaces that one ray goes through before the next one stops it.
    static constexpr int kMaxLayers = 32;

    [[nodiscard]] static spatial3d::MeshBvh3D makeTree(const ModelSurfaces& model);
    void collectGlow();
    [[nodiscard]] bool isSolid(const ModelSurfaces::Triangle& triangle) const noexcept;
    [[nodiscard]] math::Vec3 getCorner(std::size_t triangle, std::size_t corner) const noexcept;

    const ModelSurfaces& surfaces;
    std::vector<Light> lights;
    BakedSky sky;
    spatial3d::MeshBvh3D tree;

    // Whether every surface stops every ray, so a ray only has to meet one.
    bool solid = true;
    std::vector<float> areas;
    std::vector<float> glows;
    std::vector<float> glowSums;
};

} // namespace haylen::tools::model
