#include "3d/graphics/PointOctree3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <string>

#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

// Three bits of a code pick the octant of each level, those of the first level highest.
std::uint64_t PointOctree3D::spread(std::uint64_t value) noexcept {
    value = (value | value << 32U) & 0x001F00000000FFFFU;
    value = (value | value << 16U) & 0x001F0000FF0000FFU;
    value = (value | value << 8U) & 0x100F00F00F00F00FU;
    value = (value | value << 4U) & 0x10C30C30C30C30C3U;
    return (value | value << 2U) & 0x1249249249249249U;
}

std::uint64_t PointOctree3D::gather(std::uint64_t code) noexcept {
    code &= 0x1249249249249249U;
    code = (code | code >> 2U) & 0x10C30C30C30C30C3U;
    code = (code | code >> 4U) & 0x100F00F00F00F00FU;
    code = (code | code >> 8U) & 0x001F0000FF0000FFU;
    code = (code | code >> 16U) & 0x001F00000000FFFFU;
    return (code | code >> 32U) & 0x00000000001FFFFFU;
}

std::vector<PointOctree3D::Cell> PointOctree3D::findCells(std::span<const math::Vec3> points, math::Vec3 corner, float size) {
    constexpr double kCells = double{std::uint64_t{1} << kMaxLevel};
    const double scale = kCells / size;

    // clang-format off
    const auto place = [scale](float value, float start) {
        const double cell = std::floor((double{value} - start) * scale);
        return spread(static_cast<std::uint64_t>(std::clamp(cell, 0.0, kCells - 1.0)));
    };
    // clang-format on
    std::vector<Cell> cells;
    cells.reserve(points.size());
    for (const math::Vec3& point : points) {
        const std::uint64_t code = place(point.x, corner.x) | place(point.y, corner.y) << 1U | place(point.z, corner.z) << 2U;
        cells.push_back({.code = code, .point = static_cast<std::uint32_t>(cells.size())});
    }

    std::ranges::sort(cells, [](const Cell& left, const Cell& right) { return left.code != right.code ? left.code < right.code : left.point < right.point; });
    const auto repeated = std::ranges::unique(cells, {}, &Cell::code);
    cells.erase(repeated.begin(), repeated.end());
    return cells;
}

// Two neighbors in the order of the codes lie in one cell down to the level whose bits first tell them apart.
std::array<std::size_t, PointOctree3D::kMaxLevel + 1> PointOctree3D::countCells(std::span<const Cell> cells) noexcept {
    std::array<std::size_t, kMaxLevel + 1> counts{};
    counts.front() = 1;
    for (std::size_t index = 1; index < cells.size(); ++index) {
        const int bit = std::bit_width(cells[index].code ^ cells[index - 1].code) - 1;
        ++counts[static_cast<std::size_t>(kMaxLevel - bit / 3)];
    }

    for (std::size_t level = 1; level < counts.size(); ++level) {
        counts[level] += counts[level - 1];
    }

    return counts;
}

// The square of the distance from the middle of the cell of a level, in half cells of the finest grid.
std::uint64_t PointOctree3D::getMiss(std::uint64_t code, int level) noexcept {
    const std::uint64_t side = std::uint64_t{1} << static_cast<unsigned>(kMaxLevel - level);
    std::uint64_t miss = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        const std::uint64_t twice = (gather(code >> axis) & (side - 1)) * 2 + 1;
        const std::uint64_t away = twice > side ? twice - side : side - twice;
        miss += away * away;
    }

    return miss;
}

std::size_t PointOctree3D::pick(std::span<Cell> cells, int level, std::vector<std::uint32_t>& order) {
    const auto shift = static_cast<unsigned>(3 * (kMaxLevel - level));
    std::size_t kept = 0;
    std::size_t first = 0;
    while (first < cells.size()) {
        const std::uint64_t cell = cells[first].code >> shift;
        std::size_t last = first;
        std::size_t best = first;
        std::uint64_t closest = getMiss(cells[first].code, level);
        while (++last < cells.size() && cells[last].code >> shift == cell) {
            if (const std::uint64_t miss = getMiss(cells[last].code, level); miss < closest) {
                closest = miss;
                best = last;
            }
        }

        order.push_back(cells[best].point);
        for (std::size_t index = first; index < last; ++index) {
            if (index != best) {
                cells[kept++] = cells[index];
            }
        }

        first = last;
    }

    return kept;
}

void PointOctree3D::addChild(std::size_t parent, std::size_t octant) {
    const Node& above = nodes[parent];
    const float half = above.size * 0.5F;
    const math::Vec3 turn{static_cast<float>(octant & 1U), static_cast<float>(octant >> 1U & 1U), static_cast<float>(octant >> 2U & 1U)};
    nodes.push_back({.corner = above.corner + turn * half, .size = half, .depth = static_cast<std::uint8_t>(above.depth + 1)});
}

void PointOctree3D::split(std::size_t index, std::span<Cell> cells, std::vector<Task>& tasks, std::vector<std::uint32_t>& order) {
    const Task task = tasks[index];
    const std::span<Cell> held = cells.subspan(task.first, task.count);
    const std::array<std::size_t, kMaxLevel + 1> counts = countCells(held);
    const bool whole = held.size() <= kMaxNodePoints;
    const std::size_t most = whole ? static_cast<std::size_t>(static_cast<double>(held.size()) * kFilledShare) : kMaxNodePoints;

    // A node of few points may fill no level, and its points then lie as far apart as those of its parent.
    const auto beyond = std::ranges::upper_bound(counts, most);
    const auto finest = static_cast<int>(beyond - counts.begin()) - 1;
    const int level = std::max<int>({finest, nodes[index].level, nodes[index].depth});
    nodes[index].level = static_cast<std::uint8_t>(level);
    nodes[index].firstPoint = static_cast<std::uint32_t>(order.size());
    nodes[index].firstChild = static_cast<std::uint32_t>(nodes.size());

    if (whole) {
        std::ranges::transform(held, std::back_inserter(order), &Cell::point);
        nodes[index].count = static_cast<std::uint16_t>(held.size());
        return;
    }

    const std::span<Cell> rest = held.first(pick(held, level, order));
    const auto shift = static_cast<unsigned>(3 * (kMaxLevel - nodes[index].depth - 1));
    std::size_t first = 0;
    for (std::size_t octant = 0; octant < 8; ++octant) {
        const auto start = rest.begin() + static_cast<std::ptrdiff_t>(first);
        const auto end = std::ranges::upper_bound(start, rest.end(), octant, {}, [shift](const Cell& cell) { return cell.code >> shift & 7U; });
        const auto last = static_cast<std::size_t>(end - rest.begin());
        const std::span<const Cell> part = rest.subspan(first, last - first);
        const std::size_t picked = order.size() - nodes[index].firstPoint;
        if (part.size() < kMinNodePoints && picked + part.size() <= kMaxNodePoints) {
            std::ranges::transform(part, std::back_inserter(order), &Cell::point);
        } else {
            nodes[index].children |= static_cast<std::uint8_t>(1U << octant);
            addChild(index, octant);
            nodes.back().level = static_cast<std::uint8_t>(level);
            tasks.push_back({.first = task.first + first, .count = part.size()});
        }

        first = last;
    }

    nodes[index].count = static_cast<std::uint16_t>(order.size() - nodes[index].firstPoint);
}

PointOctree3D::Build PointOctree3D::build(std::span<const math::Vec3> points) {
    if (points.empty()) {
        throw std::invalid_argument("A point cloud needs at least one point.");
    }

    if (points.size() > kMaxPoints) {
        throw std::invalid_argument("A point cloud holds at most " + std::to_string(kMaxPoints) + " points, and this one has " + std::to_string(points.size()) + ".");
    }

    // A cloud whose points all lie in one place still takes a cube with a size.
    constexpr float kSmallestSize = 1e-6F;
    const math::Box3D box = math::Box3D::bounds(points);
    const math::Vec3 extent = box.getSize();
    if (!extent.isFinite() || !std::ranges::all_of(points, [](const math::Vec3& point) { return point.isFinite(); })) {
        throw std::invalid_argument("The points of a point cloud must be finite numbers.");
    }

    const float size = std::max({extent.x, extent.y, extent.z, kSmallestSize});

    Build made;
    std::vector<Cell> cells = findCells(points, box.min, size);
    std::vector<Task> tasks{{.first = 0, .count = cells.size()}};
    made.order.reserve(cells.size());
    made.octree.nodes.push_back({.corner = box.min, .size = size});
    for (std::size_t index = 0; index < made.octree.nodes.size(); ++index) {
        made.octree.split(index, cells, tasks, made.order);
        if (made.octree.nodes.size() > kMaxNodes) {
            throw std::invalid_argument("The points of this cloud split into more than " + std::to_string(kMaxNodes) + " parts, the most that one point cloud holds. Split the cloud into several clouds with fewer points.");
        }
    }

    return made;
}

float PointOctree3D::getSpacing(const Node& node) const noexcept {
    return std::ldexp(nodes.front().size, -int{node.level});
}

std::vector<std::uint8_t> PointOctree3D::write() const {
    std::vector<std::uint8_t> table;
    table.reserve(nodes.size() * kNodeBytes);
    for (const Node& node : nodes) {
        table.push_back(node.children);
        table.push_back(node.level);
        table.push_back(static_cast<std::uint8_t>(node.count & 0xFFU));
        table.push_back(static_cast<std::uint8_t>(node.count >> 8U));
    }

    return table;
}

void PointOctree3D::refuse(std::string_view file) {
    throw std::runtime_error("The point cloud of the file \"" + std::string(file) + "\" is damaged. Run the app with \"haylen app run\", which prepares the cloud again from its source.");
}

// Every node but the root is the child that a node before it names, so the table holds no cycle and no node twice as long as the children named so far reach past each node and end with the table.
PointOctree3D PointOctree3D::read(std::span<const std::uint8_t> table, std::size_t points, math::Vec3 corner, float size, std::string_view file) {
    const std::size_t count = table.size() / kNodeBytes;
    const bool measured = corner.isFinite() && std::isfinite(size) && size > 0.0F;
    if (!measured || count == 0 || count > kMaxNodes || table.size() % kNodeBytes != 0 || points > kMaxPoints || count > points) {
        refuse(file);
    }

    PointOctree3D made;
    made.nodes.reserve(count);
    made.nodes.push_back({.corner = corner, .size = size});
    std::size_t taken = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const std::span<const std::uint8_t> entry = table.subspan(index * kNodeBytes, kNodeBytes);
        if (index >= made.nodes.size()) {
            refuse(file);
        }

        Node& node = made.nodes[index];
        const auto held = static_cast<std::uint16_t>(entry[2] | entry[3] << 8U);
        const std::uint8_t level = entry[1];
        const bool deepest = node.depth == kMaxDepth && entry[0] != 0;
        const bool complete = made.nodes.size() + static_cast<std::size_t>(std::popcount(entry[0])) <= count;
        if (held == 0 || held > kMaxNodePoints || held > points - taken || level > kMaxLevel || level < node.level || level < node.depth || deepest || !complete) {
            refuse(file);
        }

        node.children = entry[0];
        node.level = level;
        node.count = held;
        node.firstPoint = static_cast<std::uint32_t>(taken);
        node.firstChild = static_cast<std::uint32_t>(made.nodes.size());
        taken += held;
        for (std::size_t octant = 0; octant < 8; ++octant) {
            if ((entry[0] >> octant & 1U) != 0) {
                made.addChild(index, octant);
                made.nodes.back().level = level;
            }
        }
    }

    if (made.nodes.size() != count || taken != points) {
        refuse(file);
    }

    return made;
}

} // namespace haylen::graphics3d
