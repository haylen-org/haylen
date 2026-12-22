#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The clusters of the lights of a view: a grid of tiles across the image of the view by slices of depth that grow with the distance from the camera, each holding the positional lights whose spheres of light reach it, so a surface lights itself only with the lights of its cluster. The grid lies in words of 32 bits, which the mesh program reads from a storage buffer or from the texels of four bytes of a data image: the table of the clusters first, two words for each, the first of its lights in the list and their count, and then the list of the lights, each the place of a light in the lights of the view in 16 bits, two to a word. The words fill whole rows of `kWidth`, which grow while the lists outgrow them. A device with compute lists the lights on the GPU instead, from the boxes of clusters that `plan` finds for the lights, into the same words. Every method reads only the clusters it builds, so the views build theirs on the job system side by side.
class LightClusters3D final {
  public:
    static constexpr int kColumns = 16;
    static constexpr int kRows = 9;
    static constexpr int kSlices = 24;
    static constexpr int kCellCount = kColumns * kRows * kSlices;

    // The words of a row, the texels of a row of the data image, and the words of the table, which the list follows.
    static constexpr int kWidth = 1024;
    static constexpr int kTableWords = kCellCount * 2;

    // What the view looks through: the matrices of the camera, its near plane and the size of its image in pixels.
    struct Frame {
        math::Mat4 view;
        math::Mat4 projection;
        float nearPlane = 0.1F;
        int width = 1;
        int height = 1;

        [[nodiscard]] bool operator==(const Frame&) const noexcept = default;
    };

    // A light with a position, its sphere of light and its place in the lights block of the view.
    struct Light {
        math::Vec3 position;
        float range = 0.0F;
        std::uint16_t index = 0;

        [[nodiscard]] bool operator==(const Light&) const noexcept = default;
    };

    // Lists every light in each cluster that its sphere reaches. The list keeps its storage, so a frame that lists no more than an earlier one allocates nothing, and a build of the same frame and lights as the one before it keeps what that one listed.
    void build(const Frame& frame, std::span<const Light> lights);

    // Finds the box of clusters that the sphere of each light reaches, the settings of the grid and the rows of the words, without listing the lights, which compute programs then list from the boxes on the GPU. A plan of the same frame and lights as the build or the plan before it keeps what that one found.
    void plan(const Frame& frame, std::span<const Light> lights);

    // Whether the last build or plan changed the table or the list, which their images or buffers then take again.
    [[nodiscard]] bool isChanged() const noexcept;

    // The boxes of the lights that reach the view, in the order of the lights, two words each: the first and the last column and row, a byte each from the lowest, then the first and the last slice, a byte each from the lowest, and the place of the light in the lights of the view in the upper half.
    [[nodiscard]] std::span<const std::uint32_t> getBoxes() const noexcept;

    // The words of the list after the table, two places of lights to a word.
    [[nodiscard]] int getListWords() const noexcept;

    // The settings of the grid that the mesh program reads: the size of a tile in pixels, and the near distance, the scale of the slices and the far distance past which no light reaches.
    [[nodiscard]] std::array<float, 4> getTiles() const noexcept;
    [[nodiscard]] std::array<float, 4> getSlices() const noexcept;

    // The cluster that a point of the image at a depth falls in, with the column counted from the left and the row from the top, or none beyond the far distance.
    [[nodiscard]] int getCell(float x, float y, float depth) const noexcept;

    // The lights of a cluster, by their places in the lights of the view.
    [[nodiscard]] std::span<const std::uint16_t> getLights(int cell) const noexcept;

    // The words of the table and the list in whole rows, as bytes and as their halves of 16 bits, the lower half of each word first, and the count of the rows.
    [[nodiscard]] std::span<const std::byte> getWords() const noexcept;
    [[nodiscard]] std::span<const std::uint16_t> getHalves() const noexcept;
    [[nodiscard]] int getRows() const noexcept;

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

    [[nodiscard]] bool find(const Frame& frame, std::span<const Light> lights);
    [[nodiscard]] Reach reach(const Light& light) const noexcept;
    [[nodiscard]] int getSlice(float depth) const noexcept;
    void addToCells(const Reach& range, std::uint16_t index, bool filling) noexcept;

    Frame current;
    std::vector<Light> built;
    bool changed = false;
    bool hasBuilt = false;
    bool listed = false;
    int tileWidth = 1;
    int tileHeight = 1;
    float farDistance = 1.0F;
    float sliceScale = 0.0F;
    std::vector<Reach> reaches;
    std::vector<std::uint32_t> boxes;
    std::uint32_t total = 0;
    std::array<std::uint32_t, kCellCount> offsets{};
    std::array<std::uint32_t, kCellCount> counts{};

    // The words as halves of 16 bits, the lower half of each word first, as the graphics APIs read the words in memory.
    std::vector<std::uint16_t> halves;
    int rows = 1;
};

} // namespace haylen::graphics3d
