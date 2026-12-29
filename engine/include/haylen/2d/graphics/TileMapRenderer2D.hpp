#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
class Font;
}

namespace haylen::graphics2d {

class Renderer2D;

// Draws a Tiled map. It bakes each tile layer into static batches the first time it draws it, and before each draw it catches up with the edits of the map, so only the regions of the cells an edit changed bake again.
class TileMapRenderer2D final {
  public:
    // The most copies of an image that a repeated image layer draws at once.
    static constexpr int kMaxCopies = 65536;

    // What the camera sees. Parallax layers move by their factor relative to the center, and repeated image layers and culling use the visible area, in the coordinates of the draw as `Renderer2D::getDrawBounds` returns it. A view without one draws the whole map.
    struct View {
        math::Vec2 center{};
        std::optional<math::Rect2D> visible{};
    };

    // How a map draws: the draw order of its layers and the place of the map origin in the world, so the maps of a Tiled world share one camera. With `ysort`, tile layers draw row by row and object layers object by object, each sorted by the y it stands on, so entities of a canvas that sorts by y or by depth pass behind and in front of map objects.
    struct DrawOptions {
        DrawOrder2D order{};
        math::Vec2 offset{};
        bool ysort = false;
    };

    // The font draws the text objects of the map.
    explicit TileMapRenderer2D(std::shared_ptr<const tiled::Map2D> source, std::shared_ptr<text::Font> textFont = nullptr);

    [[nodiscard]] const tiled::Map2D& getMap() const noexcept {
        return *map;
    }

    // Draws the text objects of the map with another font from the next draw on.
    void setFont(std::shared_ptr<text::Font> value) noexcept {
        font = std::move(value);
    }

    // Advances the animated tiles. Throws `std::invalid_argument` for a time that is negative or not finite.
    void update(float deltaSeconds);

    // Draws every visible layer in map order with the same draw order, so later layers cover earlier ones, unless `ysort` sets the depth of each row and object to the y it stands on. Each layer blends with its own Tiled blend mode.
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

    // A block of cells, or with `ysort` a stretch of cells that stand on the same y, the ground of the region.
    struct Region {
        math::Rect2D bounds{};
        float ground = 0.0F;
        std::vector<Run> runs;
    };

    // Regions are keyed by their band of rows, or by the y their cells stand on with `ysort`, and by their block of columns, which is the order they draw in.
    using RegionKey = std::pair<long, int>;

    // Stale regions bake again on the next draw, and the offset the layer baked with finds the region of a cell.
    struct LayerCache {
        std::map<RegionKey, Region> regions;
        std::set<RegionKey> stale;
        math::Vec2 offset{};
        bool baked = false;
    };

    struct Inherited {
        math::Vec2 origin{};
        math::Vec2 offset{};
        math::Vec2 parallax{1.0F, 1.0F};
        math::Color tint = math::Color::white();
        bool visible = true;
    };

    static const DrawOptions& kDefaultOptions;
    static constexpr int kRegionCells = 32;

    // Returns the draw order that makes a draw standing on `standing` sort by the ground in canvases that sort by depth and in canvases that sort by y.
    [[nodiscard]] static DrawOrder2D groundOrder(const DrawOrder2D& order, float ground, float standing) noexcept;
    [[nodiscard]] static SpriteFlip2D flipsOf(std::uint32_t gid, bool diagonal) noexcept;
    [[nodiscard]] static math::Rect2D instanceBounds(const SpriteInstance2D& instance) noexcept;
    [[nodiscard]] static math::Color fade(math::Color color, float opacity) noexcept;
    [[nodiscard]] static Inherited inherit(const Inherited& parent, const tiled::Layer2D& layer) noexcept;
    [[nodiscard]] static RegionKey regionOf(int column, int row, float ground, bool rows) noexcept;

    // Catches up with the edits of the map since the last draw: changed cells mark their regions stale, changed and removed layers drop what they baked, and a map that fell too far behind bakes everything again.
    void followMap();
    void markStale(const tiled::Map2D::Change& change);

    [[nodiscard]] SpriteInstance2D tileInstance(const tiled::Tileset2D& tileset, std::uint32_t localId, std::uint32_t gid, math::Vec2 anchor) const;

    void drawTree(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& parent, const View& view, const DrawOptions& options);
    void drawTiles(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options);
    void drawObjects(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOptions& options);
    void drawImage(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, const View& view, const DrawOrder2D& order);

    // Bakes a tile layer into regions of 32 by 32 cells, or into rows of cells that stand on the same y for `ysort`. A layer that baked before bakes only its stale regions again.
    void bake(Renderer2D& renderer, const tiled::Layer2D& layer, const Inherited& state, LayerCache& cache, bool rows) const;

    // The areas of cells that hold every cell of the stale regions of a layer.
    [[nodiscard]] static std::vector<tiled::Map2D::CellArea> findStaleAreas(const LayerCache& cache, bool rows);

    // Lists the indices of the objects an object layer draws, visible tile and text objects, in the order they draw.
    [[nodiscard]] static std::vector<std::size_t> drawnObjects(const tiled::Layer2D& layer);
    [[nodiscard]] math::Vec2 parallaxOffset(const Inherited& state, const View& view) const noexcept;
    [[nodiscard]] std::uint32_t animatedTileId(const tiled::Tile2D& tile) const noexcept;

    std::shared_ptr<const tiled::Map2D> map;
    std::shared_ptr<text::Font> font;
    std::uint64_t revision = 0;
    std::map<std::pair<std::uint32_t, bool>, LayerCache> caches;
    std::map<std::uint32_t, std::vector<std::size_t>> objectOrders;
    std::vector<SpriteInstance2D> imageCopies;

    // A double, so the tiles of an app that runs for days keep their pace.
    double time = 0.0;
};

} // namespace haylen::graphics2d
