#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/SpriteFlip2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/StaticSpriteBatch2D.hpp"
#include "haylen/2d/tiled/Layer2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Tile2D.hpp"
#include "haylen/2d/tiled/Tileset2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {
class FontFamily;
}

namespace haylen::graphics2d {

class Renderer2D;

// Draws a Tiled map. It bakes each block of cells of a tile layer into static batches the first time the block comes into view, and one block close to the view in a frame that bakes no other, so a view that moves on bakes one block at a time. So a map of any size opens at the cost of what it shows and lets go of the blocks that left the view long ago once it holds many batches. Before each draw it catches up with the edits of the map, so only the blocks of the cells an edit changed bake again.
class TileMapRenderer2D final {
  public:
    // The most copies of an image that a repeated image layer draws at once.
    static constexpr int kMaxCopies = 65536;

    // What the camera sees. Parallax layers move by their factor relative to the center, and repeated image layers and culling use the visible area, in the coordinates of the draw as `Renderer2D::getDrawBounds` returns it. A view without one draws the whole map.
    struct View {
        math::Vec2 center{};
        std::optional<math::Rect2D> visible{};
    };

    // How a map draws: the draw order of its layers and the place of the map origin in the world, so the maps of a Tiled world share one camera. With `ySort`, tile layers draw row by row and object layers object by object, each sorted by the y it stands on, so entities of a canvas that sorts by y or by depth pass behind and in front of map objects.
    struct DrawOptions {
        DrawOrder2D order{};
        math::Vec2 offset{};
        bool ySort = false;
    };

    // The family draws the text objects of the map.
    explicit TileMapRenderer2D(std::shared_ptr<const tiled::Map2D> source, std::shared_ptr<text::FontFamily> textFamily = nullptr);

    [[nodiscard]] const tiled::Map2D& getMap() const noexcept {
        return *map;
    }

    // Draws the text objects of the map with another family from the next draw on.
    void setFont(std::shared_ptr<text::FontFamily> value) noexcept {
        family = std::move(value);
    }

    // Advances the animated tiles. Throws `std::invalid_argument` for a time that is negative or not finite.
    void update(float deltaSeconds);

    // Draws every visible layer in map order with the same draw order, so later layers cover earlier ones, unless `ySort` sets the depth of each row and object to the y it stands on. Each layer blends with its own Tiled blend mode.
    void draw(Renderer2D& renderer, const View& view, const DrawOptions& options = kDefaultOptions);
    void drawLayer(Renderer2D& renderer, std::string_view layer, const View& view, const DrawOptions& options = kDefaultOptions);

  private:
    struct AnimatedTile {
        const tiled::Tileset2D* tileset = nullptr;
        const tiled::Tile2D* tile = nullptr;
        SpriteInstance2D instance;
    };

    struct Run {
        graphics::Texture texture;
        std::vector<SpriteInstance2D> instances{};
        StaticSpriteBatch2D batch{};
        std::vector<AnimatedTile> animated{};
    };

    // A block of cells, or with `ySort` a stretch of cells that stand on the same y, the ground of the region.
    struct Region {
        math::Rect2D bounds{};
        float ground = 0.0F;
        std::vector<Run> runs;
    };

    // A block of 32 by 32 cells, by its row and its column among the blocks.
    using BlockKey = std::pair<int, int>;

    // Regions are keyed by the row of their block, or by the y their cells stand on with `ySort`, and then by their block, which is the order they draw in.
    using RegionKey = std::pair<long, BlockKey>;

    // A block bakes once its bounds come into view while it waits, at first, after its cells changed and after it was let go of. It knows its regions, their batches and the draw that last saw it.
    struct Block {
        math::Rect2D bounds{};
        std::vector<RegionKey> regions{};
        std::size_t batches = 0;
        std::uint64_t seen = 0;
        bool waiting = true;
    };

    // The offset is the one that the layer had as it first drew, which every bake of it takes, and the draw is the last one of the layer.
    struct LayerCache {
        std::map<RegionKey, Region> regions;
        std::map<BlockKey, Block> blocks;
        math::Vec2 offset{};
        std::uint64_t drawn = 0;
        bool listed = false;
    };

    struct Inherited {
        math::Vec2 origin{};
        math::Vec2 offset{};
        math::Vec2 parallax{1.0F, 1.0F};
        math::Color tint = math::Color::white();
        bool visible = true;
    };

    // The block that a frame may bake ahead of the view, with its layer and the square of its distance from the view.
    struct Ahead {
        std::uint32_t layer = 0;
        Inherited state{};
        BlockKey key{};
        bool rows = false;
        float distance = 0.0F;
    };

    static const DrawOptions& kDefaultOptions;
    static constexpr int kBlockCells = 32;

    // The batches that a renderer keeps before it lets go of blocks out of view, a quarter of what the graphics device holds in all, and the draws after which a layer that draws no longer lets go of those it showed last.
    static constexpr std::size_t kMaxKeptBatches = 1024;
    static constexpr std::uint64_t kRestingDraws = 1024;

    // How far around the view a block bakes ahead, as a share of the size of the view.
    static constexpr float kAhead = 0.25F;

    // Returns the draw order that makes a draw standing on `standing` sort by the ground in canvases that sort by depth and in canvases that sort by y.
    [[nodiscard]] static DrawOrder2D groundOrder(const DrawOrder2D& order, float ground, float standing) noexcept;
    [[nodiscard]] static SpriteFlip2D flipsOf(std::uint32_t gid, bool diagonal) noexcept;
    [[nodiscard]] static math::Rect2D instanceBounds(const SpriteInstance2D& instance) noexcept;
    [[nodiscard]] static math::Color fade(math::Color color, float opacity) noexcept;
    [[nodiscard]] static Inherited inherit(const Inherited& parent, const tiled::Layer2D& layer) noexcept;
    [[nodiscard]] static int blockOf(int cell) noexcept;

    // Catches up with the edits of the map since the last draw: the blocks of changed cells wait to bake again, changed and removed layers drop what they baked, and a map that fell too far behind bakes everything again.
    void followMap();
    void followCells(const tiled::Map2D::Change& change);

    [[nodiscard]] SpriteInstance2D tileInstance(const tiled::Tileset2D& tileset, std::uint32_t localId, std::uint32_t gid, math::Vec2 anchor) const;

    void drawTree(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& parent, const View& view, const DrawOptions& options);
    void drawTiles(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options);
    void drawObjects(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options);
    void drawImage(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOrder2D& order);

    // Lets the blocks of an area of cells wait until they come into view.
    void addWaiting(LayerCache& cache, const tiled::Map2D::CellArea& area) const;

    // The area that no tile of the block reaches past, whatever its cells hold.
    [[nodiscard]] math::Rect2D getBlockBounds(BlockKey block, math::Vec2 offset) const noexcept;

    // How far the image of any tile of the map reaches from the corner of its cell.
    [[nodiscard]] float computeTileReach() const;

    // Bakes the cells of a block into one region, or into one for each y that they stand on for `ySort`.
    void bake(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, LayerCache& cache, BlockKey key, bool rows) const;

    // Starts a draw, which catches up with the map and takes the closest blocks that the draws of the frame before found for the first draw of a frame.
    void beginDraw(const Renderer2D& renderer);

    // Keeps the waiting blocks of a layer that lie the closest around the view for the next frame, and bakes the first one of the frame before that still waits at the end of a draw, unless this frame baked another one or the renderer keeps many batches already.
    void findAhead(const tiled::Layer2D& layer, const Inherited& state, const LayerCache& cache, const math::Rect2D& visible, bool rows);
    void bakeAhead(Renderer2D& renderer);

    // Lets go of the blocks that left the view the longest ago while the renderer keeps more batches than its bound.
    void trim();

    // Lists the indices of the objects an object layer draws, visible tile and text objects, in the order they draw.
    [[nodiscard]] static std::vector<std::size_t> drawnObjects(const tiled::Layer2D& layer);
    [[nodiscard]] math::Vec2 parallaxOffset(const Inherited& state, const View& view) const noexcept;
    [[nodiscard]] std::uint32_t animatedTileId(const tiled::Tile2D& tile) const noexcept;

    std::shared_ptr<const tiled::Map2D> map;
    std::shared_ptr<text::FontFamily> family;
    std::uint64_t revision = 0;
    float tileReach = 0.0F;
    std::uint64_t draws = 0;
    std::size_t keptBatches = 0;
    std::uint64_t drawnFrame = 0;
    bool baked = false;
    std::array<std::optional<Ahead>, 2> ahead{};
    std::array<std::optional<Ahead>, 2> found{};
    std::map<std::pair<std::uint32_t, bool>, LayerCache> caches;
    std::map<std::uint32_t, std::vector<std::size_t>> objectOrders;
    std::vector<SpriteInstance2D> imageCopies;

    // A double, so the tiles of an app that runs for days keep their pace.
    double time = 0.0;
};

} // namespace haylen::graphics2d
