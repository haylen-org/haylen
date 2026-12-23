#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Vec3.hpp"
#include "model/BakeScene.hpp"
#include "model/LightTracer.hpp"
#include "model/LightmapRegion.hpp"
#include "model/ProbeRooms.hpp"

namespace haylen::tools::model {

// Bakes the light for what moves through a scene and for what mirrors it: a grid of light probes in each room, which hold the light that reaches their places from every side, and a cube of what each room looks like from a clear place in it. The light is the same for any count of threads.
class ProbeBaker final {
  public:
    // What to bake in each room, with the distance between two probes of a grid in meters, the pixels along each side of a face of a cube, and the samples of a pixel and the bounces of the light, as for a texel of a lightmap.
    struct Options {
        bool lightProbes = false;
        bool reflections = false;
        float spacing = 1.5F;
        int resolution = 128;
        std::uint32_t samples = 256;
        std::uint32_t bounces = 8;
        unsigned threads = 1;
    };

    // The probes of a room in the order of `lighting3d::LightProbes3D`, with a weight of 0 for each one inside a wall.
    struct Grid {
        ProbeRooms::Room room{};
        std::array<int, 3> counts{};
        std::vector<lighting3d::LightHarmonics3D> harmonics{};
        std::vector<float> weights{};
    };

    // The faces of the cube of a room as PNG images in RGBD, in the order of `gltf::Node::ReflectionProbe`, whose light the intensity scales.
    struct Reflection {
        ProbeRooms::Room room{};
        std::array<std::vector<std::uint8_t>, 6> faces{};
        int resolution = 0;
        float intensity = 1.0F;
    };

    struct Result {
        std::vector<Grid> grids{};
        std::vector<Reflection> reflections{};
    };

    // The scene and the rooms outlive the baker. Throws `std::invalid_argument` with a sentence that names the file for a room that takes more probes than a grid holds.
    ProbeBaker(const BakeScene& bakeScene, std::span<const ProbeRooms::Room> bakeRooms, const Options& bakeOptions, std::string_view file);

    // How long the bake takes, in texels of a lightmap that take as long.
    [[nodiscard]] std::size_t getWork() const noexcept;

    // Hands the listener each part of the work as it ends, on the thread of the caller.
    [[nodiscard]] Result bake(const std::function<void(std::size_t work)>& finished) const;

  private:
    // The samples of a probe for each sample of a texel, since what moves takes the light of eight probes and no filter smooths them.
    static constexpr std::uint32_t kProbeSamples = 16;

    // How far the distance between two probes may pass the spacing, as a share of it.
    static constexpr float kSpacingSlack = 0.01F;

    // How far the outer probes of a grid gather their light from its faces, which lie on the walls, in meters and as a share of the distance between two probes.
    static constexpr float kInset = 0.1F;
    static constexpr float kInsetShare = 0.25F;

    // A camera at the eye that sees a face of the cube.
    struct View {
        math::Vec3 forward{};
        math::Vec3 up{};
    };

    static constexpr std::array<View, 6> kViews{{{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {{-1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, {{0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}}, {{0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}, {{0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F}}, {{0.0F, 0.0F, -1.0F}, {0.0F, 1.0F, 0.0F}}}};

    [[nodiscard]] std::array<int, 3> getCounts(const ProbeRooms::Room& room) const noexcept;

    // The seeds count the probes and the pixels of the rooms before this one.
    [[nodiscard]] Grid bakeGrid(const ProbeRooms::Room& room, std::uint32_t seed, const std::function<void(std::size_t work)>& finished) const;
    [[nodiscard]] math::Vec3 getPlace(const Grid& grid, std::size_t probe) const noexcept;
    [[nodiscard]] Reflection bakeReflection(const ProbeRooms::Room& room, std::uint32_t seed, const std::function<void(std::size_t work)>& finished) const;
    [[nodiscard]] LightmapRegion bakeFace(const ProbeRooms::Room& room, const View& view, std::uint32_t seed) const;

    // Tells the filter what the middle of a pixel sees: the normal of its surface with the material in place of the chart, or the sky.
    void describePixel(LightmapRegion& region, std::size_t pixel, math::Vec3 eye, math::Vec3 direction) const;

    // The light over the scale as RGBD, the color in the curve of sRGB over the alpha.
    [[nodiscard]] static graphics::Image encode(const LightmapRegion& region, float scale);

    const BakeScene& scene;
    std::span<const ProbeRooms::Room> rooms;
    Options options{};
    LightTracer probeTracer;
    LightTracer pixelTracer;
};

} // namespace haylen::tools::model
