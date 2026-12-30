#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace haylen::navigation {

template <typename Vector> class GraphSearch;

// A graph of waypoints for path finding, such as the lanes of a city or the rooms of a house. Callers pick the point ids. Each point has a position, a weight that scales the cost of stepping into it and an enabled flag, and connections join points in one or both directions. Stepping into a point costs the distance to it times its weight. The dimensions take it as `navigation2d::Graph2D` and `navigation3d::Graph3D`, whose positions are the `Vector` of the dimension.
template <typename Vector> class Graph {
  public:
    using Position = Vector;

    // Adds a point, or moves an existing one and changes its weight while keeping its connections. Weights below 1 are rejected so searches stay optimal.
    void addPoint(std::int64_t id, Vector position, float weight = 1.0F);
    bool removePoint(std::int64_t id);
    void clear() noexcept;

    [[nodiscard]] bool hasPoint(std::int64_t id) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return slots.size();
    }

    [[nodiscard]] Vector getPosition(std::int64_t id) const;
    void setPosition(std::int64_t id, Vector value);
    [[nodiscard]] float getWeight(std::int64_t id) const;
    void setWeight(std::int64_t id, float value);

    // Disabled points stay in the graph with their connections, but no path passes through them.
    [[nodiscard]] bool isEnabled(std::int64_t id) const;
    void setEnabled(std::int64_t id, bool value);

    // Whether a call joins or parts two points both ways, or from the first to the second only.
    struct ConnectOptions {
        bool bidirectional = true;
    };

    void connect(std::int64_t from, std::int64_t to) {
        connect(from, to, ConnectOptions{});
    }
    void connect(std::int64_t from, std::int64_t to, const ConnectOptions& options);
    void disconnect(std::int64_t from, std::int64_t to) {
        disconnect(from, to, ConnectOptions{});
    }
    void disconnect(std::int64_t from, std::int64_t to, const ConnectOptions& options);

    // Tells whether a path may step from the first point into the second.
    [[nodiscard]] bool isConnected(std::int64_t from, std::int64_t to) const;

    // Fills `ids` with the points reachable in one step from the point, in the order they were connected.
    void getNeighbors(std::int64_t id, std::vector<std::int64_t>& ids) const;

    // Fills `ids` with the id of every point in ascending order.
    void getPoints(std::vector<std::int64_t>& ids) const;

    // Whether a search for a point also finds the points that are disabled.
    struct PointQuery {
        bool includeDisabled = false;
    };

    // Returns the point closest to the position, where ties go to the smaller id, or nothing in an empty graph.
    [[nodiscard]] std::optional<std::int64_t> getClosestPoint(Vector position) const {
        return getClosestPoint(position, PointQuery{});
    }
    [[nodiscard]] std::optional<std::int64_t> getClosestPoint(Vector position, const PointQuery& query) const;

  private:
    friend class GraphSearch<Vector>;

    struct Point {
        std::int64_t id = 0;
        Vector position{};
        float weight = 1.0F;
        bool enabled = true;
        std::vector<std::uint32_t> outgoing;
        std::vector<std::uint32_t> incoming;
    };

    static void requireWeight(float value);
    [[nodiscard]] std::uint32_t slotOf(std::int64_t id) const;

    std::vector<Point> points;
    std::vector<std::uint32_t> freeSlots;
    std::unordered_map<std::int64_t, std::uint32_t> slots;
};

template <typename Vector> void Graph<Vector>::requireWeight(float value) {
    if (!(value >= 1.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("A graph point weight must be finite and at least 1.");
    }
}

template <typename Vector> std::uint32_t Graph<Vector>::slotOf(std::int64_t id) const {
    const auto slot = slots.find(id);
    if (slot == slots.end()) {
        throw std::out_of_range("Point " + std::to_string(id) + " is not in the graph.");
    }

    return slot->second;
}

template <typename Vector> void Graph<Vector>::addPoint(std::int64_t id, Vector position, float weight) {
    requireWeight(weight);

    if (const auto existing = slots.find(id); existing != slots.end()) {
        Point& point = points[existing->second];
        point.position = position;
        point.weight = weight;
        return;
    }

    std::uint32_t slot = 0;
    if (freeSlots.empty()) {
        slot = static_cast<std::uint32_t>(points.size());
        points.emplace_back();
    } else {
        slot = freeSlots.back();
        freeSlots.pop_back();
    }

    Point& point = points[slot];
    point.id = id;
    point.position = position;
    point.weight = weight;
    point.enabled = true;
    slots.emplace(id, slot);
}

template <typename Vector> bool Graph<Vector>::removePoint(std::int64_t id) {
    const auto found = slots.find(id);
    if (found == slots.end()) {
        return false;
    }

    const std::uint32_t slot = found->second;
    Point& point = points[slot];
    for (const std::uint32_t target : point.outgoing) {
        std::erase(points[target].incoming, slot);
    }

    for (const std::uint32_t source : point.incoming) {
        std::erase(points[source].outgoing, slot);
    }

    point.outgoing.clear();
    point.incoming.clear();
    slots.erase(found);
    freeSlots.push_back(slot);
    return true;
}

template <typename Vector> void Graph<Vector>::clear() noexcept {
    points.clear();
    freeSlots.clear();
    slots.clear();
}

template <typename Vector> bool Graph<Vector>::hasPoint(std::int64_t id) const {
    return slots.contains(id);
}

template <typename Vector> Vector Graph<Vector>::getPosition(std::int64_t id) const {
    return points[slotOf(id)].position;
}

template <typename Vector> void Graph<Vector>::setPosition(std::int64_t id, Vector value) {
    points[slotOf(id)].position = value;
}

template <typename Vector> float Graph<Vector>::getWeight(std::int64_t id) const {
    return points[slotOf(id)].weight;
}

template <typename Vector> void Graph<Vector>::setWeight(std::int64_t id, float value) {
    requireWeight(value);
    points[slotOf(id)].weight = value;
}

template <typename Vector> bool Graph<Vector>::isEnabled(std::int64_t id) const {
    return points[slotOf(id)].enabled;
}

template <typename Vector> void Graph<Vector>::setEnabled(std::int64_t id, bool value) {
    points[slotOf(id)].enabled = value;
}

template <typename Vector> void Graph<Vector>::connect(std::int64_t from, std::int64_t to, const ConnectOptions& options) {
    const std::uint32_t source = slotOf(from);
    const std::uint32_t target = slotOf(to);
    if (source == target) {
        throw std::invalid_argument("A graph point cannot connect to itself.");
    }

    if (std::ranges::find(points[source].outgoing, target) == points[source].outgoing.end()) {
        points[source].outgoing.push_back(target);
        points[target].incoming.push_back(source);
    }

    if (options.bidirectional) {
        connect(to, from, {.bidirectional = false});
    }
}

template <typename Vector> void Graph<Vector>::disconnect(std::int64_t from, std::int64_t to, const ConnectOptions& options) {
    const std::uint32_t source = slotOf(from);
    const std::uint32_t target = slotOf(to);
    std::erase(points[source].outgoing, target);
    std::erase(points[target].incoming, source);

    if (options.bidirectional) {
        disconnect(to, from, {.bidirectional = false});
    }
}

template <typename Vector> bool Graph<Vector>::isConnected(std::int64_t from, std::int64_t to) const {
    const std::vector<std::uint32_t>& outgoing = points[slotOf(from)].outgoing;
    return std::ranges::find(outgoing, slotOf(to)) != outgoing.end();
}

template <typename Vector> void Graph<Vector>::getNeighbors(std::int64_t id, std::vector<std::int64_t>& ids) const {
    ids.clear();
    for (const std::uint32_t target : points[slotOf(id)].outgoing) {
        ids.push_back(points[target].id);
    }
}

template <typename Vector> void Graph<Vector>::getPoints(std::vector<std::int64_t>& ids) const {
    ids.clear();
    for (const auto& [id, slot] : slots) {
        ids.push_back(id);
    }

    std::ranges::sort(ids);
}

template <typename Vector> std::optional<std::int64_t> Graph<Vector>::getClosestPoint(Vector position, const PointQuery& query) const {
    std::optional<std::int64_t> closest;
    float closestDistance = std::numeric_limits<float>::infinity();
    for (const auto& [id, slot] : slots) {
        const Point& point = points[slot];
        if (!point.enabled && !query.includeDisabled) {
            continue;
        }

        const float distance = Vector::distanceSquared(point.position, position);
        if (distance < closestDistance || (distance == closestDistance && (!closest || id < *closest))) {
            closestDistance = distance;
            closest = id;
        }
    }

    return closest;
}

} // namespace haylen::navigation
