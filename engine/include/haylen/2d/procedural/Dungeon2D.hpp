#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "haylen/2d/procedural/DungeonMethod2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural2d {

// Lays out rooms joined by corridors, where 1 marks walls and 0 floors, and every room can reach every other one. The method `Bsp` splits the map in two again and again and puts one room in each part. The method `Placement2D` drops rooms at random free spots and joins them with a minimum spanning tree.
class Dungeon2D final {
  public:
    static constexpr int kMaxRoomAttempts = 1 << 20;
    static constexpr int kMaxRooms = 4096;
    static constexpr std::int32_t kFloor = 0;
    static constexpr std::int32_t kWall = 1;

    struct Room {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;

        [[nodiscard]] int getCenterX() const noexcept {
            return x + width / 2;
        }
        [[nodiscard]] int getCenterY() const noexcept {
            return y + height / 2;
        }
    };

    // Rooms keep `padding` wall cells from their part or from other rooms. The method `Bsp` stops splitting parts smaller than twice `minLeafSize`, and `Placement2D` tries `roomAttempts` positions for up to `maxRooms` rooms.
    struct Options {
        DungeonMethod2D method = DungeonMethod2D::Bsp;
        int width = 64;
        int height = 48;
        int minRoomSize = 4;
        int maxRoomSize = 10;
        int minLeafSize = 10;
        int maxRooms = 12;
        int roomAttempts = 200;
        int padding = 1;
    };

    // The positions in `rooms` of the two rooms that a corridor joins.
    struct Connection {
        std::size_t first = 0;
        std::size_t second = 0;
    };

    struct Result {
        spatial2d::CellGrid2D grid;
        std::vector<Room> rooms{};
        std::vector<Connection> connections{};
    };

    // Throws `std::invalid_argument` when the room sizes are not positive and ordered or the map cannot hold one room.
    [[nodiscard]] static Result generate(const Options& options, math::Random& random);

  private:
    struct Leaf {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };

    // The distance between the centers of a room of the tree and of a room out of it, squared.
    struct Link {
        std::int64_t distance = 0;
        std::size_t from = 0;
        std::size_t to = 0;
    };

    [[nodiscard]] static std::int64_t measureDistanceSquared(const Room& first, const Room& second) noexcept;
    [[nodiscard]] static std::pair<std::size_t, std::size_t> findClosest(const std::vector<Room>& rooms, std::size_t begin, std::size_t middle, bool across);
    static void splitLeaf(const Leaf& leaf, const Options& options, math::Random& random, Result& result);
    static void placeRooms(const Options& options, math::Random& random, Result& result);
    static void joinRooms(math::Random& random, Result& result);
    static void connect(std::size_t first, std::size_t second, math::Random& random, Result& result);
    static void carveRoom(const Room& room, spatial2d::CellGrid2D& grid);
    static void carveLine(int fromX, int fromY, int toX, int toY, spatial2d::CellGrid2D& grid);
};

} // namespace haylen::procedural2d
