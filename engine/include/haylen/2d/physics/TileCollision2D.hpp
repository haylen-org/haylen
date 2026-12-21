#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/Shape.hpp"
#include "haylen/2d/tiled/Layer.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Object.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class TileLayerCollision2D;
class PhysicsWorld2D;

// The static bodies of the collision of a Tiled map in a world: one for each tile layer whose `collision` property is not `false` and one for each object layer with collision objects. Tile layers take the collision shapes of their tiles, and on orthogonal maps the solid closed shapes of touching tiles merge into chain loops around each solid region. Object layers or objects whose class is `collision` become shapes, with tile objects covering their image. Objects whose `sensor` property is `true` become sensors, and objects whose `oneWay` property is `true` become platforms that only block bodies from above. Before each step of its world it catches up with the edits of the map, tracing again only around the cells an edit changed, until it is removed, which also happens when it is destroyed, so it must go before its world.
class TileCollision2D final {
  public:
    // Throws `std::invalid_argument` when a layer gives its `category` or `mask` property a value that is no integer of at least 0.
    TileCollision2D(PhysicsWorld2D& owner, std::shared_ptr<const tiled::Map2D> source);
    ~TileCollision2D();

    TileCollision2D(const TileCollision2D&) = delete;
    TileCollision2D& operator=(const TileCollision2D&) = delete;

    [[nodiscard]] const tiled::Map2D& getMap() const noexcept {
        return *map;
    }
    [[nodiscard]] bool isValid() const noexcept {
        return hook != 0;
    }

    // Returns the bodies in map order. The body of a tile layer stays while the layer does, even without shapes, so the tiles that edits place later collide on it.
    [[nodiscard]] std::vector<Body2D> getBodies() const;

    // Catches up with the edits of the map at once, which the world also does before each step.
    void update();

    // Destroys the bodies and stops following the map.
    void remove();

  private:
    struct Entry {
        Body2D body;
        std::unique_ptr<TileLayerCollision2D> tiles;
    };

    // Adds the outline of one Tiled object to a body, as segments for polylines and as a polygon for closed shapes.
    static void addOutline(Body2D& body, const tiled::Object& object, std::span<const math::Vec2> points, const Shape::Options& options, std::vector<Shape>& shapes);
    // Reads the `sensor` and `oneWay` properties of a collision object.
    [[nodiscard]] static Shape::Options shapeOptions(const tiled::Object& object, const CollisionFilter2D& filter);
    // Reads the `category` and `mask` properties of a layer, which hold collision bits as integers of at least 0.
    [[nodiscard]] static CollisionFilter2D layerFilter(const tiled::Layer& layer);
    [[nodiscard]] static std::uint64_t readCollisionBits(const tiled::Layer& layer, std::string_view name, std::uint64_t fallback);
    [[nodiscard]] static bool isFullCell(const tiled::Object& object, math::Vec2 imageSize) noexcept;

    // Calls `visit(layer, origin)` for every layer of the map in map order, with the offsets of its groups and its own in the origin.
    template <typename Visit> void forEachLayer(Visit&& visit) const;

    void build(const tiled::Layer& layer, math::Vec2 origin);
    void buildAll();
    void destroyLayer(std::uint32_t id);
    void destroyAll();
    void rebuildLayer(std::uint32_t id);
    void traceCells(const tiled::Map2D::Change& change);

    // Places the collision shapes of the tile in a cell: the solid closed shapes of orthogonal maps as outlines that merge, and the others as shapes of the body.
    void fillCell(TileLayerCollision2D& tiles, int column, int row, std::uint32_t gid) const;

    PhysicsWorld2D& world;
    std::shared_ptr<const tiled::Map2D> map;
    std::map<std::uint32_t, Entry> entries;
    std::uint64_t revision = 0;
    std::uint64_t hook = 0;
};

} // namespace haylen::physics2d
