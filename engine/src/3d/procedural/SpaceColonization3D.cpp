#include "haylen/3d/procedural/SpaceColonization3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

// The wood and the points that still draw it. Every point knows the closest node within the influence distance, which only a new node changes, so a segment costs the points around it and never all of the crown.
class SpaceColonization3D::Growth final {
  public:
    Growth(const Options& growthOptions, std::span<const math::Vec3> crownPoints) : options(growthOptions), points(crownPoints.size()) {
        for (std::size_t point = 0; point < points.size(); ++point) {
            points[point].position = crownPoints[point];
            cells[cellOf(crownPoints[point])].push_back(static_cast<std::uint32_t>(point));
        }
    }

    [[nodiscard]] TreeSkeleton3D grow() {
        addNode(options.root, TreeSkeleton3D::kNoParent);
        raiseTrunk();
        while (branch()) {}

        tree.thicken(options.thickness);
        return std::move(tree);
    }

  private:
    using CellKey = std::array<std::int64_t, 3>;

    struct Point {
        math::Vec3 position{};
        float distance = std::numeric_limits<float>::infinity();
        std::uint32_t node = TreeSkeleton3D::kNoParent;
        bool lit = true;
    };

    // What draws one node in a round: the sum of the directions to its points, the direction to its first point, and whether a new node came closer to one of them.
    struct Pull {
        std::uint32_t node = 0;
        math::Vec3 sum{};
        math::Vec3 first{};
        bool changed = false;
    };

    [[nodiscard]] CellKey cellOf(math::Vec3 position) const noexcept {
        // clang-format off
        const auto toCell = [this](float coordinate) {
            constexpr double kFarthest = 1e15;
            return static_cast<std::int64_t>(std::clamp(std::floor(static_cast<double>(coordinate) / static_cast<double>(options.influenceDistance)), -kFarthest, kFarthest));
        };
        // clang-format on
        return {toCell(position.x), toCell(position.y), toCell(position.z)};
    }

    void countComparisons(std::size_t count) {
        comparisons += count;
        if (comparisons > kMaxComparisons) {
            throw std::invalid_argument("The tree takes too much work. Give the crown fewer points, a shorter influence distance or longer segments.");
        }
    }

    // Adds wood and tells whether it came closer to a point than all wood before it.
    bool addNode(math::Vec3 position, std::uint32_t parent) {
        if (tree.nodes.size() == TreeSkeleton3D::kMaxNodes) {
            throw std::invalid_argument(std::format("The tree grows more than the {} nodes that a tree holds. Give it longer segments or a smaller crown.", TreeSkeleton3D::kMaxNodes));
        }

        const auto node = static_cast<std::uint32_t>(tree.nodes.size());
        tree.nodes.push_back({.position = position, .parent = parent});

        bool closer = false;
        constexpr std::size_t kNearCells = 27;
        countComparisons(kNearCells * static_cast<std::size_t>(std::bit_width(cells.size())));
        const CellKey center = cellOf(position);
        for (std::int64_t z = center[2] - 1; z <= center[2] + 1; ++z) {
            for (std::int64_t y = center[1] - 1; y <= center[1] + 1; ++y) {
                for (std::int64_t x = center[0] - 1; x <= center[0] + 1; ++x) {
                    const auto cell = cells.find({x, y, z});
                    if (cell != cells.end()) {
                        closer = lightCell(cell->second, position, node) || closer;
                    }
                }
            }
        }
        return closer;
    }

    // Gives the points of a cell the new node where it is the closest one, and takes out the points that it reached.
    [[nodiscard]] bool lightCell(std::vector<std::uint32_t>& cell, math::Vec3 position, std::uint32_t node) {
        countComparisons(cell.size());
        bool closer = false;
        for (std::size_t place = 0; place < cell.size();) {
            Point& point = points[cell[place]];
            const float distance = math::Vec3::distance(point.position, position);
            if (distance <= options.influenceDistance && distance < point.distance) {
                point.distance = distance;
                point.node = node;
                closer = true;
            }

            point.lit = point.lit && distance > options.killDistance;
            if (point.lit) {
                ++place;
            } else {
                cell[place] = cell.back();
                cell.pop_back();
            }
        }
        return closer;
    }

    // Grows the trunk from the root until its tip stands within reach of a point: toward the middle of the crown while that brings it closer to the points, and then straight to the closest one, such as into a crown that is a ring.
    void raiseTrunk() {
        math::Vec3 middle{};
        for (const Point& point : points) {
            middle += point.position / static_cast<float>(points.size());
        }

        bool direct = false;
        float before = std::numeric_limits<float>::infinity();
        while (std::ranges::none_of(points, [](const Point& point) { return point.node != TreeSkeleton3D::kNoParent; })) {
            const auto tip = static_cast<std::uint32_t>(tree.nodes.size() - 1);
            const math::Vec3 start = tree.nodes[tip].position;
            countComparisons(points.size() * 2);
            const Point& closest = *std::ranges::min_element(points, {}, [start](const Point& point) { return math::Vec3::distanceSquared(point.position, start); });
            const float distance = math::Vec3::distance(closest.position, start);
            direct = direct || distance >= before || math::Vec3::distance(middle, start) < options.segmentLength;
            before = distance;

            // No point comes within reach before the tip grew this far, so only then the closest one is looked for again.
            const math::Vec3 direction = ((direct ? closest.position : middle) - start).getNormalized();
            const auto segments = static_cast<std::size_t>(std::clamp((distance - options.influenceDistance) / options.segmentLength, 1.0F, static_cast<float>(TreeSkeleton3D::kMaxNodes)));
            for (std::size_t segment = 1; segment <= segments; ++segment) {
                addNode(start + direction * (options.segmentLength * static_cast<float>(segment)), static_cast<std::uint32_t>(tree.nodes.size() - 1));
            }
        }
    }

    // Grows one segment from every node that a point draws, and tells whether any did.
    [[nodiscard]] bool branch() {
        gatherPulls();
        for (Pull& pull : pulls) {
            math::Vec3 direction = pull.sum.getLengthSquared() > 1e-6F ? pull.sum.getNormalized() : pull.first;
            direction = direction + math::Vec3::up() * options.lift;
            direction = direction.getLengthSquared() > 1e-6F ? direction.getNormalized() : pull.first;
            addNode(tree.nodes[pull.node].position + direction * options.segmentLength, pull.node);
        }

        // Points that no new wood came closer to would draw the same segment for ever, so they go out.
        for (std::size_t place = 0; place < drawn.size(); ++place) {
            Pull& pull = pulls[owners[place]];
            pull.changed = pull.changed || points[drawn[place]].node != pull.node;
        }
        for (std::size_t place = 0; place < drawn.size(); ++place) {
            if (!pulls[owners[place]].changed) {
                points[drawn[place]].lit = false;
            }
        }
        return !pulls.empty();
    }

    // Sums what draws every node, with the nodes in their order.
    void gatherPulls() {
        drawn.clear();
        for (std::size_t point = 0; point < points.size(); ++point) {
            if (points[point].lit && points[point].node != TreeSkeleton3D::kNoParent) {
                drawn.push_back(static_cast<std::uint32_t>(point));
            }
        }
        countComparisons(points.size() + drawn.size() * static_cast<std::size_t>(std::bit_width(drawn.size())));
        std::ranges::stable_sort(drawn, {}, [this](std::uint32_t point) { return points[point].node; });

        pulls.clear();
        owners.clear();
        for (const std::uint32_t index : drawn) {
            const Point& point = points[index];
            const math::Vec3 direction = (point.position - tree.nodes[point.node].position).getNormalized();
            if (pulls.empty() || pulls.back().node != point.node) {
                pulls.push_back({.node = point.node, .first = direction});
            }
            pulls.back().sum += direction;
            owners.push_back(static_cast<std::uint32_t>(pulls.size() - 1));
        }
    }

    const Options& options;
    std::vector<Point> points;
    std::map<CellKey, std::vector<std::uint32_t>> cells;
    std::vector<std::uint32_t> drawn;
    std::vector<std::uint32_t> owners;
    std::vector<Pull> pulls;
    std::uint64_t comparisons = 0;
    TreeSkeleton3D tree;
};

TreeSkeleton3D SpaceColonization3D::grow(const Options& options, math::Random& random) {
    check(options);
    if (!options.points.empty()) {
        return Growth(options, options.points).grow();
    }

    return Growth(options, fillCrown(options, random)).grow();
}

void SpaceColonization3D::check(const Options& options) {
    const math::Vec3 size = options.crown.getSize();
    if (options.points.empty() && (!options.crown.min.isFinite() || !options.crown.max.isFinite() || !options.crown.getCenter().isFinite() || !size.isFinite() || !(size.x > 0.0F && size.y > 0.0F && size.z > 0.0F))) {
        throw std::invalid_argument("The crown of a tree must be a finite box with room on every axis.");
    }
    if (options.points.empty() && (options.pointCount < 1 || static_cast<std::size_t>(options.pointCount) > kMaxPoints)) {
        throw std::invalid_argument(std::format("The crown of a tree takes from 1 to {} points, not {}.", kMaxPoints, options.pointCount));
    }
    if (options.points.size() > kMaxPoints || !std::ranges::all_of(options.points, &math::Vec3::isFinite)) {
        throw std::invalid_argument(std::format("The points of a crown must be finite and at most {}.", kMaxPoints));
    }
    if (!options.root.isFinite() || !std::isfinite(options.lift)) {
        throw std::invalid_argument("The root and the lift of a tree must be finite.");
    }
    if (!(options.segmentLength > 0.0F) || !(options.killDistance >= options.segmentLength) || !(options.influenceDistance >= options.killDistance) || !std::isfinite(options.influenceDistance)) {
        throw std::invalid_argument("A tree needs a segment length above 0, a kill distance of at least that length and an influence distance of at least the kill distance, all finite.");
    }
}

std::vector<math::Vec3> SpaceColonization3D::fillCrown(const Options& options, math::Random& random) {
    const math::Vec3 center = options.crown.getCenter();
    const math::Vec3 half = options.crown.getHalfExtents();

    // clang-format off
    const auto contains = [&options, center, half](math::Vec3 point) {
        const math::Vec3 place = (point - center) / half;
        const float across = place.x * place.x + place.z * place.z;
        switch (options.shape) {
        case CrownShape::Ellipsoid:
            return across + place.y * place.y <= 1.0F;
        case CrownShape::Cone:
            return across <= (1.0F - place.y) * (1.0F - place.y) * 0.25F;
        case CrownShape::Box:
            return true;
        }
        return true;
    };
    // clang-format on

    std::vector<math::Vec3> points;
    points.reserve(static_cast<std::size_t>(options.pointCount));
    while (points.size() < static_cast<std::size_t>(options.pointCount)) {
        const math::Vec3 point = random.inBox(options.crown);
        if (contains(point)) {
            points.push_back(point);
        }
    }
    return points;
}

} // namespace haylen::procedural3d
