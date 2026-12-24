#include "haylen/2d/lighting/Occluder2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"

namespace haylen::lighting2d {

std::vector<Occluder2D> Occluder2D::fromMap(const tiled::Map2D& map, std::string_view layer) {
    const tiled::MapQuery2D query(map);
    std::vector<Occluder2D> occluders;
    std::vector<math::Vec2> points;
    // clang-format off
    map.forEachObject(layer, [&](const tiled::Object2D& object, math::Vec2 position) {
        query.getOutline(object, position - map.objectToWorld(object.position), points);
        const bool closed = object.shape != tiled::Object2D::Shape::Polyline;
        if (points.size() >= (closed ? 3U : 2U)) {
            occluders.push_back({.points = points, .closed = closed});
        }
    });
    // clang-format on
    return occluders;
}

void Occluder2D::validate() const {
    if (points.size() < (closed ? 3U : 2U)) {
        throw std::invalid_argument("An occluder needs at least 2 points, and 3 when it is closed.");
    }

    if (!position.isFinite() || !std::isfinite(rotation) || !scale.isFinite() || !std::ranges::all_of(points, &math::Vec2::isFinite)) {
        throw std::invalid_argument("The points, the position, the rotation and the scale of an occluder must be finite numbers.");
    }
}

std::vector<math::Vec2> Occluder2D::getWorldPoints() const {
    std::vector<math::Vec2> placed;
    placed.reserve(points.size());
    for (const math::Vec2 point : points) {
        placed.push_back(toWorld(point));
    }

    return placed;
}

math::Vec2 Occluder2D::toWorld(math::Vec2 point) const noexcept {
    return position + (point * scale).rotated(rotation);
}

} // namespace haylen::lighting2d
