#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "haylen/navigation/Graph.hpp"

namespace haylen::navigation {

// Finds paths through a waypoint graph with A* and measures the cost from one point to all others with Dijkstra, stepping around disabled points. It keeps its buffers between searches. The dimensions take it as `navigation2d::GraphSearch2D` and `navigation3d::GraphSearch3D`.
template <typename Vector> class GraphSearch {
  public:
    // Returns the point ids from start to goal, both included, or an empty path when either end is disabled or the goal is unreachable. The path stays valid until the next search.
    std::span<const std::int64_t> findPath(const Graph<Vector>& graph, std::int64_t start, std::int64_t goal);

    // Returns the cost of the last path found, which is infinite when there was none.
    [[nodiscard]] float getCost() const noexcept {
        return cost;
    }

    // Measures the cost of the cheapest path from the source to every point, which `getDistance` reads until the next search.
    void computeDistances(const Graph<Vector>& graph, std::int64_t source);

    // Returns the cost from the last source to the point, which is infinite when the point is unreachable or disabled.
    [[nodiscard]] float getDistance(const Graph<Vector>& graph, std::int64_t id) const;

  private:
    struct OpenNode {
        float estimate = 0.0F;
        std::uint32_t slot = 0;
    };

    struct Node {
        float score = std::numeric_limits<float>::infinity();
        std::int32_t parent = -1;
        std::uint32_t visit = 0;
        bool closed = false;
    };

    [[nodiscard]] static bool isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept;
    void begin(std::size_t slots);
    [[nodiscard]] Node& at(std::uint32_t slot);

    // Runs A* toward the goal slot, or Dijkstra over the whole graph when there is no goal.
    void search(const Graph<Vector>& graph, std::uint32_t start, std::int64_t goal, bool toGoal);

    std::vector<Node> nodes;
    std::uint32_t visit = 0;
    std::vector<OpenNode> open;
    std::vector<std::int64_t> path;
    float cost = std::numeric_limits<float>::infinity();
};

template <typename Vector> bool GraphSearch<Vector>::isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept {
    return lhs.estimate != rhs.estimate ? lhs.estimate > rhs.estimate : lhs.slot > rhs.slot;
}

template <typename Vector> void GraphSearch<Vector>::begin(std::size_t slots) {
    if (nodes.size() < slots) {
        nodes.resize(slots);
    }

    ++visit;
    if (visit == 0) {
        std::ranges::fill(nodes, Node{});
        visit = 1;
    }

    open.clear();
}

template <typename Vector> typename GraphSearch<Vector>::Node& GraphSearch<Vector>::at(std::uint32_t slot) {
    Node& node = nodes[slot];
    if (node.visit != visit) {
        node = {.visit = visit};
    }

    return node;
}

template <typename Vector> void GraphSearch<Vector>::search(const Graph<Vector>& graph, std::uint32_t start, std::int64_t goal, bool toGoal) {
    begin(graph.points.size());
    const Vector target = toGoal ? graph.getPosition(goal) : Vector{};
    const std::uint32_t goalSlot = toGoal ? graph.slotOf(goal) : start;
    at(start).score = 0.0F;
    open.push_back({.estimate = toGoal ? Vector::distance(graph.points[start].position, target) : 0.0F, .slot = start});

    while (!open.empty()) {
        std::ranges::pop_heap(open, &GraphSearch::isWorse);
        const OpenNode current = open.back();
        open.pop_back();
        Node& node = at(current.slot);
        if (node.closed) {
            continue;
        }

        node.closed = true;

        if (toGoal && current.slot == goalSlot) {
            return;
        }

        const typename Graph<Vector>::Point& point = graph.points[current.slot];
        for (const std::uint32_t next : point.outgoing) {
            const typename Graph<Vector>::Point& neighbor = graph.points[next];
            Node& state = at(next);
            if (!neighbor.enabled || state.closed) {
                continue;
            }

            const float score = node.score + Vector::distance(point.position, neighbor.position) * neighbor.weight;
            if (score >= state.score) {
                continue;
            }

            state.score = score;
            state.parent = static_cast<std::int32_t>(current.slot);
            open.push_back({.estimate = score + (toGoal ? Vector::distance(neighbor.position, target) : 0.0F), .slot = next});
            std::ranges::push_heap(open, &GraphSearch::isWorse);
        }
    }
}

template <typename Vector> std::span<const std::int64_t> GraphSearch<Vector>::findPath(const Graph<Vector>& graph, std::int64_t start, std::int64_t goal) {
    const std::uint32_t startSlot = graph.slotOf(start);
    const std::uint32_t goalSlot = graph.slotOf(goal);
    path.clear();
    cost = std::numeric_limits<float>::infinity();

    if (!graph.points[startSlot].enabled || !graph.points[goalSlot].enabled) {
        return {};
    }

    search(graph, startSlot, goal, true);
    const Node& end = at(goalSlot);
    if (!end.closed) {
        return {};
    }

    cost = end.score;

    for (std::int32_t slot = static_cast<std::int32_t>(goalSlot); slot >= 0; slot = at(static_cast<std::uint32_t>(slot)).parent) {
        path.push_back(graph.points[static_cast<std::size_t>(slot)].id);
    }

    std::ranges::reverse(path);
    return path;
}

template <typename Vector> void GraphSearch<Vector>::computeDistances(const Graph<Vector>& graph, std::int64_t source) {
    const std::uint32_t slot = graph.slotOf(source);
    path.clear();
    cost = std::numeric_limits<float>::infinity();

    if (graph.points[slot].enabled) {
        search(graph, slot, source, false);
        return;
    }

    begin(graph.points.size());
}

template <typename Vector> float GraphSearch<Vector>::getDistance(const Graph<Vector>& graph, std::int64_t id) const {
    const std::uint32_t slot = graph.slotOf(id);
    if (slot >= nodes.size() || nodes[slot].visit != visit) {
        return std::numeric_limits<float>::infinity();
    }

    return nodes[slot].score;
}

} // namespace haylen::navigation
