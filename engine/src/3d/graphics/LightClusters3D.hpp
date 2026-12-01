#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The clusters of the lights of a view: a grid of tiles across the image of the view by slices of depth that grow with the distance from the camera, each holding the positional lights whose spheres of light reach it, so a surface lights itself only with the lights of its cluster. The grid lies in two small images that the mesh program reads: the table of the clusters, one texel of four bytes each, the first light of the cluster in the list in the first three and its count in the fourth, and the list of the lights, one byte for each light, which grows by whole rows while the lists outgrow it. Every method reads only the clusters it builds, so the views build theirs on the job system side by side.
class LightClusters3D final {
  public:
    static constexpr int kColumns = 16;
    static constexpr int kRows = 9;
    static constexpr int kSlices = 24;
    static constexpr int kCellCount = kColumns * kRows * kSlices;

    // The widths of the images of the table and of the list, in texels.
    static constexpr int kTableWidth = 64;
    static constexpr int kTableHeight = (kCellCount + kTableWidth - 1) / kTableWidth;
    static constexpr int kListWidth = 256;

    // What the view looks through: the matrices of the camera, its near plane, the size of its image in pixels and whether the rows of the image run from the bottom, as on OpenGL.
    struct Frame {
        math::Mat4 view;
        math::Mat4 projection;
        float nearPlane = 0.1F;
        int width = 1;
        int height = 1;
        bool rowsFromBottom = false;

        [[nodiscard]] bool operator==(const Frame&) const noexcept = default;
    };

    // A light with a position, its sphere of light and its place in the lights block of the view.
    struct Light {
        math::Vec3 position;
        float range = 0.0F;
        std::uint8_t index = 0;

        [[nodiscard]] bool operator==(const Light&) const noexcept = default;
    };

    // Lists every light in each cluster that its sphere reaches. The list keeps its storage, so a frame that lists no more than an earlier one allocates nothing, and a build of the same frame and lights as the one before it keeps what that one listed.
    void build(const Frame& frame, std::span<const Light> lights);

    // Whether the last build changed the table or the list, which their images then take again.
    [[nodiscard]] bool isChanged() const noexcept;

    // The settings of the grid that the mesh program reads: the size of a tile in pixels, the height of the image and 1 when its rows run from the bottom, and the near distance, the scale of the slices and the far distance past which no light reaches.
    [[nodiscard]] std::array<float, 4> getTiles() const noexcept;
    [[nodiscard]] std::array<float, 4> getSlices() const noexcept;

    // The cluster that a point of the image at a depth falls in, with the column counted from the left and the row from the top, or none beyond the far distance.
    [[nodiscard]] int getCell(float x, float y, float depth) const noexcept;

    // The lights of a cluster, by their places in the lights block.
    [[nodiscard]] std::span<const std::uint8_t> getLights(int cell) const noexcept;

    // The pixels of the table and of the list for their images, the list in whole rows.
    [[nodiscard]] std::span<const std::byte> getTable() const noexcept;
    [[nodiscard]] std::span<const std::byte> getList() const noexcept;
    [[nodiscard]] int getListRows() const noexcept;

  private:
    struct Span {
        int first = 0;
        int last = -1;
    };

    // The ranges of columns, rows and slices that the sphere of a light reaches, or an empty range of slices for one that the view does not reach.
    struct Reach {
        Span columns;
        Span rows;
        Span slices;
    };

    [[nodiscard]] Reach reach(const Light& light) const noexcept;
    [[nodiscard]] int getSlice(float depth) const noexcept;
    void addToCells(const Reach& range, std::uint8_t index, bool filling) noexcept;

    Frame current;
    std::vector<Light> built;
    bool changed = false;
    bool hasBuilt = false;
    int tileWidth = 1;
    int tileHeight = 1;
    float farDistance = 1.0F;
    float sliceScale = 0.0F;
    std::vector<Reach> reaches;
    std::array<std::uint32_t, kCellCount> offsets{};
    std::array<std::uint8_t, kCellCount> counts{};
    std::vector<std::uint8_t> lists;
    int listRows = 1;
    std::array<std::byte, static_cast<std::size_t>(kTableWidth) * kTableHeight * 4> table{};
};

} // namespace haylen::graphics3d
