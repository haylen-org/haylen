#include "haylen/2d/navigation/HierarchicalPathfinder2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace haylen::navigation2d {

const HierarchicalPathfinder2D::Options HierarchicalPathfinder2D::kDefaultOptions{};

HierarchicalPathfinder2D::HierarchicalPathfinder2D(const NavGrid2D& grid, const Options& value) : options(value), width(grid.getWidth()), height(grid.getHeight()) {
    requireValid(grid, value);

    const int size = value.clusterSize;
    clustersX = (width - 1) / size + 1;
    clustersY = (height - 1) / size + 1;
    clusterNodes.resize(static_cast<std::size_t>(clustersX) * static_cast<std::size_t>(clustersY));
    horizontalBorders.resize(static_cast<std::size_t>(clustersX - 1) * static_cast<std::size_t>(clustersY));
    verticalBorders.resize(static_cast<std::size_t>(clustersX) * static_cast<std::size_t>(clustersY - 1));
    localColumns = std::min(size, width);
    local.resize(static_cast<std::size_t>(localColumns) * static_cast<std::size_t>(std::min(size, height)));
    rebuild(grid);
}

void HierarchicalPathfinder2D::requireValid(const NavGrid2D& grid, const Options& value) {
    if (grid.getLayout().topology != NavGrid2D::Topology::Square) {
        throw std::invalid_argument("Hierarchical path finding needs a square grid.");
    }

    if (value.clusterSize < 2) {
        throw std::invalid_argument("Hierarchical path finding needs clusters of at least 2 cells.");
    }
}

core::TaskHandle HierarchicalPathfinder2D::buildAsync(core::JobSystem& jobs, std::shared_ptr<const NavGrid2D> grid, const Options& value, BuildCallback callback, core::Lifetime owner) {
    requireValid(*grid, value);

    // clang-format off
    return jobs.run([grid = std::move(grid), value] {
        return HierarchicalPathfinder2D(*grid, value);
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

void HierarchicalPathfinder2D::requireGrid(const NavGrid2D& grid) const {
    if (grid.getWidth() != width || grid.getHeight() != height) {
        throw std::invalid_argument("A hierarchical path finder only works with a grid of the size it was built on.");
    }
}

bool HierarchicalPathfinder2D::isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept {
    return lhs.estimate != rhs.estimate ? lhs.estimate > rhs.estimate : lhs.index > rhs.index;
}

int HierarchicalPathfinder2D::clusterOf(spatial2d::Cell2D cell) const noexcept {
    return (cell.y / options.clusterSize) * clustersX + cell.x / options.clusterSize;
}

HierarchicalPathfinder2D::Bounds HierarchicalPathfinder2D::boundsOf(int cluster) const noexcept {
    const int size = options.clusterSize;
    const int left = (cluster % clustersX) * size;
    const int top = (cluster / clustersX) * size;
    return {.left = left, .top = top, .right = left + std::min(size, width - left), .bottom = top + std::min(size, height - top)};
}

void HierarchicalPathfinder2D::rebuild(const NavGrid2D& grid) {
    requireGrid(grid);
    std::vector<int> all(clusterNodes.size());
    std::iota(all.begin(), all.end(), 0);
    rebuildClusters(grid, all);
}

void HierarchicalPathfinder2D::update(const NavGrid2D& grid, spatial2d::Cell2D first, spatial2d::Cell2D last) {
    requireGrid(grid);
    const int left = std::clamp(std::min(first.x, last.x), 0, width - 1) / options.clusterSize;
    const int right = std::clamp(std::max(first.x, last.x), 0, width - 1) / options.clusterSize;
    const int top = std::clamp(std::min(first.y, last.y), 0, height - 1) / options.clusterSize;
    const int bottom = std::clamp(std::max(first.y, last.y), 0, height - 1) / options.clusterSize;
    std::vector<int> dirty;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            dirty.push_back(y * clustersX + x);
        }
    }

    rebuildClusters(grid, dirty);
}

std::int32_t HierarchicalPathfinder2D::addNode(const NavGrid2D& grid, spatial2d::Cell2D cell, int cluster) {
    std::int32_t id = 0;
    if (freeNodes.empty()) {
        id = static_cast<std::int32_t>(nodes.size());
        nodes.emplace_back();
    } else {
        id = freeNodes.back();
        freeNodes.pop_back();
    }

    Node& node = nodes[static_cast<std::size_t>(id)];
    node.cell = static_cast<std::int32_t>(grid.indexOf(cell));
    node.cluster = cluster;
    node.edges.clear();
    clusterNodes[static_cast<std::size_t>(cluster)].push_back(id);
    return id;
}

void HierarchicalPathfinder2D::removeBorder(std::vector<std::int32_t>& border) {
    for (const std::int32_t id : border) {
        Node& node = nodes[static_cast<std::size_t>(id)];
        std::erase(clusterNodes[static_cast<std::size_t>(node.cluster)], id);
        node.edges.clear();
        freeNodes.push_back(id);
    }

    border.clear();
}

void HierarchicalPathfinder2D::createBorder(const NavGrid2D& grid, int first, int second, bool horizontal, std::vector<std::int32_t>& border) {
    const Bounds bounds = boundsOf(first);
    const int start = horizontal ? bounds.top : bounds.left;
    const int end = horizontal ? bounds.bottom : bounds.right;
    const auto pairAt = [&](int along, bool secondSide) { return horizontal ? spatial2d::Cell2D{bounds.right - (secondSide ? 0 : 1), along} : spatial2d::Cell2D{along, bounds.bottom - (secondSide ? 0 : 1)}; };

    // Each run of cells open on both sides of the border becomes an entrance, crossed in its middle when short and at both ends when long.
    // clang-format off
    const auto addEntrance = [&](int from, int to) {
        const int length = to - from + 1;
        const std::array<int, 2> crossings{length < kLongEntrance ? from + length / 2 : from, to};
        for (std::size_t crossing = 0; crossing < (length < kLongEntrance ? 1U : 2U); ++crossing) {
            const int along = crossings[crossing];
            const spatial2d::Cell2D near = pairAt(along, false);
            const spatial2d::Cell2D far = pairAt(along, true);
            const std::int32_t nearNode = addNode(grid, near, first);
            const std::int32_t farNode = addNode(grid, far, second);
            nodes[static_cast<std::size_t>(nearNode)].edges.push_back({.target = farNode, .cost = grid.getCostAt(grid.indexOf(far)), .inter = true});
            nodes[static_cast<std::size_t>(farNode)].edges.push_back({.target = nearNode, .cost = grid.getCostAt(grid.indexOf(near)), .inter = true});
            border.push_back(nearNode);
            border.push_back(farNode);
        }
    };
    // clang-format on

    int runStart = -1;
    for (int along = start; along <= end; ++along) {
        const bool passable = along < end && grid.isWalkable(pairAt(along, false)) && grid.isWalkable(pairAt(along, true));
        if (passable && runStart < 0) {
            runStart = along;
        } else if (!passable && runStart >= 0) {
            addEntrance(runStart, along - 1);
            runStart = -1;
        }
    }
}

void HierarchicalPathfinder2D::connectInside(const NavGrid2D& grid, int cluster) {
    const Bounds bounds = boundsOf(cluster);
    const std::vector<std::int32_t>& members = clusterNodes[static_cast<std::size_t>(cluster)];
    for (const std::int32_t member : members) {
        std::erase_if(nodes[static_cast<std::size_t>(member)].edges, [](const Edge& edge) { return !edge.inter; });
    }

    for (const std::int32_t from : members) {
        searchLocal(grid, bounds, grid.cellAt(static_cast<std::size_t>(nodes[static_cast<std::size_t>(from)].cell)), false, -1);

        for (const std::int32_t to : members) {
            const float score = localScore(bounds, grid.cellAt(static_cast<std::size_t>(nodes[static_cast<std::size_t>(to)].cell)));
            if (to != from && std::isfinite(score)) {
                nodes[static_cast<std::size_t>(from)].edges.push_back({.target = to, .cost = score});
            }
        }
    }
}

void HierarchicalPathfinder2D::rebuildClusters(const NavGrid2D& grid, std::span<const int> dirty) {
    std::vector<std::uint8_t> horizontal(horizontalBorders.size(), 0);
    std::vector<std::uint8_t> vertical(verticalBorders.size(), 0);
    std::vector<std::uint8_t> reconnect(clusterNodes.size(), 0);

    // A cluster owns the entrances on its four sides, which are shared with its neighbors, so the neighbors reconnect their paths too.
    for (const int cluster : dirty) {
        const int x = cluster % clustersX;
        const int y = cluster / clustersX;
        reconnect[static_cast<std::size_t>(cluster)] = 1;

        if (x + 1 < clustersX) {
            horizontal[static_cast<std::size_t>(y * (clustersX - 1) + x)] = 1;
            reconnect[static_cast<std::size_t>(cluster + 1)] = 1;
        }

        if (x > 0) {
            horizontal[static_cast<std::size_t>(y * (clustersX - 1) + x - 1)] = 1;
            reconnect[static_cast<std::size_t>(cluster - 1)] = 1;
        }

        if (y + 1 < clustersY) {
            vertical[static_cast<std::size_t>(y * clustersX + x)] = 1;
            reconnect[static_cast<std::size_t>(cluster + clustersX)] = 1;
        }

        if (y > 0) {
            vertical[static_cast<std::size_t>((y - 1) * clustersX + x)] = 1;
            reconnect[static_cast<std::size_t>(cluster - clustersX)] = 1;
        }
    }

    for (std::size_t border = 0; border < horizontal.size(); ++border) {
        if (horizontal[border] != 0) {
            removeBorder(horizontalBorders[border]);
        }
    }

    for (std::size_t border = 0; border < vertical.size(); ++border) {
        if (vertical[border] != 0) {
            removeBorder(verticalBorders[border]);
        }
    }

    for (std::size_t border = 0; border < horizontal.size(); ++border) {
        if (horizontal[border] != 0) {
            const int cluster = static_cast<int>(border) / (clustersX - 1) * clustersX + static_cast<int>(border) % (clustersX - 1);
            createBorder(grid, cluster, cluster + 1, true, horizontalBorders[border]);
        }
    }

    for (std::size_t border = 0; border < vertical.size(); ++border) {
        if (vertical[border] != 0) {
            const auto cluster = static_cast<int>(border);
            createBorder(grid, cluster, cluster + clustersX, false, verticalBorders[border]);
        }
    }

    for (std::size_t cluster = 0; cluster < reconnect.size(); ++cluster) {
        if (reconnect[cluster] != 0) {
            connectInside(grid, static_cast<int>(cluster));
        }
    }
}

std::int32_t HierarchicalPathfinder2D::localIndex(const Bounds& bounds, spatial2d::Cell2D cell) const noexcept {
    return (cell.y - bounds.top) * localColumns + (cell.x - bounds.left);
}

float HierarchicalPathfinder2D::localScore(const Bounds& bounds, spatial2d::Cell2D cell) const noexcept {
    const LocalNode& node = local[static_cast<std::size_t>(localIndex(bounds, cell))];
    return node.visit == localVisit ? node.score : std::numeric_limits<float>::infinity();
}

bool HierarchicalPathfinder2D::searchLocal(const NavGrid2D& grid, const Bounds& bounds, spatial2d::Cell2D source, bool backward, std::int32_t target) {
    ++localVisit;
    if (localVisit == 0) {
        std::ranges::fill(local, LocalNode{});
        localVisit = 1;
    }

    // clang-format off
    const auto stateOf = [this](std::int32_t index) -> LocalNode& {
        LocalNode& node = local[static_cast<std::size_t>(index)];
        if (node.visit != localVisit) {
            node = {.visit = localVisit};
        }

        return node;
    };
    // clang-format on

    open.clear();
    const std::int32_t sourceIndex = localIndex(bounds, source);
    stateOf(sourceIndex).score = 0.0F;
    open.push_back({.estimate = 0.0F, .index = sourceIndex});
    while (!open.empty()) {
        std::ranges::pop_heap(open, &HierarchicalPathfinder2D::isWorse);
        const OpenNode current = open.back();
        open.pop_back();
        const float score = stateOf(current.index).score;
        if (current.estimate > score) {
            continue;
        }

        if (current.index == target) {
            return true;
        }

        // Walking backward toward the source steps into the current cell, and walking forward steps into the neighbor.
        const spatial2d::Cell2D cell{bounds.left + current.index % localColumns, bounds.top + current.index / localColumns};
        const float entry = grid.getCostAt(grid.indexOf(cell));
        // clang-format off
        grid.forEachStep(cell, options.diagonal, [&](spatial2d::Cell2D next, float length) {
            if (!bounds.contains(next)) {
                return;
            }

            const std::int32_t nextIndex = localIndex(bounds, next);
            LocalNode& state = stateOf(nextIndex);
            const float candidate = score + length * (backward ? entry : grid.getCostAt(grid.indexOf(next)));
            if (candidate < state.score) {
                state.score = candidate;
                state.parent = current.index;
                open.push_back({.estimate = candidate, .index = nextIndex});
                std::ranges::push_heap(open, &HierarchicalPathfinder2D::isWorse);
            }
        });
        // clang-format on
    }

    return false;
}

void HierarchicalPathfinder2D::appendCell(spatial2d::Cell2D cell) {
    if (path.empty() || path.back() != cell) {
        path.push_back(cell);
    }
}

void HierarchicalPathfinder2D::appendLocalPath(const Bounds& bounds, spatial2d::Cell2D cell) {
    const std::size_t begin = path.size();

    for (std::int32_t index = localIndex(bounds, cell); index >= 0; index = local[static_cast<std::size_t>(index)].parent) {
        path.push_back({bounds.left + index % localColumns, bounds.top + index / localColumns});
    }

    std::reverse(path.begin() + static_cast<std::ptrdiff_t>(begin), path.end());

    if (begin > 0 && path[begin] == path[begin - 1]) {
        path.erase(path.begin() + static_cast<std::ptrdiff_t>(begin));
    }
}

std::span<const spatial2d::Cell2D> HierarchicalPathfinder2D::findPath(const NavGrid2D& grid, spatial2d::Cell2D start, spatial2d::Cell2D goal) {
    requireGrid(grid);
    path.clear();
    cost = std::numeric_limits<float>::infinity();

    if (!grid.isWalkable(start) || !grid.isWalkable(goal)) {
        return {};
    }

    if (start == goal) {
        path.push_back(start);
        cost = 0.0F;
        return path;
    }

    const int startCluster = clusterOf(start);
    const int goalCluster = clusterOf(goal);
    const Bounds startBounds = boundsOf(startCluster);
    const Bounds goalBounds = boundsOf(goalCluster);

    // A path inside one cluster may never need to leave it, so the local path competes with the abstract one.
    float localCost = std::numeric_limits<float>::infinity();
    if (startCluster == goalCluster && searchLocal(grid, startBounds, start, false, localIndex(startBounds, goal))) {
        localCost = localScore(startBounds, goal);
    }

    // The goal joins the abstract graph as one more node, reached from every entrance of its cluster.
    const std::size_t goalNode = nodes.size();
    goalCosts.assign(nodes.size(), std::numeric_limits<float>::infinity());
    searchLocal(grid, goalBounds, goal, true, -1);

    for (const std::int32_t id : clusterNodes[static_cast<std::size_t>(goalCluster)]) {
        goalCosts[static_cast<std::size_t>(id)] = localScore(goalBounds, grid.cellAt(static_cast<std::size_t>(nodes[static_cast<std::size_t>(id)].cell)));
    }

    // The start seeds the search with the cost of reaching every entrance of its cluster.
    abstractScores.assign(nodes.size() + 1, std::numeric_limits<float>::infinity());
    abstractParents.assign(nodes.size() + 1, -1);
    abstractClosed.assign(nodes.size() + 1, 0);
    const NavGrid2D::Heuristic heuristic = options.diagonal ? NavGrid2D::Heuristic::Octile : NavGrid2D::Heuristic::Manhattan;
    searchLocal(grid, startBounds, start, false, -1);

    for (const std::int32_t id : clusterNodes[static_cast<std::size_t>(startCluster)]) {
        const spatial2d::Cell2D cell = grid.cellAt(static_cast<std::size_t>(nodes[static_cast<std::size_t>(id)].cell));
        const float score = localScore(startBounds, cell);
        if (std::isfinite(score)) {
            abstractScores[static_cast<std::size_t>(id)] = score;
            open.push_back({.estimate = score + grid.estimate(cell, goal, heuristic), .index = id});
        }
    }

    std::ranges::make_heap(open, &HierarchicalPathfinder2D::isWorse);

    // clang-format off
    const auto relax = [&](std::int32_t target, float score, std::int32_t parent, float remaining) {
        if (abstractClosed[static_cast<std::size_t>(target)] != 0 || score >= abstractScores[static_cast<std::size_t>(target)]) {
            return;
        }

        abstractScores[static_cast<std::size_t>(target)] = score;
        abstractParents[static_cast<std::size_t>(target)] = parent;
        open.push_back({.estimate = score + remaining, .index = target});
        std::ranges::push_heap(open, &HierarchicalPathfinder2D::isWorse);
    };
    // clang-format on
    while (!open.empty()) {
        std::ranges::pop_heap(open, &HierarchicalPathfinder2D::isWorse);
        const OpenNode current = open.back();
        open.pop_back();
        const auto index = static_cast<std::size_t>(current.index);
        if (abstractClosed[index] != 0) {
            continue;
        }

        abstractClosed[index] = 1;

        if (index == goalNode) {
            break;
        }

        const float score = abstractScores[index];
        if (std::isfinite(goalCosts[index])) {
            relax(static_cast<std::int32_t>(goalNode), score + goalCosts[index], current.index, 0.0F);
        }

        for (const Edge& edge : nodes[index].edges) {
            const spatial2d::Cell2D cell = grid.cellAt(static_cast<std::size_t>(nodes[static_cast<std::size_t>(edge.target)].cell));
            relax(edge.target, score + edge.cost, current.index, grid.estimate(cell, goal, heuristic));
        }
    }

    const float abstractCost = abstractScores[goalNode];
    if (!std::isfinite(abstractCost) && !std::isfinite(localCost)) {
        return {};
    }

    if (localCost <= abstractCost) {
        searchLocal(grid, startBounds, start, false, localIndex(startBounds, goal));
        appendLocalPath(startBounds, goal);
        cost = localCost;
        return path;
    }

    route.clear();
    for (std::int32_t node = abstractParents[goalNode]; node >= 0; node = abstractParents[static_cast<std::size_t>(node)]) {
        route.push_back(node);
    }

    std::ranges::reverse(route);

    if (!refineRoute(grid, start, goal)) {
        path.clear();
        return {};
    }

    cost = abstractCost;
    return path;
}

bool HierarchicalPathfinder2D::refineRoute(const NavGrid2D& grid, spatial2d::Cell2D start, spatial2d::Cell2D goal) {
    const auto cellOf = [this, &grid](std::int32_t node) { return grid.cellAt(static_cast<std::size_t>(nodes[static_cast<std::size_t>(node)].cell)); };

    // Crossings between clusters are single steps, and paths inside a cluster come from a local search. Cells that changed without an update can break either.
    const Bounds startBounds = boundsOf(clusterOf(start));
    if (!searchLocal(grid, startBounds, start, false, localIndex(startBounds, cellOf(route.front())))) {
        return false;
    }

    appendLocalPath(startBounds, cellOf(route.front()));
    for (std::size_t step = 1; step < route.size(); ++step) {
        const Node& from = nodes[static_cast<std::size_t>(route[step - 1])];
        const Node& to = nodes[static_cast<std::size_t>(route[step])];
        const spatial2d::Cell2D cell = cellOf(route[step]);
        if (from.cluster != to.cluster) {
            if (!grid.isWalkable(cell)) {
                return false;
            }

            appendCell(cell);
            continue;
        }

        const Bounds bounds = boundsOf(from.cluster);
        if (!searchLocal(grid, bounds, cellOf(route[step - 1]), false, localIndex(bounds, cell))) {
            return false;
        }

        appendLocalPath(bounds, cell);
    }

    const Bounds goalBounds = boundsOf(clusterOf(goal));
    if (!searchLocal(grid, goalBounds, cellOf(route.back()), false, localIndex(goalBounds, goal))) {
        return false;
    }

    appendLocalPath(goalBounds, goal);
    return true;
}

} // namespace haylen::navigation2d
