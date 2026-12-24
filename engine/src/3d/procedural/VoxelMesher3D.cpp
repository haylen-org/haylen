#include "haylen/3d/procedural/VoxelMesher3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

namespace haylen::procedural3d {

// Walks the slices of the section along each axis. The faces of a slice that look the same way form a grid, whose equal neighbors join into rectangles.
class VoxelMesher3D::Builder final {
  public:
    Builder(const VoxelVolume3D::Section& value, const Options& chosen) : section(value), options(chosen), size{value.getSize().x, value.getSize().y, value.getSize().z} {
        hasColors = options.occlusion > 0.0F || std::ranges::any_of(options.kinds, [](const Kind& kind) { return kind.color != math::Color::white(); });
    }

    [[nodiscard]] Geometry3D build() {
        for (int axis = 0; axis < 3; ++axis) {
            columns = size[static_cast<std::size_t>((axis + 1) % 3)];
            rows = size[static_cast<std::size_t>((axis + 2) % 3)];
            faces.assign(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), Face{});
            for (const int side : {1, -1}) {
                for (int slice = 0; slice < size[static_cast<std::size_t>(axis)]; ++slice) {
                    findFaces(axis, side, slice);
                    addRectangles(axis, side, slice);
                }
            }
        }

        for (const auto& [material, indices] : groups) {
            geometry.groups.push_back({static_cast<std::uint32_t>(geometry.indices.size()), static_cast<std::uint32_t>(indices.size()), material});
            geometry.indices.insert(geometry.indices.end(), indices.begin(), indices.end());
        }

        return std::move(geometry);
    }

  private:
    using Block = VoxelVolume3D::Block;
    using Place = std::array<int, 3>;

    // The block of a face, air for no face, and how many blocks darken each of its corners, from 0 to 3, in the order of the corners of its rectangle.
    struct Face {
        Block block = VoxelVolume3D::kAir;
        std::array<std::uint8_t, 4> shades{};

        friend bool operator==(const Face&, const Face&) = default;
    };

    // The corners of a rectangle along the two axes of its slice, counter-clockwise seen from the end of the axis.
    static constexpr std::array<std::array<int, 2>, 4> kCorners{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};

    [[nodiscard]] Block getBlock(const Place& place) const noexcept {
        return section.getBlock(place[0], place[1], place[2]);
    }

    [[nodiscard]] bool isOpaque(Block block) const {
        return block != VoxelVolume3D::kAir && !getKind(block).isTransparent;
    }

    [[nodiscard]] const Kind& getKind(Block block) const {
        if (block > options.kinds.size()) {
            throw std::invalid_argument(std::format("The chunk holds the block {}, but the list of kinds describes only {}.", block, options.kinds.size()));
        }

        return options.kinds[block - 1U];
    }

    [[nodiscard]] std::size_t getIndex(int u, int v) const noexcept {
        return static_cast<std::size_t>(v) * static_cast<std::size_t>(columns) + static_cast<std::size_t>(u);
    }

    [[nodiscard]] static Place makePlace(int axis, int slice, int u, int v) noexcept {
        Place place{};
        place[static_cast<std::size_t>(axis)] = slice;
        place[static_cast<std::size_t>((axis + 1) % 3)] = u;
        place[static_cast<std::size_t>((axis + 2) % 3)] = v;
        return place;
    }

    void findFaces(int axis, int side, int slice) {
        for (int v = 0; v < rows; ++v) {
            for (int u = 0; u < columns; ++u) {
                Face& face = faces[getIndex(u, v)];
                face = {};
                const Block block = getBlock(makePlace(axis, slice, u, v));
                if (block == VoxelVolume3D::kAir) {
                    continue;
                }

                const Block front = getBlock(makePlace(axis, slice + side, u, v));
                if (front == block || isOpaque(front)) {
                    continue;
                }

                face.block = block;
                if (options.occlusion > 0.0F && !getKind(block).isTransparent) {
                    face.shades = findShades(axis, slice + side, u, v);
                }
            }
        }
    }

    // Two blocks at the sides of a corner close it, and the block between them no longer shows.
    [[nodiscard]] std::array<std::uint8_t, 4> findShades(int axis, int slice, int u, int v) const {
        std::array<std::uint8_t, 4> shades{};
        for (std::size_t corner = 0; corner < shades.size(); ++corner) {
            const int besideU = u + kCorners[corner][0] * 2 - 1;
            const int besideV = v + kCorners[corner][1] * 2 - 1;
            const int first = isOpaque(getBlock(makePlace(axis, slice, besideU, v))) ? 1 : 0;
            const int second = isOpaque(getBlock(makePlace(axis, slice, u, besideV))) ? 1 : 0;
            const int between = isOpaque(getBlock(makePlace(axis, slice, besideU, besideV))) ? 1 : 0;
            shades[corner] = static_cast<std::uint8_t>(first + second == 2 ? 3 : first + second + between);
        }

        return shades;
    }

    // A face joins its neighbor along an axis only where its shade does not change along it, since the corners of the rectangle alone keep their shades.
    void addRectangles(int axis, int side, int slice) {
        for (int v = 0; v < rows; ++v) {
            for (int u = 0; u < columns; ++u) {
                const Face face = faces[getIndex(u, v)];
                if (face.block == VoxelVolume3D::kAir) {
                    continue;
                }

                int width = 1;
                const bool isEvenAcross = face.shades[0] == face.shades[1] && face.shades[3] == face.shades[2];
                while (options.isMerged && isEvenAcross && u + width < columns && faces[getIndex(u + width, v)] == face) {
                    ++width;
                }

                int height = 1;
                const bool isEvenAlong = face.shades[0] == face.shades[3] && face.shades[1] == face.shades[2];
                while (options.isMerged && isEvenAlong && v + height < rows && hasRow(face, u, v + height, width)) {
                    ++height;
                }

                for (int row = v; row < v + height; ++row) {
                    std::fill_n(faces.begin() + static_cast<std::ptrdiff_t>(getIndex(u, row)), width, Face{});
                }
                addRectangle(axis, side, makePlace(axis, slice + (side > 0 ? 1 : 0), u, v), width, height, face);
            }
        }
    }

    [[nodiscard]] bool hasRow(const Face& face, int u, int v, int width) const noexcept {
        for (int column = u; column < u + width; ++column) {
            if (faces[getIndex(column, v)] != face) {
                return false;
            }
        }

        return true;
    }

    void addRectangle(int axis, int side, const Place& corner, int width, int height, const Face& face) {
        const Kind& kind = getKind(face.block);
        const auto first = static_cast<std::uint32_t>(geometry.positions.size());
        const Place normal = makePlace(axis, side, 0, 0);
        for (std::size_t index = 0; index < kCorners.size(); ++index) {
            Place place = corner;
            place[static_cast<std::size_t>((axis + 1) % 3)] += kCorners[index][0] * width;
            place[static_cast<std::size_t>((axis + 2) % 3)] += kCorners[index][1] * height;
            geometry.positions.push_back(section.getCorner(place[0], place[1], place[2]));
            geometry.normals.push_back(toVector(normal));
            geometry.uvs.push_back(findUv(axis, side, toVector(place)));
            if (hasColors) {
                const float light = 1.0F - options.occlusion * static_cast<float>(face.shades[index]) / 3.0F;
                geometry.colors.push_back({kind.color.r * light, kind.color.g * light, kind.color.b * light, kind.color.a});
            }
        }

        // The rectangle splits between its lighter corners, so a dark corner darkens its own triangle alone.
        const std::uint32_t start = face.shades[0] + face.shades[2] <= face.shades[1] + face.shades[3] ? 0 : 1;
        const std::uint32_t material = axis != 1 ? kind.side : (side > 0 ? kind.top : kind.bottom);
        std::vector<std::uint32_t>& indices = groups[material];
        for (const std::array<std::uint32_t, 3>& triangle : {std::array<std::uint32_t, 3>{0, 1, 2}, std::array<std::uint32_t, 3>{0, 2, 3}}) {
            std::array<std::uint32_t, 3> corners{first + (triangle[0] + start) % 4, first + (triangle[1] + start) % 4, first + (triangle[2] + start) % 4};
            if (side < 0) {
                std::swap(corners[1], corners[2]);
            }
            indices.insert(indices.end(), corners.begin(), corners.end());
        }
    }

    [[nodiscard]] static math::Vec3 toVector(const Place& place) noexcept {
        return {static_cast<float>(place[0]), static_cast<float>(place[1]), static_cast<float>(place[2])};
    }

    // The first row of a texture lies at the top of a side, and the pictures of opposite sides both read from left to right.
    [[nodiscard]] static math::Vec2 findUv(int axis, int side, math::Vec3 place) noexcept {
        const auto turn = static_cast<float>(side);
        if (axis == 1) {
            return {place.x, place.z * turn};
        }

        return axis == 0 ? math::Vec2{-place.z * turn, -place.y} : math::Vec2{place.x * turn, -place.y};
    }

    const VoxelVolume3D::Section& section;
    const Options& options;

    // The voxels along each axis, and those along the two axes of the slices of the current one.
    Place size;
    int columns = 0;
    int rows = 0;
    bool hasColors = false;
    std::vector<Face> faces{};
    std::map<std::uint32_t, std::vector<std::uint32_t>> groups{};
    Geometry3D geometry{};
};

Geometry3D VoxelMesher3D::build(const VoxelVolume3D::Section& section, const Options& options) {
    if (!(options.occlusion >= 0.0F && options.occlusion <= 1.0F)) {
        throw std::invalid_argument("The occlusion of the mesh of a voxel volume is a share of the light from 0 to 1.");
    }

    return Builder(section, options).build();
}

} // namespace haylen::procedural3d
