#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// What the simulation of a cloth reads of its mesh and never changes: a point for each place that vertices share, so a seam of the texture coordinates never opens, the links that hold each point, the triangles around it, and where each vertex finds its point.
class ClothShape3D final {
  public:
    // How a link holds a point: at the rest distance of a side of a triangle, at the one across two triangles, which resists folds, or within the length of the cloth between the point and a pinned one.
    enum class Hold : std::uint8_t {
        Side,
        Fold,
        Tether,
    };

    struct Point {
        math::Vec3 place{};
        bool pinned = false;
    };

    struct Link {
        std::uint32_t point = 0;
        Hold hold = Hold::Side;
        float length = 0.0F;
    };

    // The other two corners of a triangle around a point, in the order that keeps the front of the triangle.
    using Corner = std::array<std::uint32_t, 2>;

    // The point of a vertex, and its tangent as shares of the way to two other points, both 0 without a tangent.
    struct Vertex {
        std::uint32_t point = 0;
        Corner toward{};
        std::array<float, 2> shares{};
    };

    // The items of every point one after another, with where those of each point start and one more start past the last.
    template <typename Item> struct Lists {
        std::vector<std::uint32_t> starts{};
        std::vector<Item> items{};

        [[nodiscard]] std::span<const Item> get(std::size_t point) const noexcept {
            return std::span(items).subspan(starts[point], starts[point + 1] - starts[point]);
        }
    };

    // Pins the vertices, and those in the box. Throws `std::invalid_argument` for a mesh that does not hold together, as `MeshData3D::validate` does, and for a pinned vertex past the last one.
    ClothShape3D(const graphics3d::MeshData3D& data, std::span<const std::uint32_t> pinned, const std::optional<math::Box3D>& pinnedBox);

    [[nodiscard]] std::span<const Point> getPoints() const noexcept {
        return points;
    }
    [[nodiscard]] const Lists<Link>& getLinks() const noexcept {
        return links;
    }
    [[nodiscard]] const Lists<Corner>& getCorners() const noexcept {
        return corners;
    }
    [[nodiscard]] std::span<const Vertex> getVertices() const noexcept {
        return vertices;
    }

    // The farthest that a point gets from a pinned one along the cloth, or infinity where no pinned point holds one.
    [[nodiscard]] float getReach() const noexcept {
        return reach;
    }

    // The mean length of the sides of the triangles, or 0 without one.
    [[nodiscard]] float getSpacing() const noexcept {
        return spacing;
    }

  private:
    struct PointLink {
        std::uint32_t from = 0;
        Link link{};
    };

    // The side of a triangle, whose points go from the lower to the higher, with the point across it.
    struct Side {
        std::array<std::uint32_t, 2> ends{};
        std::uint32_t across = 0;
    };

    // The most pinned points that hold one point, and how much farther than the nearest one the others may lie, as a share.
    static constexpr std::size_t kMaxTethers = 4;
    static constexpr float kTetherSlack = 1.0e-3F;

    void weld(const graphics3d::MeshData3D& data);
    void addTriangles(const graphics3d::MeshData3D& data);
    void addSides(std::vector<Side> sides);
    void measureSpacing();
    void addTethers();
    void addTangents(const graphics3d::MeshData3D& data);
    [[nodiscard]] std::vector<float> measureDistances() const;
    [[nodiscard]] float getDistance(std::uint32_t first, std::uint32_t second) const noexcept;
    template <typename Item, typename Entry> void arrange(std::span<const Entry> entries, Item Entry::* item, Lists<Item>& lists) const;

    std::vector<Point> points;
    std::vector<Vertex> vertices;
    Lists<Link> links;
    Lists<Corner> corners;
    std::vector<PointLink> found;
    float reach = 0.0F;
    float spacing = 0.0F;
};

} // namespace haylen::particles3d
