#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::bench {

class BenchmarkFrames;

// Measures the rays that compute programs follow through a world of 3D, as path tracing follows its paths: how many the GPU follows in a second, what the first tree over the world takes to stand, and what each new one takes while the world moves. The world is a room of 256 statues of 200 thousand triangles, so every ray meets a surface.
class BenchmarkRays final {
  public:
    BenchmarkRays(core::Engine& measured, BenchmarkFrames& rows) noexcept;

    // Prints the rows, or why the device has none.
    void measure();

  private:
    class Room;

    static constexpr std::size_t kSide = 1024;
    static constexpr std::size_t kRays = kSide * kSide;

    // Two vectors for each ray: its origin with the farthest distance that it goes, in lengths of its direction, and its direction.
    using Rays = std::vector<math::Vec4>;

    [[nodiscard]] static std::array<graphics3d::MeshData3D, 2> makeStatues();

    // The rays of a camera over a square image, those of neighboring pixels next to each other, as a program that shades a screen in tiles follows them.
    [[nodiscard]] static Rays makeCameraRays();

    // Rays from points of the whole floor, each in a direction of its own, as light that a rough surface scatters.
    [[nodiscard]] static Rays makeScatteredRays();

    // Rays from points of the whole floor to points of a lamp under the ceiling, which end short of it.
    [[nodiscard]] static Rays makeLampRays();

    // Plays frames of the room until it ended what they measure. Returns whether it did in time.
    [[nodiscard]] bool play(const std::shared_ptr<Room>& room, void (Room::*step)(), bool (Room::*hasEnded)() const);
    void measureRays(const std::shared_ptr<Room>& room, std::string_view name, const Rays& rays, std::string_view program);

    core::Engine& engine;
    BenchmarkFrames& frames;
};

} // namespace haylen::bench
