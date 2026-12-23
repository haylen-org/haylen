#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace haylen::procedural3d {

// Wears a grid of heights the way rain and gravity do, so smooth noise becomes ground with valleys, ridges and slopes of rubble, such as the heights of `terrain3d::Terrain3D`. The heights lie row by row from the smallest `z`, in meters. The same seed gives the same ground to the bit on every platform.
class Erosion3D final {
  public:
    // The samples along `x` and `z` and the meters between two of them.
    struct Grid {
        int width = 0;
        int depth = 0;
        float spacing = 1.0F;
    };

    // Drops of rain that run downhill, one after the other, and dry up over their `steps`. Each one takes ground where it runs fast, never below the place it runs down to, and leaves it where it slows down. The inertia, from 0 to 1, is how far a drop keeps its way instead of following the slope, the capacity how much ground a fast drop carries, erosion and deposition the shares of what it may take and must leave that it does at each step, and the radius, in samples, how wide a drop digs. A drop changes nothing within one radius of the sides of the grid, so its outer samples keep their heights and tiles of ground still meet.
    struct Rain {
        std::uint64_t seed = 0;
        int drops = 50000;
        int steps = 32;
        float inertia = 0.05F;
        float capacity = 2.0F;
        float erosion = 0.3F;
        float deposition = 0.2F;
        float gravity = 1.0F;
        int radius = 3;
    };

    // Ground that slides where it stands steeper than the angle of rest, in radians, which rounds cliffs into slopes of rubble. Each pass moves the share `rate` of what stands too steep.
    struct Slides {
        int passes = 20;
        float restAngle = 0.6F;
        float rate = 0.5F;
    };

    // What wears the ground, the rain before the slides, where nothing leaves a step out.
    struct Options {
        std::optional<Rain> rain{};
        std::optional<Slides> slides{};
    };

    // How many meters each sample lost and gained, such as to paint rock where the ground is worn and grass where it settled.
    struct Marks {
        std::vector<float> worn{};
        std::vector<float> settled{};
    };

    static constexpr std::size_t kMaxSamples = std::size_t{1} << 24;
    static constexpr int kMaxRadius = 16;

    // The most steps that all drops take together, and the most samples that all passes of the slides visit together, each of which bounds a call to a few seconds. A drop that digs wide holes takes longer for a step, so `getMaxRainSteps` lowers the first one for a wide radius.
    static constexpr double kMaxRainSteps = 67108864.0;
    static constexpr double kMaxSlideSamples = 536870912.0;

    // The farthest height from 0, in meters and in spacings, and the most capacity and gravity of the rain.
    static constexpr double kMaxHeight = 1e9;
    static constexpr float kMaxStrength = 1e6F;

    Erosion3D() = delete;

    // Changes the heights in place. Throws `std::invalid_argument` for a grid smaller than 2 by 2 samples or larger than `kMaxSamples`, more work than the rain or the slides take, another count of heights, a height farther from 0 than `kMaxHeight`, or a value out of its range, before it changes anything.
    static Marks erode(std::span<float> heights, const Grid& grid, const Options& options);

  private:
    class Drops;

    static void check(std::span<const float> heights, const Grid& grid);
    static void check(const Grid& grid, const Rain& rain);
    static void check(const Grid& grid, const Slides& slides);
    [[nodiscard]] static double getMaxRainSteps(int radius) noexcept;
    static void slide(std::span<float> heights, const Grid& grid, const Slides& slides);
};

} // namespace haylen::procedural3d
