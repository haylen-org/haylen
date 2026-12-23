#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "3d/graphics/WaterKit3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/WaveSpectrum3D.hpp"

namespace haylen::graphics3d {

// The short waves of the sea of a wind on the GPU, which `Water3D` keeps: three squares of water of different lengths that repeat, each with the waves of its own band of the spectrum, so no band shows its square. The compute programs of `WaterKit3D` sum the waves of every square by the fast Fourier transform into images with all their mip levels, how far the water moves, now and in the step before, and its slopes with the sharpness of its crests and their mean square, by which far water that shows no wave still spreads its highlights.
class WaterDetail3D final {
  public:
    static constexpr std::size_t kCascades = 3;

    // The squares hold as many texels along a side as the count says, 64, 128 or 256.
    WaterDetail3D(WaterKit3D& sharedKit, int side);
    ~WaterDetail3D();

    WaterDetail3D(const WaterDetail3D&) = delete;
    WaterDetail3D& operator=(const WaterDetail3D&) = delete;

    // Takes the short waves of another sea, whose foam starts anew.
    void setSpectrum(const math::WaveSpectrum3D& value);

    // Runs the programs that move the waves to the time in seconds, and nothing while the time stands still. The foam of each crest fades to a third of itself in its life in seconds.
    void advance(double time, float foamLife);

    // Whether the images hold the waves, which they do from the first advance on.
    [[nodiscard]] bool isStarted() const noexcept {
        return started;
    }

    // The length of each square in meters.
    [[nodiscard]] const std::array<float, kCascades>& getLengths() const noexcept {
        return lengths;
    }

    // How far the water moves in a layer for each square, from the layer of the first square of the waves now and of those in the frame before, and its slopes.
    [[nodiscard]] const graphics::Texture& getDisplacement() const noexcept {
        return displacement;
    }
    [[nodiscard]] int getLayer() const noexcept {
        return current * static_cast<int>(kCascades);
    }
    [[nodiscard]] int getLayerBefore() const noexcept {
        return before * static_cast<int>(kCascades);
    }
    [[nodiscard]] const graphics::Texture& getSlopes() const noexcept {
        return slopes;
    }

  private:
    // The block `waterwaves3d_step` of the programs.
    struct Block {
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> strides{};
        std::array<float, 4> time{};
        std::array<float, 4> sea{};
        std::array<float, 4> wind{};
        std::array<std::array<float, 4>, kCascades> cascades{};
        std::array<std::int32_t, 4> levels{};
    };

    // The period in seconds after which every wave repeats, which no eye finds.
    static constexpr double kPeriod = 256.0;

    // Each square holds waves from twelve along its side up to this share of those that its texels hold, where the next square starts, and the longest square spans at least so many meters.
    static constexpr float kLongestWaves = 12.0F;
    static constexpr float kShortestShare = 0.85F;
    static constexpr float kShortestSquare = 10.0F;

    [[nodiscard]] graphics::Texture makeImage(std::size_t layers) const;
    [[nodiscard]] Block makeBlock() const;
    [[nodiscard]] graphics::ComputeProgram::Resource writeBlock(const Block& block) const;
    [[nodiscard]] int getGroups(int texels) const noexcept;
    void transform(Block& block) const;
    void reduce(Block& block, const graphics::ComputeProgram::Resource& waves) const;

    WaterKit3D& kit;
    int size = 0;
    int steps = 0;
    std::optional<math::WaveSpectrum3D> spectrum;
    std::array<float, kCascades> lengths{};
    graphics::Buffer seeds;
    graphics::Buffer values;
    graphics::Buffer foam;
    graphics::Texture displacement;
    graphics::Texture slopes;
    int current = 0;
    int before = 0;
    double shown = 0.0;
    bool seeded = false;
    bool started = false;
    core::LifetimeSource following;
};

} // namespace haylen::graphics3d
