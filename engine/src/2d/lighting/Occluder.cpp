#include "haylen/2d/lighting/Occluder.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/2d/tiled/MapQuery.hpp"
#include "haylen/2d/tiled/MapRenderer.hpp"

namespace haylen::lighting2d {

std::vector<Occluder> Occluder::fromMap(const tiled::MapRenderer& map, std::string_view layer) {
    const tiled::MapQuery query(map.getMap());
    std::vector<Occluder> occluders;
    std::vector<math::Vec2> points;
    // clang-format off
    map.forEachObject(layer, [&](const tiled::Object& object, math::Vec2 position) {
        query.getOutline(object, position - map.getMap().objectToWorld(object.position), points);
        const bool closed = object.shape != tiled::Object::Shape::Polyline;
        if (points.size() >= (closed ? 3U : 2U)) {
            occluders.push_back({.points = points, .closed = closed});
        }
    });
    // clang-format on
    return occluders;
}

void Occluder::validate() const {
    if (points.size() < (closed ? 3U : 2U)) {
        throw std::invalid_argument("An occluder needs at least 2 points, and 3 when it is closed.");
    }
}

std::vector<math::Vec2> Occluder::getWorldPoints() const {
    std::vector<math::Vec2> placed;
    placed.reserve(points.size());
    for (const math::Vec2 point : points) {
        placed.push_back(toWorld(point));
    }

    return placed;
}

math::Vec2 Occluder::toWorld(math::Vec2 point) const noexcept {
    return position + (point * scale).rotated(rotation);
}

} // namespace haylen::lighting2d
