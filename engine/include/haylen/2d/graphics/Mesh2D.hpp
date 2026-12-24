#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// Triangles of a texture kept between draws, whose vertices change in place, such as cloth, jelly, a flag or a surface bent every frame, so a deformation moves the vertices in one call instead of building the mesh again.
class Mesh2D final {
  public:
    // Throws `std::invalid_argument` for a count of indices that is not a multiple of three or an index past the last vertex.
    Mesh2D(graphics::Texture image, std::vector<MeshVertex2D> points, std::vector<std::uint32_t> triangles);

    // A grid of cells over the area, whose texture coordinates cover the source region of the texture or the whole texture, the start of a free-form deformation. Throws `std::invalid_argument` for fewer than one column or row or more than `kMaxGridCells` cells.
    [[nodiscard]] static Mesh2D grid(graphics::Texture image, int columns, int rows, const math::Rect2D& area, std::optional<math::Rect2D> source = std::nullopt);

    static constexpr int kMaxGridCells = 1 << 20;

    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }
    void setTexture(graphics::Texture value) {
        texture = std::move(value);
    }
    [[nodiscard]] std::span<MeshVertex2D> getVertices() noexcept {
        return vertices;
    }
    [[nodiscard]] std::span<const MeshVertex2D> getVertices() const noexcept {
        return vertices;
    }
    [[nodiscard]] std::span<const std::uint32_t> getIndices() const noexcept {
        return indices;
    }
    void setIndices(std::vector<std::uint32_t> value);

    // Moves the vertices from `first` on to the x and y pairs of the values, and copies their positions into the values, which deform a mesh or read its rest pose in one call. Throws `std::out_of_range` for pairs past the last vertex.
    void setPositions(std::span<const float> values, std::size_t first = 0);
    void readPositions(std::span<float> values, std::size_t first = 0) const;

    // Returns the rectangle around every vertex.
    [[nodiscard]] math::Rect2D getBounds() const noexcept;

    // Throws `std::invalid_argument` for a count of indices that is not a multiple of three or an index past the last of the vertices.
    static void checkIndices(std::size_t vertexCount, std::span<const std::uint32_t> triangles);

  private:
    void checkPairs(std::size_t count, std::size_t first) const;

    graphics::Texture texture;
    std::vector<MeshVertex2D> vertices;
    std::vector<std::uint32_t> indices;
};

} // namespace haylen::graphics2d
