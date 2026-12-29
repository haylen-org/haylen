#include "haylen/2d/procedural/Maze2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/2d/spatial/UnionFind2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

Maze2D::Maze2D(int columns, int rows) : width(columns), height(rows) {
    if (columns < 1 || rows < 1 || (2 * std::int64_t{columns} + 1) * (2 * std::int64_t{rows} + 1) > spatial2d::CellGrid2D::kMaxCells) {
        throw std::invalid_argument("A maze needs at least one cell on each side and a tile grid of at most " + std::to_string(spatial2d::CellGrid2D::kMaxCells) + " cells.");
    }

    openings.assign(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), 0);
}

std::uint8_t Maze2D::bitOf(Side2D side) noexcept {
    static constexpr std::array<std::uint8_t, 4> kBits{kRight, kDown, kLeft, kUp};
    return kBits[static_cast<std::size_t>(side)];
}

int Maze2D::stepX(std::uint8_t side) noexcept {
    return side == kRight ? 1 : (side == kLeft ? -1 : 0);
}

int Maze2D::stepY(std::uint8_t side) noexcept {
    return side == kDown ? 1 : (side == kUp ? -1 : 0);
}

std::uint8_t Maze2D::opposite(std::uint8_t side) noexcept {
    return static_cast<std::uint8_t>(side <= kRight ? side << 2U : side >> 2U);
}

bool Maze2D::contains(int x, int y) const noexcept {
    return x >= 0 && y >= 0 && x < width && y < height;
}

std::size_t Maze2D::indexOf(int x, int y) const noexcept {
    return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
}

Maze2D::Openings Maze2D::getOpenings(int x, int y) const {
    if (!contains(x, y)) {
        throw std::out_of_range("The cell is outside the maze.");
    }

    const std::uint8_t cell = openings[indexOf(x, y)];
    return {.right = (cell & kRight) != 0, .down = (cell & kDown) != 0, .left = (cell & kLeft) != 0, .up = (cell & kUp) != 0};
}

void Maze2D::open(int x, int y, Side2D side) {
    const std::uint8_t bit = bitOf(side);
    if (!contains(x, y) || !contains(x + stepX(bit), y + stepY(bit))) {
        throw std::invalid_argument("Only walls between two cells of the maze can open.");
    }

    carve(x, y, bit);
}

void Maze2D::carve(int x, int y, std::uint8_t side) {
    std::uint8_t& cell = openings[indexOf(x, y)];
    std::uint8_t& neighbor = openings[indexOf(x + stepX(side), y + stepY(side))];
    cell = static_cast<std::uint8_t>(cell | side);
    neighbor = static_cast<std::uint8_t>(neighbor | opposite(side));
}

std::size_t Maze2D::getPassageCount() const noexcept {
    std::size_t sides = 0;
    for (const std::uint8_t cell : openings) {
        sides += static_cast<std::size_t>(std::popcount(cell));
    }

    return sides / 2;
}

spatial2d::CellGrid2D Maze2D::toGrid() const {
    spatial2d::CellGrid2D grid(width * 2 + 1, height * 2 + 1, 1);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::uint8_t cell = openings[indexOf(x, y)];
            grid.set({x * 2 + 1, y * 2 + 1}, 0);
            if ((cell & kRight) != 0) {
                grid.set({x * 2 + 2, y * 2 + 1}, 0);
            }

            if ((cell & kDown) != 0) {
                grid.set({x * 2 + 1, y * 2 + 2}, 0);
            }
        }
    }

    return grid;
}

// Walks forward to random unvisited neighbors and backs up at dead ends, with an explicit stack for large mazes.
void Maze2D::carveBacktracker(math::Random& random) {
    std::vector<bool> visited(openings.size(), false);
    std::vector<std::pair<int, int>> path{{random.range(0, width - 1), random.range(0, height - 1)}};
    visited[indexOf(path.back().first, path.back().second)] = true;

    while (!path.empty()) {
        const auto [x, y] = path.back();
        std::array<std::uint8_t, 4> choices{};
        std::size_t count = 0;
        for (const std::uint8_t side : kSides) {
            const int nextX = x + stepX(side);
            const int nextY = y + stepY(side);
            if (contains(nextX, nextY) && !visited[indexOf(nextX, nextY)]) {
                choices[count++] = side;
            }
        }

        if (count == 0) {
            path.pop_back();
            continue;
        }

        const std::uint8_t side = choices[static_cast<std::size_t>(random.range(0, static_cast<int>(count) - 1))];
        carve(x, y, side);
        visited[indexOf(x + stepX(side), y + stepY(side))] = true;
        path.emplace_back(x + stepX(side), y + stepY(side));
    }
}

// Grows the maze from one cell by opening random walls on its frontier toward cells it has not reached.
void Maze2D::carvePrim(math::Random& random) {
    std::vector<bool> visited(openings.size(), false);
    std::vector<Wall> frontier;
    // clang-format off
    const auto visit = [&](int x, int y) {
        visited[indexOf(x, y)] = true;

        for (const std::uint8_t side : kSides) {
            if (contains(x + stepX(side), y + stepY(side))) {
                frontier.push_back({x, y, side});
            }
        }
    };
    // clang-format on
    const int startX = random.range(0, width - 1);
    const int startY = random.range(0, height - 1);
    visit(startX, startY);

    while (!frontier.empty()) {
        const auto slot = static_cast<std::size_t>(random.range(0, static_cast<int>(frontier.size()) - 1));
        const Wall wall = frontier[slot];
        frontier[slot] = frontier.back();
        frontier.pop_back();

        const int nextX = wall.x + stepX(wall.side);
        const int nextY = wall.y + stepY(wall.side);
        if (!visited[indexOf(nextX, nextY)]) {
            carve(wall.x, wall.y, wall.side);
            visit(nextX, nextY);
        }
    }
}

// Opens the walls in random order whenever they join two cells that no path joins yet.
void Maze2D::carveKruskal(math::Random& random) {
    std::vector<Wall> walls;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x + 1 < width) {
                walls.push_back({x, y, kRight});
            }

            if (y + 1 < height) {
                walls.push_back({x, y, kDown});
            }
        }
    }

    random.shuffle(std::span<Wall>(walls));

    spatial2d::UnionFind2D sets(openings.size());
    for (const Wall& wall : walls) {
        if (sets.unite(indexOf(wall.x, wall.y), indexOf(wall.x + stepX(wall.side), wall.y + stepY(wall.side)))) {
            carve(wall.x, wall.y, wall.side);
        }
    }
}

Maze2D Maze2D::generate(int columns, int rows, MazeAlgorithm2D algorithm, math::Random& random) {
    Maze2D maze(columns, rows);
    switch (algorithm) {
    case MazeAlgorithm2D::Prim:
        maze.carvePrim(random);
        break;
    case MazeAlgorithm2D::Kruskal:
        maze.carveKruskal(random);
        break;
    case MazeAlgorithm2D::Backtracker:
        maze.carveBacktracker(random);
        break;
    }

    return maze;
}

} // namespace haylen::procedural2d
