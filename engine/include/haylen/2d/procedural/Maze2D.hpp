#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/2d/procedural/MazeAlgorithm2D.hpp"
#include "haylen/2d/procedural/Side2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural2d {

// A maze of cells where each cell records the sides it opens to. Generated mazes are perfect: exactly one path joins any two cells. The recursive backtracker makes long winding corridors, while Prim and Kruskal make many short dead ends.
class Maze2D final {
  public:
    // The sides that a cell opens to.
    struct Openings {
        bool right = false;
        bool down = false;
        bool left = false;
        bool up = false;

        bool operator==(const Openings& other) const = default;
    };

    // Starts with every wall closed. Throws `std::invalid_argument` when a side is below 1 or the grid of `toGrid` would not fit in 32-bit cell indices.
    Maze2D(int columns, int rows);

    [[nodiscard]] static Maze2D generate(int columns, int rows, MazeAlgorithm2D algorithm, math::Random& random);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // Throws `std::out_of_range` outside the maze.
    [[nodiscard]] Openings getOpenings(int x, int y) const;
    // Opens the wall on one side of the cell and the matching wall of its neighbor. Throws `std::invalid_argument` when the side leads out of the maze.
    void open(int x, int y, Side2D side);
    [[nodiscard]] std::size_t getPassageCount() const noexcept;

    // Draws the maze as `2 * width + 1` by `2 * height + 1` tiles, where 1 marks walls and 0 floors, and cell `(x, y)` sits on tile `(2x + 1, 2y + 1)`.
    [[nodiscard]] spatial2d::CellGrid2D toGrid() const;

  private:
    // The sides as the bits that `openings` keeps for each cell.
    static constexpr std::uint8_t kUp = 1;
    static constexpr std::uint8_t kRight = 2;
    static constexpr std::uint8_t kDown = 4;
    static constexpr std::uint8_t kLeft = 8;

    struct Wall {
        int x = 0;
        int y = 0;
        std::uint8_t side = 0;
    };

    [[nodiscard]] static std::uint8_t bitOf(Side2D side) noexcept;
    [[nodiscard]] static int stepX(std::uint8_t side) noexcept;
    [[nodiscard]] static int stepY(std::uint8_t side) noexcept;
    [[nodiscard]] static std::uint8_t opposite(std::uint8_t side) noexcept;
    [[nodiscard]] bool contains(int x, int y) const noexcept;
    [[nodiscard]] std::size_t indexOf(int x, int y) const noexcept;

    void carve(int x, int y, std::uint8_t side);
    void carveBacktracker(math::Random& random);
    void carvePrim(math::Random& random);
    void carveKruskal(math::Random& random);

    static constexpr std::array<std::uint8_t, 4> kSides{kUp, kRight, kDown, kLeft};

    int width;
    int height;
    std::vector<std::uint8_t> openings;
};

} // namespace haylen::procedural2d
