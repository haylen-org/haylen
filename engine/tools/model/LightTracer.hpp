#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/BakeScene.hpp"
#include "model/SampleSequence.hpp"

namespace haylen::tools::model {

// Follows the light of a scene back from a point of a surface to where it comes from: the lights, the surfaces that glow and the sky, straight and over as many bounces as the bake asks for. Each surface scatters light evenly, in its base color. Every sample draws both a direction of the surface and a point of what gives light off, and each counts by how likely the other one was to find the same light, so neither a small lamp nor a bright sky leaves noise. One tracer serves every thread.
class LightTracer final {
  public:
    // What a point gathers: its illuminance in the units of the light, the variance of the luminance of that mean, and the share of its rays that first meet the back of a surface that shows none, which tells a point inside a wall.
    struct Gathered {
        math::Vec3 light{};

        // The mean of the directions that the light comes from, each times the luminance that it brings to a surface that faces it, with the mean of those luminances in the fourth number.
        math::Vec4 directions{};
        float variance = 0.0F;
        float inside = 0.0F;
    };

    // The scene outlives the tracer.
    LightTracer(const BakeScene& bakeScene, std::uint32_t sampleCount, int bounceCount) noexcept : scene(bakeScene), samples(sampleCount), bounces(bounceCount) {}

    // Gathers the light of a point of a surface that faces along the normal, whose flat side faces along another one, by the samples of a seed.
    [[nodiscard]] Gathered gather(math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed) const;

    // How much of the direct light of one light reaches a point: the luminance that arrives, and the one that would arrive with nothing in its way.
    struct Reached {
        float light = 0.0F;
        float whole = 0.0F;
    };

    [[nodiscard]] Reached reach(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed) const;

  private:
    // The parts that the samples of a point split into, whose means tell the noise that is left.
    static constexpr std::uint32_t kBatches = 16;

    // From this bounce on a path ends at random, as often as the surfaces took its light.
    static constexpr int kSureBounces = 3;

    // A direction that a surface faces the light under by less than this counts as this, since the share that a surface takes of it says little of how bright it is.
    static constexpr float kLeastFacing = 0.05F;

    // Light that arrives at a point, as the illuminance of its surface, and the direction that it comes from.
    struct Arrival {
        math::Vec3 light{};
        math::Vec3 direction{};
    };

    // The light of one path with the directions that it reaches its first point from, and whether its first ray met the inside of a surface.
    struct Path {
        math::Vec3 light{};
        math::Vec4 directions{};
        bool inside = false;
    };

    [[nodiscard]] Path follow(math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed, std::uint32_t sample) const;

    // Adds light to a path whose first point has a surface that faces along the normal.
    static void add(Path& path, const Arrival& arrival, math::Vec3 normal);

    // The light of one point of a light, of a surface that glows and of the sky each, where the first point of a path leaves out the direct light of the mixed lights.
    [[nodiscard]] std::array<Arrival, 3> gatherDirect(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool first) const;
    [[nodiscard]] Arrival gatherLights(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool first) const;
    [[nodiscard]] Arrival gatherGlow(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const;
    [[nodiscard]] Arrival gatherSky(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const;

    // How bright a light could be at a point, by which the paths choose the light that they ask.
    [[nodiscard]] static float weighLight(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal);

    const BakeScene& scene;
    std::uint32_t samples = 0;
    int bounces = 0;
};

} // namespace haylen::tools::model
