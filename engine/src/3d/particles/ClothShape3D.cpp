#include "3d/particles/ClothShape3D.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace haylen::particles3d {

ClothShape3D::ClothShape3D(const graphics3d::MeshData3D& data, std::span<const std::uint32_t> pinned, const std::optional<math::Box3D>& pinnedBox) {
    data.validate();
    weld(data);
    for (const std::uint32_t vertex : pinned) {
        if (vertex >= vertices.size()) {
            throw std::invalid_argument("The pinned vertices of a cloth name a vertex past the last one of its mesh.");
        }

        points[vertices[vertex].point].pinned = true;
    }

    for (Point& point : points) {
        point.pinned = point.pinned || (pinnedBox && pinnedBox->contains(point.place));
    }

    addTriangles(data);
    measureSpacing();
    addTethers();
    arrange(std::span<const PointLink>(found), &PointLink::link, links);
    found = {};
    addTangents(data);
}

// The vertices at one place share a point, whose number follows the first of them.
void ClothShape3D::weld(const graphics3d::MeshData3D& data) {
    std::vector<std::uint32_t> order(data.positions.size());
    std::iota(order.begin(), order.end(), 0U);
    // clang-format off
    const auto key = [&data](std::uint32_t vertex) {
        const math::Vec3& place = data.positions[vertex];
        return std::tuple(place.x, place.y, place.z);
    };
    // clang-format on
    std::ranges::stable_sort(order, {}, key);

    std::vector<std::uint32_t> first(order.size());
    for (std::size_t index = 0; index < order.size(); ++index) {
        const bool shared = index > 0 && key(order[index]) == key(order[index - 1]);
        first[order[index]] = shared ? first[order[index - 1]] : order[index];
    }

    vertices.resize(order.size());
    for (std::uint32_t vertex = 0; vertex < vertices.size(); ++vertex) {
        if (first[vertex] == vertex) {
            vertices[vertex].point = static_cast<std::uint32_t>(points.size());
            points.push_back({.place = data.positions[vertex]});
        } else {
            vertices[vertex].point = vertices[first[vertex]].point;
        }
    }
}

float ClothShape3D::getDistance(std::uint32_t first, std::uint32_t second) const noexcept {
    return math::Vec3::distance(points[first].place, points[second].place);
}

// Puts the items of the entries one after another by the points they come from, in the order of the entries.
template <typename Item, typename Entry> void ClothShape3D::arrange(std::span<const Entry> entries, Item Entry::* item, Lists<Item>& lists) const {
    lists.starts.assign(points.size() + 1, 0);
    for (const Entry& entry : entries) {
        ++lists.starts[entry.from + 1];
    }

    std::partial_sum(lists.starts.begin(), lists.starts.end(), lists.starts.begin());
    std::vector<std::uint32_t> next(lists.starts.begin(), lists.starts.end() - 1);
    lists.items.resize(entries.size());
    for (const Entry& entry : entries) {
        lists.items[next[entry.from]++] = entry.*item;
    }
}

// The triangles whose corners share a point have no area, so they hold nothing.
void ClothShape3D::addTriangles(const graphics3d::MeshData3D& data) {
    struct PointCorner {
        std::uint32_t from = 0;
        Corner corner{};
    };

    std::vector<PointCorner> around;
    std::vector<Side> sides;
    for (std::size_t base = 0; base + 2 < data.getIndexCount(); base += 3) {
        const std::array<std::uint32_t, 3> triangle{vertices[data.getCorner(base)].point, vertices[data.getCorner(base + 1)].point, vertices[data.getCorner(base + 2)].point};
        if (triangle[0] == triangle[1] || triangle[1] == triangle[2] || triangle[2] == triangle[0]) {
            continue;
        }

        for (std::size_t corner = 0; corner < 3; ++corner) {
            const std::uint32_t next = triangle[(corner + 1) % 3];
            const std::uint32_t last = triangle[(corner + 2) % 3];
            around.push_back({.from = triangle[corner], .corner = {next, last}});
            sides.push_back({.ends = {std::min(triangle[corner], next), std::max(triangle[corner], next)}, .across = last});
        }
    }

    arrange(std::span<const PointCorner>(around), &PointCorner::corner, corners);
    addSides(std::move(sides));
}

// A side holds its two points, and a side of two triangles also the two points across it.
void ClothShape3D::addSides(std::vector<Side> sides) {
    // clang-format off
    const auto join = [this](std::uint32_t first, std::uint32_t second, Hold hold) {
        const float length = getDistance(first, second);
        found.push_back({.from = first, .link = {.point = second, .hold = hold, .length = length}});
        found.push_back({.from = second, .link = {.point = first, .hold = hold, .length = length}});
    };
    // clang-format on
    std::ranges::stable_sort(sides, {}, &Side::ends);
    for (std::size_t index = 0; index < sides.size(); ++index) {
        if (index == 0 || sides[index].ends != sides[index - 1].ends) {
            join(sides[index].ends[0], sides[index].ends[1], Hold::Side);
        } else if (sides[index].across != sides[index - 1].across) {
            join(sides[index - 1].across, sides[index].across, Hold::Fold);
        }
    }
}

void ClothShape3D::measureSpacing() {
    double sum = 0.0;
    std::size_t count = 0;
    for (const PointLink& entry : found) {
        if (entry.link.hold == Hold::Side) {
            sum += static_cast<double>(entry.link.length);
            ++count;
        }
    }

    spacing = count > 0 ? static_cast<float>(sum / static_cast<double>(count)) : 0.0F;
}

// The way along the sides of the triangles from each point to the nearest pinned one.
std::vector<float> ClothShape3D::measureDistances() const {
    using Step = std::pair<float, std::uint32_t>;

    Lists<Link> sides;
    arrange(std::span<const PointLink>(found), &PointLink::link, sides);
    std::vector<float> distances(points.size(), std::numeric_limits<float>::infinity());
    std::priority_queue<Step, std::vector<Step>, std::greater<>> next;
    for (std::uint32_t point = 0; point < points.size(); ++point) {
        if (points[point].pinned) {
            distances[point] = 0.0F;
            next.push({0.0F, point});
        }
    }

    while (!next.empty()) {
        const auto [distance, point] = next.top();
        next.pop();
        if (distance > distances[point]) {
            continue;
        }

        for (const Link& link : sides.get(point)) {
            const float reached = distance + link.length;
            if (link.hold == Hold::Side && reached < distances[link.point]) {
                distances[link.point] = reached;
                next.push({reached, link.point});
            }
        }
    }

    return distances;
}

// Each point takes the pinned points of its neighbors on the shortest ways, so a cloth that hangs from two corners hangs from both alike.
void ClothShape3D::addTethers() {
    const std::vector<float> distances = measureDistances();
    reach = *std::ranges::max_element(distances);

    Lists<Link> sides;
    arrange(std::span<const PointLink>(found), &PointLink::link, sides);
    std::vector<std::uint32_t> order(points.size());
    std::iota(order.begin(), order.end(), 0U);
    std::ranges::stable_sort(order, {}, [&distances](std::uint32_t point) { return distances[point]; });

    std::vector<std::vector<std::uint32_t>> held(points.size());
    for (const std::uint32_t point : order) {
        if (!std::isfinite(distances[point])) {
            break;
        }

        std::vector<std::uint32_t>& pins = held[point];
        if (points[point].pinned) {
            pins.push_back(point);
            continue;
        }

        for (const Link& link : sides.get(point)) {
            if (link.hold != Hold::Side || distances[link.point] + link.length > distances[point] * (1.0F + kTetherSlack)) {
                continue;
            }

            for (const std::uint32_t pin : held[link.point]) {
                if (pins.size() < kMaxTethers && std::ranges::find(pins, pin) == pins.end()) {
                    pins.push_back(pin);
                }
            }
        }

        for (const std::uint32_t pin : pins) {
            found.push_back({.from = point, .link = {.point = pin, .hold = Hold::Tether, .length = distances[point]}});
        }
    }
}

// Writes the tangent of each vertex as shares of the ways to the two other corners of one of its triangles, so it turns and stretches with the cloth.
void ClothShape3D::addTangents(const graphics3d::MeshData3D& data) {
    if (data.tangents.empty()) {
        return;
    }

    for (std::size_t index = 0; index < vertices.size(); ++index) {
        Vertex& vertex = vertices[index];
        const std::span<const Corner> around = corners.get(vertex.point);
        if (around.empty()) {
            continue;
        }

        const math::Vec3 tangent{data.tangents[index].x, data.tangents[index].y, data.tangents[index].z};
        const math::Vec3 first = points[around.front()[0]].place - points[vertex.point].place;
        const math::Vec3 second = points[around.front()[1]].place - points[vertex.point].place;
        const float across = math::Vec3::dot(first, second);
        const float area = first.getLengthSquared() * second.getLengthSquared() - across * across;
        if (area > 0.0F) {
            const float alongFirst = math::Vec3::dot(tangent, first);
            const float alongSecond = math::Vec3::dot(tangent, second);
            vertex.toward = around.front();
            vertex.shares = {(alongFirst * second.getLengthSquared() - alongSecond * across) / area, (alongSecond * first.getLengthSquared() - alongFirst * across) / area};
        }
    }
}

} // namespace haylen::particles3d
