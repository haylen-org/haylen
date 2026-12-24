#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "3d/particles/ClothSettings3D.hpp"
#include "3d/particles/ClothShape3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::particles3d {

// The simulation of a cloth on the CPU, by positions and constraints. The compute programs of the package `cloth3d` do the same with the same numbers. Every pass moves each point by what the links around it ask for where the pass before it left the others, so the points move at once on many threads and in one order on every machine.
class ClothSolver3D final {
  public:
    // The most points that one point keeps its distance from in a step.
    static constexpr std::size_t kMaxNear = 32;

    struct Point {
        math::Vec3 place{};
        math::Vec3 before{};
        math::Vec3 speed{};
        math::Vec3 normal{};
        bool held = false;
    };

    explicit ClothSolver3D(ClothShape3D source) noexcept : shape(std::move(source)) {}

    // Puts every point at rest at the pose of the settings.
    void restart(const ClothSettings3D& settings);

    // Finds the points that may meet in the parts of the next step, for a cloth that keeps a distance from itself.
    void findNear(const ClothSettings3D& settings, core::JobSystem& jobs);

    // Moves the points by one part of a step.
    void step(const ClothSettings3D& settings, core::JobSystem& jobs);

    // Turns the normal of each point to the triangles around it, which the wind of the next step and the surface read.
    void updateNormals(core::JobSystem& jobs);

    // Writes the vertices where the points stand after they went on at their speeds for the seconds, and the held ones at the pose of the settings.
    void show(const ClothSettings3D& settings, float lead, core::JobSystem& jobs, graphics3d::MeshData3D& data) const;

    [[nodiscard]] const ClothShape3D& getShape() const noexcept {
        return shape;
    }
    [[nodiscard]] std::span<const Point> getPoints() const noexcept {
        return points;
    }

  private:
    // The points that one job takes.
    static constexpr std::size_t kGrain = 256;

    // How far the mean of what the sides around a point ask for moves it, since the points around it move only half of the way each.
    static constexpr float kRelaxation = 1.6F;

    // The length under which two points share a place and have no direction between them.
    static constexpr float kSamePlace = 1.0e-6F;

    // The points that may meet in a step lie within this many of the distances that the cloth keeps, each cell spans twice that reach, so eight cells hold every point within reach of one, and each point holds the first ones of them.
    static constexpr float kNearReach = 1.5F;
    static constexpr float kCellReach = 2.0F;

    // Points closer in the mesh than this many distances never push each other, so a cloth at rest keeps its shape.
    static constexpr float kRestReach = 1.5F;

    // The farthest cell from the zero of the world along an axis, whose number an integer still holds.
    static constexpr float kFarthestCell = 1.0e9F;

    // The turns of the three waves of the gusts for one turn of the slowest one.
    static constexpr float kSideWave = 1.0F;
    static constexpr float kUpWave = 1.7F;
    static constexpr float kAlongWave = 0.6F;

    // A point in the order of the buckets with its place, so a look into a bucket reads one stretch of memory.
    struct Sorted {
        math::Vec3 place{};
        std::uint32_t point = 0;
    };

    // The number of a cell along each axis.
    using Cell = std::array<std::int32_t, 3>;

    // Where the pose of the settings puts a point of the shape.
    [[nodiscard]] math::Vec3 getPosed(const ClothSettings3D& settings, std::size_t index) const noexcept;
    [[nodiscard]] static math::Vec3 getWind(const ClothSettings3D& settings, math::Vec3 place) noexcept;
    void predict(const ClothSettings3D& settings, std::size_t index);
    void listNear(const ClothSettings3D& settings, std::size_t index);
    [[nodiscard]] math::Vec3 separate(const ClothSettings3D& settings, std::size_t index) const noexcept;
    void move(core::JobSystem& jobs);
    [[nodiscard]] static Cell getCell(math::Vec3 place, float size) noexcept;
    [[nodiscard]] std::uint32_t getBucket(const Cell& cell) const noexcept;
    [[nodiscard]] math::Vec3 solve(const ClothSettings3D& settings, std::size_t index) const noexcept;
    static void settle(const ClothSettings3D& settings, Point& point);
    static void touch(const ClothSettings3D& settings, math::Vec3 normal, float depth, math::Vec3 surfaceSpeed, Point& point) noexcept;
    static void touchWalls(const ClothSettings3D& settings, math::Vec3 axis, float low, float high, Point& point) noexcept;

    ClothShape3D shape;
    std::vector<Point> points;
    std::vector<math::Vec3> moved;

    // The bucket of each point, where the points of each bucket start in their order, and the points near each point with their count.
    std::vector<std::uint32_t> buckets;
    std::vector<std::uint32_t> starts;
    std::vector<Sorted> order;
    std::vector<std::uint32_t> neighbors;
    std::vector<std::uint32_t> neighborCounts;

    // Whether any two points may meet in the parts of this step.
    bool meets = false;
};

} // namespace haylen::particles3d
