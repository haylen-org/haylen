#include "haylen/2d/navigation/GridSearch2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include <utility>

namespace haylen::navigation2d {

const GridSearch2D::Options GridSearch2D::kDefaultOptions{};

bool GridSearch2D::isWorse(const OpenNode& lhs, const OpenNode& rhs) noexcept {
    if (lhs.estimate != rhs.estimate) {
        return lhs.estimate > rhs.estimate;
    }

    if (lhs.heuristic != rhs.heuristic) {
        return lhs.heuristic > rhs.heuristic;
    }

    return lhs.cell > rhs.cell;
}

void GridSearch2D::requireValid(const NavGrid2D& grid, const Options& options) {
    if (!(options.weight >= 1.0F) || !std::isfinite(options.weight)) {
        throw std::invalid_argument("A search weight must be finite and at least 1.");
    }

    const bool hexagonal = grid.getLayout().topology == NavGrid2D::Topology::Hexagonal;
    if (hexagonal && options.heuristic) {
        throw std::invalid_argument("Hexagonal grids count hex steps and take no heuristic.");
    }

    if (options.jumpPoint && hexagonal) {
        throw std::invalid_argument("Jump point search needs a square or staggered grid.");
    }

    if (options.jumpPoint && !grid.hasUniformCost()) {
        throw std::invalid_argument("Jump point search needs a grid where every cell costs 1.");
    }
}

core::TaskHandle GridSearch2D::findPathAsync(core::JobSystem& jobs, std::shared_ptr<const NavGrid2D> grid, spatial2d::Cell2D start, spatial2d::Cell2D goal, const Options& options, PathCallback callback, core::Lifetime owner) {
    requireValid(*grid, options);

    // clang-format off
    return jobs.run([grid = std::move(grid), start, goal, options] {
        GridSearch2D search;
        const std::span<const spatial2d::Cell2D> path = search.findPath(*grid, start, goal, options);
        return std::vector<spatial2d::Cell2D>(path.begin(), path.end());
    }, std::move(callback), {.owner = std::move(owner)});
    // clang-format on
}

void GridSearch2D::begin(std::size_t cells) {
    if (nodes.size() < cells) {
        nodes.resize(cells);
    }

    ++visit;
    if (visit == 0) {
        std::ranges::fill(nodes, Node{});
        visit = 1;
    }

    open.clear();
}

GridSearch2D::Node& GridSearch2D::at(std::int32_t cell) {
    Node& node = nodes[static_cast<std::size_t>(cell)];
    if (node.visit != visit) {
        node = {.visit = visit};
    }

    return node;
}

void GridSearch2D::push(const OpenNode& node) {
    open.push_back(node);
    std::ranges::push_heap(open, &GridSearch2D::isWorse);
}

GridSearch2D::OpenNode GridSearch2D::pop() {
    std::ranges::pop_heap(open, &GridSearch2D::isWorse);
    const OpenNode node = open.back();
    open.pop_back();
    return node;
}

std::span<const spatial2d::Cell2D> GridSearch2D::findPath(const NavGrid2D& grid, spatial2d::Cell2D start, spatial2d::Cell2D goal, const Options& options) {
    requireValid(grid, options);
    path.clear();
    cost = std::numeric_limits<float>::infinity();
    expanded = 0;

    if (!grid.isWalkable(start) || !grid.isWalkable(goal)) {
        return {};
    }

    if (start == goal) {
        path.push_back(start);
        cost = 0.0F;
        return path;
    }

    begin(grid.getCellCount());
    const NavGrid2D::Heuristic heuristic = options.heuristic.value_or(options.diagonal ? NavGrid2D::Heuristic::Octile : NavGrid2D::Heuristic::Manhattan);
    if (options.jumpPoint) {
        searchJumpPoints(grid, start, goal, options, heuristic);
    } else {
        searchAStar(grid, start, goal, options, heuristic);
    }

    const auto goalIndex = static_cast<std::int32_t>(grid.indexOf(goal));
    if (!at(goalIndex).closed) {
        return {};
    }

    cost = at(goalIndex).score;
    buildPath(grid, goalIndex, options.jumpPoint);

    if (options.smooth) {
        grid.smoothPath(path);
    }

    return path;
}

void GridSearch2D::searchAStar(const NavGrid2D& grid, spatial2d::Cell2D start, spatial2d::Cell2D goal, const Options& options, NavGrid2D::Heuristic heuristic) {
    const auto startIndex = static_cast<std::int32_t>(grid.indexOf(start));
    const auto goalIndex = static_cast<std::int32_t>(grid.indexOf(goal));
    const float startHeuristic = grid.estimate(start, goal, heuristic);
    at(startIndex).score = 0.0F;
    push({.estimate = startHeuristic * options.weight, .heuristic = startHeuristic, .cell = startIndex});

    while (!open.empty()) {
        const OpenNode current = pop();
        Node& node = at(current.cell);
        if (node.closed) {
            continue;
        }

        node.closed = true;
        ++expanded;

        if (current.cell == goalIndex) {
            return;
        }

        const float score = node.score;
        // clang-format off
        grid.forEachStep(grid.cellAt(static_cast<std::size_t>(current.cell)), options.diagonal, [&](spatial2d::Cell2D next, float length) {
            const auto nextIndex = static_cast<std::int32_t>(grid.indexOf(next));
            Node& neighbor = at(nextIndex);
            const float tentative = score + length * grid.getCostAt(static_cast<std::size_t>(nextIndex));
            if (neighbor.closed || tentative >= neighbor.score) {
                return;
            }

            neighbor.score = tentative;
            neighbor.parent = current.cell;
            const float remaining = grid.estimate(next, goal, heuristic);
            push({.estimate = tentative + remaining * options.weight, .heuristic = remaining, .cell = nextIndex});
        });
        // clang-format on
    }
}

std::size_t GridSearch2D::prunedNeighbors(const NavGrid2D& grid, spatial2d::Cell2D point, std::optional<spatial2d::Cell2D> parent, bool diagonal, std::array<spatial2d::Cell2D, 8>& candidates) {
    const auto passable = [&grid](int x, int y) { return grid.isWalkable(grid.fromLattice({x, y})); };
    const int x = point.x;
    const int y = point.y;
    std::size_t count = 0;
    const auto add = [&](int nextX, int nextY) { candidates[count++] = {nextX, nextY}; };

    // The start has no direction yet, so every natural neighbor is a candidate.
    if (!parent) {
        grid.forEachStep(grid.fromLattice(point), diagonal, [&](spatial2d::Cell2D next, float) { candidates[count++] = grid.toLattice(next); });
        return count;
    }

    const int dx = (x > parent->x) - (x < parent->x);
    const int dy = (y > parent->y) - (y < parent->y);
    if (!diagonal) {
        const spatial2d::Cell2D sideA = dx != 0 ? spatial2d::Cell2D{x, y - 1} : spatial2d::Cell2D{x - 1, y};
        const spatial2d::Cell2D sideB = dx != 0 ? spatial2d::Cell2D{x, y + 1} : spatial2d::Cell2D{x + 1, y};

        for (const spatial2d::Cell2D next : {sideA, sideB, spatial2d::Cell2D{x + dx, y + dy}}) {
            if (passable(next.x, next.y)) {
                add(next.x, next.y);
            }
        }

        return count;
    }

    if (dx != 0 && dy != 0) {
        const bool alongY = passable(x, y + dy);
        const bool alongX = passable(x + dx, y);

        if (alongY) {
            add(x, y + dy);
        }

        if (alongX) {
            add(x + dx, y);
        }

        if (alongY && alongX) {
            add(x + dx, y + dy);
        }

        return count;
    }

    // A straight move keeps going and may also turn to either side, where diagonal turns need the cell ahead open.
    const spatial2d::Cell2D ahead{x + dx, y + dy};
    const spatial2d::Cell2D sideA = dx != 0 ? spatial2d::Cell2D{x, y + 1} : spatial2d::Cell2D{x + 1, y};
    const spatial2d::Cell2D sideB = dx != 0 ? spatial2d::Cell2D{x, y - 1} : spatial2d::Cell2D{x - 1, y};
    const bool aheadOpen = passable(ahead.x, ahead.y);
    const bool sideAOpen = passable(sideA.x, sideA.y);
    const bool sideBOpen = passable(sideB.x, sideB.y);
    if (aheadOpen) {
        add(ahead.x, ahead.y);

        if (sideAOpen) {
            add(sideA.x + dx, sideA.y + dy);
        }

        if (sideBOpen) {
            add(sideB.x + dx, sideB.y + dy);
        }
    }

    if (sideAOpen) {
        add(sideA.x, sideA.y);
    }

    if (sideBOpen) {
        add(sideB.x, sideB.y);
    }

    return count;
}

std::optional<spatial2d::Cell2D> GridSearch2D::jump(const NavGrid2D& grid, spatial2d::Cell2D point, spatial2d::Cell2D direction, spatial2d::Cell2D goal, bool diagonal) {
    const auto passable = [&grid](int x, int y) { return grid.isWalkable(grid.fromLattice({x, y})); };
    const int dx = direction.x;
    const int dy = direction.y;
    for (;;) {
        const int x = point.x;
        const int y = point.y;
        if (!passable(x, y)) {
            return std::nullopt;
        }

        if (point == goal) {
            return point;
        }

        // A point is a jump point when a wall beside the path forces a turn, or when a diagonal move can reach one by going straight.
        if (dx != 0 && dy != 0) {
            if (jump(grid, {x + dx, y}, {dx, 0}, goal, diagonal) || jump(grid, {x, y + dy}, {0, dy}, goal, diagonal)) {
                return point;
            }

            if (!passable(x + dx, y) || !passable(x, y + dy)) {
                return std::nullopt;
            }
        } else if (dx != 0) {
            if ((passable(x, y - 1) && !passable(x - dx, y - 1)) || (passable(x, y + 1) && !passable(x - dx, y + 1))) {
                return point;
            }
        } else {
            if ((passable(x - 1, y) && !passable(x - 1, y - dy)) || (passable(x + 1, y) && !passable(x + 1, y - dy))) {
                return point;
            }

            if (!diagonal && (jump(grid, {x + 1, y}, {1, 0}, goal, diagonal) || jump(grid, {x - 1, y}, {-1, 0}, goal, diagonal))) {
                return point;
            }
        }

        point = {x + dx, y + dy};
    }
}

void GridSearch2D::searchJumpPoints(const NavGrid2D& grid, spatial2d::Cell2D start, spatial2d::Cell2D goal, const Options& options, NavGrid2D::Heuristic heuristic) {
    const auto startIndex = static_cast<std::int32_t>(grid.indexOf(start));
    const auto goalIndex = static_cast<std::int32_t>(grid.indexOf(goal));
    const spatial2d::Cell2D goalPoint = grid.toLattice(goal);
    const float startHeuristic = grid.estimate(start, goal, heuristic);
    at(startIndex).score = 0.0F;
    push({.estimate = startHeuristic * options.weight, .heuristic = startHeuristic, .cell = startIndex});

    std::array<spatial2d::Cell2D, 8> candidates{};
    while (!open.empty()) {
        const OpenNode current = pop();
        Node& node = at(current.cell);
        if (node.closed) {
            continue;
        }

        node.closed = true;
        ++expanded;

        if (current.cell == goalIndex) {
            return;
        }

        const spatial2d::Cell2D point = grid.toLattice(grid.cellAt(static_cast<std::size_t>(current.cell)));
        const std::optional<spatial2d::Cell2D> parent = node.parent < 0 ? std::nullopt : std::optional{grid.toLattice(grid.cellAt(static_cast<std::size_t>(node.parent)))};
        const std::size_t count = prunedNeighbors(grid, point, parent, options.diagonal, candidates);
        for (std::size_t index = 0; index < count; ++index) {
            const spatial2d::Cell2D direction{candidates[index].x - point.x, candidates[index].y - point.y};
            const std::optional<spatial2d::Cell2D> jumpPoint = jump(grid, candidates[index], direction, goalPoint, options.diagonal);
            if (!jumpPoint) {
                continue;
            }

            // Jumps run straight or diagonally, so their length follows from the number of steps.
            const spatial2d::Cell2D target = grid.fromLattice(*jumpPoint);
            const auto targetIndex = static_cast<std::int32_t>(grid.indexOf(target));
            Node& neighbor = at(targetIndex);
            const auto steps = static_cast<float>(std::max(std::abs(jumpPoint->x - point.x), std::abs(jumpPoint->y - point.y)));
            const float tentative = node.score + steps * (direction.x != 0 && direction.y != 0 ? NavGrid2D::kDiagonalStep : 1.0F);
            if (neighbor.closed || tentative >= neighbor.score) {
                continue;
            }

            neighbor.score = tentative;
            neighbor.parent = current.cell;
            const float remaining = grid.estimate(target, goal, heuristic);
            push({.estimate = tentative + remaining * options.weight, .heuristic = remaining, .cell = targetIndex});
        }
    }
}

void GridSearch2D::buildPath(const NavGrid2D& grid, std::int32_t goal, bool jumpPoints) {
    std::vector<spatial2d::Cell2D>& chain = jumpPoints ? jumps : path;
    chain.clear();
    for (std::int32_t cell = goal; cell >= 0; cell = at(cell).parent) {
        chain.push_back(grid.cellAt(static_cast<std::size_t>(cell)));
    }

    std::ranges::reverse(chain);

    if (!jumpPoints) {
        return;
    }

    // Jump points join along straight or diagonal lines of the lattice, so the cells between them follow step by step.
    path.clear();
    for (std::size_t index = 0; index + 1 < jumps.size(); ++index) {
        spatial2d::Cell2D point = grid.toLattice(jumps[index]);
        const spatial2d::Cell2D end = grid.toLattice(jumps[index + 1]);
        const spatial2d::Cell2D step{(end.x > point.x) - (end.x < point.x), (end.y > point.y) - (end.y < point.y)};

        for (; point != end; point = {point.x + step.x, point.y + step.y}) {
            path.push_back(grid.fromLattice(point));
        }
    }

    path.push_back(jumps.back());
}

} // namespace haylen::navigation2d
