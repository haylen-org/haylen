#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/StaticSpriteBatch2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class Renderer2D;

// A grid of cells built from code, such as a generated dungeon or a streamed world, that bakes into static batches by chunks of cells and draws them row by row from the top. Each cell shows a frame, a region of one of the textures of the layer, by its id, where 0 is empty. Chunks live in a hash map, so negative cells and sparse areas cost nothing where nothing was set, a chunk bakes again only on its first draw after one of its cells changed, and a draw leaves out the chunks outside the area the canvas shows.
class TileLayer2D final {
  public:
    struct Frame {
        std::size_t texture = 0;
        math::Rect2D source{};
        math::Vec2 offset{};

        // The size the frame draws at, or the size of its source on an axis that is zero.
        math::Vec2 size{};
    };

    struct Options {
        math::Vec2 cellSize{32.0F, 32.0F};
        int chunkSize = 32;
    };

    static constexpr int kMaxFrame = 1 << 20;
    static constexpr int kMaxChunkSize = 256;

    // Throws `std::invalid_argument` without textures, or for a cell size that is not positive and finite or a chunk size outside 1 to `kMaxChunkSize`.
    TileLayer2D(std::vector<graphics::Texture> images, Options value);

    // Defines or redefines a frame from 1 to `kMaxFrame`, and the cells that show it bake again. Throws `std::invalid_argument` for another id, a texture that the layer lacks, a source without a size and numbers that are not finite.
    void defineFrame(int id, const Frame& frame);
    void setCell(int column, int row, int frame);

    // Sets the cells of a rectangle from rows of `width` frame ids, which changes each chunk it touches once. Throws `std::invalid_argument` for ids that are not whole numbers from 0 to `kMaxFrame`, for frames that were never defined and for a rectangle that reaches past the last cell of a 32-bit integer, and then changes no cell.
    void setCells(int column, int row, int width, std::span<const float> ids);
    [[nodiscard]] int getCell(int column, int row) const noexcept;
    void clear() noexcept;

    // Draws the chunks in view, shifted by an offset in world units, which also gives parallax.
    void draw(Renderer2D& renderer, const DrawOrder2D& order = {}, math::Vec2 offset = {});

    [[nodiscard]] std::size_t getChunkCount() const noexcept {
        return chunks.size();
    }
    [[nodiscard]] std::size_t getBatchCount() const noexcept;
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    struct Chunk {
        std::vector<std::int32_t> cells;
        std::vector<StaticSpriteBatch2D> batches{};
        std::size_t filled = 0;
        bool stale = true;
    };

    // Where a cell lies: the key of its chunk and its index among the cells of the chunk.
    struct Place {
        std::uint64_t chunk = 0;
        std::size_t cell = 0;
    };

    [[nodiscard]] static std::uint64_t keyOf(int column, int row) noexcept;
    [[nodiscard]] static std::int32_t columnOf(std::uint64_t key) noexcept;
    [[nodiscard]] static std::int32_t rowOf(std::uint64_t key) noexcept;
    [[nodiscard]] static std::int64_t floorDivide(std::int64_t value, std::int64_t divisor) noexcept;
    [[nodiscard]] static bool drawsBefore(std::uint64_t lhs, std::uint64_t rhs) noexcept;
    [[nodiscard]] static math::Vec2 sizeOf(const Frame& frame) noexcept;
    [[nodiscard]] Place locate(int column, int row) const noexcept;
    [[nodiscard]] math::Rect2D boundsOf(std::uint64_t key) const noexcept;
    void checkFrame(int frame) const;
    void write(int column, int row, int frame);
    void bake(Renderer2D& renderer, std::uint64_t key, Chunk& chunk);

    std::vector<graphics::Texture> textures;
    Options options;
    std::vector<Frame> frames;
    std::vector<bool> defined;

    // The area around the corner of a cell that the cell and every frame defined so far cover.
    math::Rect2D reach{};
    std::unordered_map<std::uint64_t, Chunk> chunks;

    // The chunks row by row from the top, the order they draw in, sorted again after chunks come or go.
    std::vector<std::uint64_t> drawOrder;
    bool orderChanged = false;

    // Reused by every bake, the sprites of one chunk for each texture.
    std::vector<std::vector<SpriteInstance2D>> pending;
};

} // namespace haylen::graphics2d
