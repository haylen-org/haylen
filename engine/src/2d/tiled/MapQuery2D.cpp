#include "haylen/2d/tiled/MapQuery2D.hpp"

#include <array>
#include <numbers>
#include <stdexcept>
#include <string>

#include "haylen/2d/spatial/GridRay2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/RayHit2D.hpp"
#include "haylen/math/Raycast2D.hpp"

namespace haylen::tiled {

math::Vec2 MapQuery2D::rotateAround(math::Vec2 point, math::Vec2 origin, float angle) noexcept {
    return (point - origin).rotated(angle) + origin;
}

math::Vec2 MapQuery2D::alignmentPivot(Tileset2D::ObjectAlignment alignment, Map2D::Orientation orientation) noexcept {
    using Alignment = Tileset2D::ObjectAlignment;
    switch (alignment) {
        case Alignment::TopLeft:
            return {0.0F, 0.0F};
        case Alignment::Top:
            return {0.5F, 0.0F};
        case Alignment::TopRight:
            return {1.0F, 0.0F};
        case Alignment::Left:
            return {0.0F, 0.5F};
        case Alignment::Center:
            return {0.5F, 0.5F};
        case Alignment::Right:
            return {1.0F, 0.5F};
        case Alignment::BottomLeft:
            return {0.0F, 1.0F};
        case Alignment::Bottom:
            return {0.5F, 1.0F};
        case Alignment::BottomRight:
            return {1.0F, 1.0F};
        case Alignment::Unspecified:
            break;
    }

    return orientation == Map2D::Orientation::Isometric ? math::Vec2{0.5F, 1.0F} : math::Vec2{0.0F, 1.0F};
}

math::Rect2D MapQuery2D::getCellBounds(const Layer2D& layer) noexcept {
    if (!layer.infinite) {
        return {0.0F, 0.0F, static_cast<float>(layer.width), static_cast<float>(layer.height)};
    }

    if (layer.chunks.empty()) {
        return {};
    }

    const auto cellsOf = [](const Layer2D::Chunk& chunk) { return math::Rect2D{static_cast<float>(chunk.x), static_cast<float>(chunk.y), static_cast<float>(chunk.width), static_cast<float>(chunk.height)}; };
    math::Rect2D bounds = cellsOf(layer.chunks.front());
    for (const Layer2D::Chunk& chunk : layer.chunks) {
        bounds = bounds.merged(cellsOf(chunk));
    }

    return bounds;
}

std::optional<std::pair<const Layer2D*, math::Vec2>> MapQuery2D::findLayer(std::string_view name, Layer2D::Kind kind) const {
    std::optional<std::pair<const Layer2D*, math::Vec2>> found;
    // clang-format off
    const auto search = [&](const auto& self, const std::vector<Layer2D>& layers, math::Vec2 offset) -> void {
        for (const Layer2D& layer : layers) {
            if (found) {
                return;
            }

            if (layer.name == name && layer.kind == kind) {
                found = std::pair{&layer, offset + layer.offset};
                return;
            }

            self(self, layer.layers, offset + layer.offset);
        }
    };
    // clang-format on
    search(search, map.layers, {});
    return found;
}

void MapQuery2D::forEachObject(std::string_view layer, const ObjectVisitor& visit) const {
    if (!layer.empty()) {
        const std::optional<std::pair<const Layer2D*, math::Vec2>> found = findLayer(layer, Layer2D::Kind::Object);
        if (!found) {
            throw std::invalid_argument("The map has no object layer named \"" + std::string(layer) + "\".");
        }

        for (const Object2D& object : found->first->objects) {
            visit(object, found->second);
        }

        return;
    }

    // clang-format off
    const auto walk = [&](const auto& self, const std::vector<Layer2D>& layers, math::Vec2 offset) -> void {
        for (const Layer2D& child : layers) {
            for (const Object2D& object : child.objects) {
                visit(object, offset + child.offset);
            }

            self(self, child.layers, offset + child.offset);
        }
    };
    // clang-format on
    walk(walk, map.layers, {});
}

void MapQuery2D::traceOutline(const Object2D& object, std::vector<math::Vec2>& points) const {
    points.clear();
    const math::Vec2 origin = object.position;
    const auto place = [&](math::Vec2 point) { points.push_back(rotateAround(point, origin, object.rotation)); };
    // clang-format off
    const auto placeBox = [&](math::Vec2 top, math::Vec2 size) {
        for (const math::Vec2 corner : {top, top + math::Vec2{size.x, 0.0F}, top + size, top + math::Vec2{0.0F, size.y}}) {
            place(corner);
        }
    };
    // clang-format on
    const float tau = 2.0F * std::numbers::pi_v<float>;

    switch (object.shape) {
    case Object2D::Shape::Point:
    case Object2D::Shape::Text:
        return;
    case Object2D::Shape::Rectangle:
        placeBox(origin, object.size);
        return;
    case Object2D::Shape::Tile: {
        const Map2D::TilesetReference* reference = map.findTileset(object.gid);
        if (reference == nullptr) {
            throw std::invalid_argument("A tile object uses the tile \"" + std::to_string(Map2D::tileId(object.gid)) + "\", which no tileset of the map holds.");
        }

        const Tileset2D& tileset = *reference->tileset;
        const math::Vec2 size = object.size.isZero() ? tileset.getSource(Map2D::tileId(object.gid) - reference->firstGid).getSize() : object.size;
        placeBox(origin - size * alignmentPivot(tileset.objectAlignment, map.orientation), size);
        return;
    }
    case Object2D::Shape::Ellipse:
    case Object2D::Shape::Capsule: {
        // A capsule as wide as it is tall is a circle.
        if (object.shape == Object2D::Shape::Ellipse || object.size.x == object.size.y) {
            const math::Vec2 radii = object.size * 0.5F;
            for (int segment = 0; segment < kCurveSegments; ++segment) {
                const float angle = tau * static_cast<float>(segment) / static_cast<float>(kCurveSegments);
                place(origin + radii + math::Vec2{math::Math::cos(angle) * radii.x, math::Math::sin(angle) * radii.y});
            }

            return;
        }

        // Round caps close the two short sides, around centers one radius in from them.
        const bool wide = object.size.x > object.size.y;
        const float radius = (wide ? object.size.y : object.size.x) * 0.5F;
        const math::Vec2 first = origin + math::Vec2{radius, radius};
        const math::Vec2 second = wide ? origin + math::Vec2{object.size.x - radius, radius} : origin + math::Vec2{radius, object.size.y - radius};
        const float start = wide ? -std::numbers::pi_v<float> * 0.5F : 0.0F;
        const int half = kCurveSegments / 2;
        for (int segment = 0; segment <= half; ++segment) {
            place(second + math::Vec2::fromAngle(start + std::numbers::pi_v<float> * static_cast<float>(segment) / static_cast<float>(half), radius));
        }

        for (int segment = 0; segment <= half; ++segment) {
            place(first + math::Vec2::fromAngle(start + std::numbers::pi_v<float> * (1.0F + static_cast<float>(segment) / static_cast<float>(half)), radius));
        }

        return;
    }
    case Object2D::Shape::Polygon:
    case Object2D::Shape::Polyline:
        for (const math::Vec2 point : object.points) {
            place(origin + point);
        }

        return;
    }
}

void MapQuery2D::getOutline(const Object2D& object, math::Vec2 offset, std::vector<math::Vec2>& points) const {
    traceOutline(object, points);

    // Tile objects draw upright around the world position of their anchor, while every other shape follows the map projection point by point.
    const math::Vec2 anchor = map.objectToWorld(object.position);
    for (math::Vec2& point : points) {
        point = (object.shape == Object2D::Shape::Tile ? anchor + (point - object.position) : map.objectToWorld(point)) + offset;
    }
}

void MapQuery2D::getOutlines(std::string_view layer, std::vector<std::vector<math::Vec2>>& outlines) const {
    outlines.clear();
    std::vector<math::Vec2> points;
    // clang-format off
    forEachObject(layer, [&](const Object2D& object, math::Vec2 offset) {
        getOutline(object, offset, points);

        if (object.shape != Object2D::Shape::Polyline && points.size() >= 3) {
            outlines.push_back(points);
        }
    });
    // clang-format on
}

std::optional<MapQuery2D::ObjectHit> MapQuery2D::raycastObjects(std::string_view layer, const math::Ray2D& ray) const {
    std::optional<ObjectHit> closest;
    std::vector<math::Vec2> points;
    // clang-format off
    forEachObject(layer, [&](const Object2D& object, math::Vec2 offset) {
        getOutline(object, offset, points);
        const std::optional<math::RayHit2D> hit = object.shape == Object2D::Shape::Polyline ? math::Raycast2D::chain(ray, points, false) : math::Raycast2D::polygon(ray, points);
        if (hit && (!closest || hit->distance < closest->distance)) {
            closest = ObjectHit{.object = &object, .point = hit->point, .normal = hit->normal, .distance = hit->distance};
        }
    });
    // clang-format on
    return closest;
}

math::Vec2 MapQuery2D::worldToCell(math::Vec2 point) const noexcept {
    const math::Vec2 tile = map.tileSize;
    if (map.orientation == Map2D::Orientation::Isometric) {
        const float across = (point.x - static_cast<float>(map.height) * tile.x * 0.5F) / (tile.x * 0.5F);
        const float down = point.y / (tile.y * 0.5F);
        return {(across + down) * 0.5F, (down - across) * 0.5F};
    }

    if (map.orientation == Map2D::Orientation::Oblique) {
        const float shearX = map.skew.x / tile.y;
        const float shearY = map.skew.y / tile.x;
        const float determinant = 1.0F - shearX * shearY;
        return {(point.x - shearX * point.y) / determinant / tile.x, (point.y - shearY * point.x) / determinant / tile.y};
    }

    return {point.x / tile.x, point.y / tile.y};
}

math::Vec2 MapQuery2D::cellToWorldVector(math::Vec2 vector) const noexcept {
    // Isometric object coordinates measure both cell axes in tile heights, and the other orientations measure them in tile sizes.
    const math::Vec2 scale = map.orientation == Map2D::Orientation::Isometric ? math::Vec2{map.tileSize.y, map.tileSize.y} : map.tileSize;
    return map.objectToWorld(vector * scale) - map.objectToWorld({});
}

std::optional<MapQuery2D::TileHit> MapQuery2D::raycastTiles(std::string_view layer, const math::Ray2D& ray, const SolidTile& solid) const {
    if (map.orientation == Map2D::Orientation::Staggered || map.orientation == Map2D::Orientation::Hexagonal) {
        throw std::invalid_argument("Tile ray casts need an orthogonal, isometric or oblique map.");
    }

    const std::optional<std::pair<const Layer2D*, math::Vec2>> found = findLayer(layer, Layer2D::Kind::Tile);
    if (!found) {
        throw std::invalid_argument("The map has no tile layer named \"" + std::string(layer) + "\".");
    }

    // The ray crosses the layer in cell coordinates, where every cell is a unit square, and only between the sides of the cells the layer holds, so a ray of any length walks at most across the layer.
    const Layer2D& tiles = *found->first;
    const math::Vec2 start = worldToCell(ray.origin - found->second);
    const math::Vec2 step = worldToCell(ray.direction) - worldToCell({});
    const float cellsPerUnit = step.getLength();
    const math::Ray2D cellRay{start, step / cellsPerUnit, ray.length * cellsPerUnit};
    const math::Rect2D area = getCellBounds(tiles);
    const std::optional<math::RayHit2D> entry = math::Raycast2D::rect(cellRay, area);
    const std::optional<std::array<float, 2>> travel = math::Raycast2D::clip(cellRay, area);
    if (!entry || !travel) {
        return std::nullopt;
    }

    // The walk gathers the tiles first, so the `solid` callback runs after it and may even change the map.
    std::vector<CrossedTile> crossed;
    const math::Ray2D inside{entry->point, cellRay.direction, (*travel)[1] - (*travel)[0]};
    // clang-format off
    spatial2d::GridRay2D::traverse(inside, {1.0F, 1.0F}, [&](spatial2d::Cell2D cell, float distance, math::Vec2 normal) {
        if (const std::uint32_t gid = tiles.getGid(cell.x, cell.y); gid != 0) {
            crossed.push_back({.column = cell.x, .row = cell.y, .gid = gid, .distance = entry->distance + distance, .normal = normal.isZero() ? entry->normal : normal});
        }

        return true;
    });
    // clang-format on

    for (const CrossedTile& tile : crossed) {
        if (solid && !solid(tile.gid)) {
            continue;
        }

        const float distance = tile.distance / cellsPerUnit;
        math::Vec2 normal;
        if (!tile.normal.isZero()) {
            normal = cellToWorldVector({tile.normal.y, -tile.normal.x}).getPerpendicular().getNormalized();
            if (math::Vec2::dot(normal, ray.direction) > 0.0F) {
                normal = -normal;
            }
        }

        return TileHit{.column = tile.column, .row = tile.row, .gid = tile.gid, .point = ray.at(distance), .normal = normal, .distance = distance};
    }

    return std::nullopt;
}

} // namespace haylen::tiled
