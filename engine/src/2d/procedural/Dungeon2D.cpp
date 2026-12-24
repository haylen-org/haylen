#include "haylen/2d/procedural/Dungeon2D.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <string>
#include <tuple>

#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

void Dungeon2D::carveRoom(const Room& room, spatial2d::CellGrid2D& grid) {
    for (int y = room.y; y < room.y + room.height; ++y) {
        for (int x = room.x; x < room.x + room.width; ++x) {
            grid.set({x, y}, kFloor);
        }
    }
}

// Carves the straight run between two cells that share a row or a column.
void Dungeon2D::carveLine(int fromX, int fromY, int toX, int toY, spatial2d::CellGrid2D& grid) {
    for (int y = std::min(fromY, toY); y <= std::max(fromY, toY); ++y) {
        for (int x = std::min(fromX, toX); x <= std::max(fromX, toX); ++x) {
            grid.set({x, y}, kFloor);
        }
    }
}

// Joins two room centers with an L-shaped corridor whose bend goes either way.
void Dungeon2D::connect(std::size_t first, std::size_t second, math::Random& random, Result& result) {
    const Room& from = result.rooms[first];
    const Room& to = result.rooms[second];
    const int startX = from.getCenterX();
    const int startY = from.getCenterY();
    const int endX = to.getCenterX();
    const int endY = to.getCenterY();
    if (random.chance(0.5F)) {
        carveLine(startX, startY, endX, startY, result.grid);
        carveLine(endX, startY, endX, endY, result.grid);
    } else {
        carveLine(startX, startY, startX, endY, result.grid);
        carveLine(startX, endY, endX, endY, result.grid);
    }

    result.connections.emplace_back(first, second);
}

std::int64_t Dungeon2D::measureDistanceSquared(const Room& first, const Room& second) noexcept {
    const std::int64_t x = std::int64_t{first.getCenterX()} - second.getCenterX();
    const std::int64_t y = std::int64_t{first.getCenterY()} - second.getCenterY();
    return x * x + y * y;
}

// Finds the closest rooms on the two sides of a split, the rooms from `begin` to `middle` and those from `middle` to the end, where a tie goes to the rooms placed first. Rooms are measured from the split outward, which ends once the gap along the split axis alone is larger than the best distance.
std::pair<std::size_t, std::size_t> Dungeon2D::findClosest(const std::vector<Room>& rooms, std::size_t begin, std::size_t middle, bool across) {
    std::vector<std::size_t> before(middle - begin);
    std::vector<std::size_t> after(rooms.size() - middle);
    std::iota(before.begin(), before.end(), begin);
    std::iota(after.begin(), after.end(), middle);

    // clang-format off
    const auto position = [&rooms, across](std::size_t room) {
        return std::int64_t{across ? rooms[room].getCenterX() : rooms[room].getCenterY()};
    };
    // clang-format on
    std::ranges::sort(before, [&position](std::size_t lhs, std::size_t rhs) { return std::pair(-position(lhs), lhs) < std::pair(-position(rhs), rhs); });
    std::ranges::sort(after, [&position](std::size_t lhs, std::size_t rhs) { return std::pair(position(lhs), lhs) < std::pair(position(rhs), rhs); });

    std::pair<std::size_t, std::size_t> closest{begin, middle};
    std::int64_t best = std::numeric_limits<std::int64_t>::max();
    for (const std::size_t first : before) {
        const std::int64_t nearest = position(after.front()) - position(first);
        if (nearest * nearest > best) {
            break;
        }

        for (const std::size_t second : after) {
            const std::int64_t gap = position(second) - position(first);
            if (gap * gap > best) {
                break;
            }

            const std::int64_t distance = measureDistanceSquared(rooms[first], rooms[second]);
            if (std::tuple(distance, first, second) < std::tuple(best, closest.first, closest.second)) {
                best = distance;
                closest = {first, second};
            }
        }
    }

    return closest;
}

// Splits the leaf until its parts are small and gives each part a room, joining the closest rooms of the two halves of every split.
void Dungeon2D::splitLeaf(const Leaf& leaf, const Options& options, math::Random& random, Result& result) {
    const bool splitsAcross = leaf.width / 2 >= options.minimumLeafSize;
    const bool splitsDown = leaf.height / 2 >= options.minimumLeafSize;
    if (!splitsAcross && !splitsDown) {
        const int room = options.minimumRoomSize;
        const int width = random.range(room, std::min(options.maximumRoomSize, leaf.width - options.padding * 2));
        const int height = random.range(room, std::min(options.maximumRoomSize, leaf.height - options.padding * 2));
        const int x = leaf.x + options.padding + random.range(0, leaf.width - options.padding * 2 - width);
        const int y = leaf.y + options.padding + random.range(0, leaf.height - options.padding * 2 - height);
        result.rooms.push_back({x, y, width, height});
        carveRoom(result.rooms.back(), result.grid);
        return;
    }

    // Long parts split across their long side, and square ones either way.
    bool across = splitsAcross;
    if (splitsAcross && splitsDown) {
        across = leaf.width * 4 > leaf.height * 5 || (leaf.height * 4 <= leaf.width * 5 && random.chance(0.5F));
    }

    Leaf first = leaf;
    Leaf second = leaf;
    if (across) {
        const int at = random.range(options.minimumLeafSize, leaf.width - options.minimumLeafSize);
        first.width = at;
        second.x = leaf.x + at;
        second.width = leaf.width - at;
    } else {
        const int at = random.range(options.minimumLeafSize, leaf.height - options.minimumLeafSize);
        first.height = at;
        second.y = leaf.y + at;
        second.height = leaf.height - at;
    }

    const std::size_t begin = result.rooms.size();
    splitLeaf(first, options, random, result);
    const std::size_t middle = result.rooms.size();
    splitLeaf(second, options, random, result);

    const auto [from, to] = findClosest(result.rooms, begin, middle, across);
    connect(from, to, random, result);
}

void Dungeon2D::placeRooms(const Options& options, math::Random& random, Result& result) {
    for (int attempt = 0; attempt < options.roomAttempts && static_cast<int>(result.rooms.size()) < options.maximumRooms; ++attempt) {
        const int width = random.range(options.minimumRoomSize, std::min(options.maximumRoomSize, options.width - options.padding * 2));
        const int height = random.range(options.minimumRoomSize, std::min(options.maximumRoomSize, options.height - options.padding * 2));
        const Room room{random.range(options.padding, options.width - options.padding - width), random.range(options.padding, options.height - options.padding - height), width, height};

        // clang-format off
        const bool free = std::none_of(result.rooms.begin(), result.rooms.end(), [&](const Room& other) {
            return room.x < other.x + other.width + options.padding && other.x < room.x + room.width + options.padding && room.y < other.y + other.height + options.padding && other.y < room.y + room.height + options.padding;
        });
        // clang-format on
        if (free) {
            result.rooms.push_back(room);
            carveRoom(room, result.grid);
        }
    }

    joinRooms(random, result);
}

// Prim's algorithm joins every room through the shortest set of corridors between centers, where each room out of the tree keeps the closest room of the tree. A tie goes to the rooms placed first.
void Dungeon2D::joinRooms(math::Random& random, Result& result) {
    const std::vector<Room>& rooms = result.rooms;
    std::vector<Link> waiting;
    for (std::size_t room = 1; room < rooms.size(); ++room) {
        waiting.push_back({.distance = measureDistanceSquared(rooms.front(), rooms[room]), .from = 0, .to = room});
    }

    while (!waiting.empty()) {
        const auto shortest = std::ranges::min_element(waiting, [](const Link& lhs, const Link& rhs) { return std::tie(lhs.distance, lhs.from, lhs.to) < std::tie(rhs.distance, rhs.from, rhs.to); });
        const Link link = *shortest;
        *shortest = waiting.back();
        waiting.pop_back();
        connect(link.from, link.to, random, result);

        for (Link& other : waiting) {
            const std::int64_t distance = measureDistanceSquared(rooms[link.to], rooms[other.to]);
            if (std::tie(distance, link.to) < std::tie(other.distance, other.from)) {
                other.distance = distance;
                other.from = link.to;
            }
        }
    }
}

Dungeon2D::Result Dungeon2D::generate(const Options& options, math::Random& random) {
    if (options.minimumRoomSize < 1 || options.maximumRoomSize < options.minimumRoomSize || options.padding < 0) {
        throw std::invalid_argument("Dungeon rooms need a positive minimum size, a maximum size of at least the minimum and a padding of at least zero.");
    }

    if (options.roomAttempts > kMaxRoomAttempts || options.maximumRooms > kMaxRooms) {
        throw std::invalid_argument("A dungeon takes at most " + std::to_string(kMaxRoomAttempts) + " room attempts and " + std::to_string(kMaxRooms) + " rooms.");
    }

    const std::int64_t smallest = std::int64_t{options.minimumRoomSize} + std::int64_t{options.padding} * 2;
    if (options.width < smallest || options.height < smallest || (options.method == DungeonMethod2D::Bsp && options.minimumLeafSize < smallest)) {
        throw std::invalid_argument("The dungeon and its leaves must fit the smallest room with its padding.");
    }

    Result result{.grid = spatial2d::CellGrid2D(options.width, options.height, kWall)};
    if (options.method == DungeonMethod2D::Bsp) {
        splitLeaf({0, 0, options.width, options.height}, options, random, result);
    } else {
        placeRooms(options, random, result);
    }

    return result;
}

} // namespace haylen::procedural2d
