#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/math/Quat.hpp"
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

    // The share of the rays of a point that first meet the back of a surface from which on the point lies inside a wall.
    static constexpr float kInside = 0.5F;

    // The scene outlives the tracer.
    LightTracer(const BakeScene& bakeScene, std::uint32_t sampleCount, int bounceCount) noexcept : scene(bakeScene), samples(sampleCount), bounces(bounceCount) {}

    // Gathers the light of a point of a surface that faces along the normal, whose flat side faces along another one, by the samples of a seed.
    [[nodiscard]] Gathered gather(math::Vec3 point, math::Vec3 normal, math::Vec3 flat, std::uint32_t seed) const;

    // What reaches a place in the air from every side: the light as harmonics, and the share of its rays that first meet the back of a surface that shows none.
    struct Around {
        lighting3d::LightHarmonics3D harmonics{};
        float inside = 0.0F;
    };

    // Gathers the light of a place in the air along the axes that the rotation turns, without the direct light of the mixed lights, which the app draws.
    [[nodiscard]] Around gatherAround(math::Vec3 place, const math::Quat& rotation, std::uint32_t seed) const;

    // A part of a view, such as a pixel, as the direction of its corner and the two sides that lead from there.
    struct Window {
        math::Vec3 corner{};
        math::Vec3 across{};
        math::Vec3 down{};
    };

    // The mean light that an eye sees through a window, with the direct light of every light on what it sees, as `gather` returns it.
    [[nodiscard]] Gathered see(math::Vec3 eye, const Window& window, std::uint32_t seed) const;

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

    // The steradians that a ray stands for that a surface scatters light along.
    static constexpr float kScattered = 0.01F;

    // Adds up the light of the samples of a point in the parts that they split into.
    class Tally final {
      public:
        explicit Tally(std::uint32_t sampleCount) noexcept : samples(sampleCount) {}

        void add(std::uint32_t sample, math::Vec3 light) noexcept;
        [[nodiscard]] math::Vec3 getLight() const noexcept;

        // The variance of the luminance of the mean.
        [[nodiscard]] float getVariance() const noexcept;

      private:
        std::uint32_t samples = 0;
        std::array<double, 3> sum{};
        std::array<double, kBatches> batches{};
    };

    // Light that arrives at a point, as the illuminance of its surface, and the direction that it comes from.
    struct Arrival {
        math::Vec3 light{};
        math::Vec3 direction{};
    };

    // Where a path starts: the point that its rays leave from, the normal of the surface there, and whether the direct light of the mixed lights counts.
    struct Start {
        math::Vec3 origin{};
        math::Vec3 normal{};
        bool mixed = false;
    };

    // Follows the path of a sample and hands the listener each light that it brings to its start as an `Arrival`. Returns whether the first ray met the inside of a surface.
    template <typename Listener> bool follow(const Start& start, std::uint32_t seed, std::uint32_t sample, const Listener& hear) const;

    // The light of one point of a light, of a surface that glows and of the sky each, with or without the direct light of the mixed lights.
    [[nodiscard]] std::array<Arrival, 3> gatherDirect(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool withMixed) const;
    [[nodiscard]] Arrival gatherLights(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance, bool withMixed) const;
    [[nodiscard]] Arrival gatherGlow(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const;
    [[nodiscard]] Arrival gatherSky(math::Vec3 point, math::Vec3 normal, SampleSequence& numbers, std::uint32_t chance) const;

    // How bright a light could be at a point, by which the paths choose the light that they ask.
    [[nodiscard]] static float weighLight(const lighting3d::Light3D& light, math::Vec3 point, math::Vec3 normal);

    const BakeScene& scene;
    std::uint32_t samples = 0;
    int bounces = 0;
};

} // namespace haylen::tools::model
