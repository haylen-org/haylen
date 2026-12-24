#include "FieldMesh.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

namespace consumer_field_plugin {

using haylen::math::Vec2;
using haylen::navigation2d::NavMesh2DClient;

FieldMesh::FieldMesh(const haylen::navigation2d::BakeSettings2D& baked, std::shared_ptr<std::atomic<std::uint32_t>> count) : NavMesh2DProvider(this), settings(baked), living(std::move(count)) {
    ++*living;
}

FieldMesh::~FieldMesh() {
    --*living;
}

NavMesh2DClient::Facts FieldMesh::getFacts() noexcept {
    return {.settings = settings, .bounds = kField, .tiles = 1};
}

void FieldMesh::readAreas(HaylenSink) noexcept {}

NavMesh2DClient::Counts FieldMesh::getCounts() noexcept {
    return {.polygons = *living};
}

NavMesh2DClient::Location FieldMesh::findNearest(Vec2 point, const NavMesh2DClient::Query&) {
    return {.found = true, .position = point, .polygon = 1, .area = 1};
}

// The exception and the containers live and end inside the library, so only the points and the sentence reach the app.
NavMesh2DClient::PathFacts FieldMesh::findPath(Vec2 start, Vec2 goal, const NavMesh2DClient::Query&, HaylenSink points) {
    if (!kField.contains(goal)) {
        throw std::runtime_error("The path leaves the field of the consumer library.");
    }

    const std::vector<Vec2> corners{start, goal};
    for (const Vec2 corner : corners) {
        const auto point = NavMesh2DClient::PathPoint::toC({.position = corner});
        points.write(points.user, &point);
    }

    return {.status = NavMesh2DClient::PathStatus::Complete, .length = (goal - start).getLength()};
}

// The library made the mesh, so its own runtime frees it.
void FieldMesh::release() noexcept {
    const std::unique_ptr<FieldMesh> mesh(this);
}

} // namespace consumer_field_plugin
