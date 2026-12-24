#include "haylen/3d/procedural/SurfaceScatter3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <tuple>

#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

SurfaceScatter3D::Surface SurfaceScatter3D::Surface::fromTriangles(std::span<const math::Vec3> positions, std::span<const math::Vec3> normals, std::span<const std::uint32_t> indices) {
    if (indices.size() % 3 != 0 || std::ranges::any_of(indices, [&positions](std::uint32_t index) { return index >= positions.size(); })) {
        throw std::invalid_argument("The surface of a scatter needs three indices for each triangle, all of them inside its vertices.");
    }
    if (!normals.empty() && normals.size() != positions.size()) {
        throw std::invalid_argument("The surface of a scatter needs a normal for each vertex or none.");
    }

    Surface surface;
    surface.positions = positions;
    surface.normals = normals;
    surface.indices = indices;
    return surface;
}

SurfaceScatter3D::Surface SurfaceScatter3D::Surface::fromHeights(std::span<const float> heights, int width, int depth, float spacing, math::Vec3 origin) {
    if (width < 2 || depth < 2 || heights.size() != static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(depth)) {
        throw std::invalid_argument(std::format("The ground of a scatter has {} by {} heights, at least 2 each way, but the list holds {}.", width, depth, heights.size()));
    }
    if (!(spacing > 0.0F) || !std::isfinite(spacing)) {
        throw std::invalid_argument("The spacing of the ground of a scatter must be above 0 and finite.");
    }

    Surface surface;
    surface.heights = heights;
    surface.width = width;
    surface.depth = depth;
    surface.spacing = spacing;
    surface.origin = origin;
    return surface;
}

std::size_t SurfaceScatter3D::Surface::getTriangleCount() const noexcept {
    return heights.empty() ? indices.size() / 3 : static_cast<std::size_t>(width - 1) * static_cast<std::size_t>(depth - 1) * 2;
}

std::size_t SurfaceScatter3D::Surface::getVertexCount() const noexcept {
    return heights.empty() ? positions.size() : heights.size();
}

std::array<std::uint32_t, 3> SurfaceScatter3D::Surface::getCorners(std::size_t triangle) const noexcept {
    if (heights.empty()) {
        return {indices[triangle * 3], indices[triangle * 3 + 1], indices[triangle * 3 + 2]};
    }

    // Each square of the grid splits along the same diagonal, and both of its triangles face up.
    const auto row = static_cast<std::uint32_t>(width);
    const auto square = static_cast<std::uint32_t>(triangle / 2);
    const std::uint32_t corner = square / (row - 1) * row + square % (row - 1);
    if (triangle % 2 == 0) {
        return {corner, corner + row, corner + 1};
    }

    return {corner + 1, corner + row, corner + row + 1};
}

float SurfaceScatter3D::Surface::getHeight(int x, int z) const noexcept {
    const int column = std::clamp(x, 0, width - 1);
    const int row = std::clamp(z, 0, depth - 1);
    return heights[static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)];
}

math::Vec3 SurfaceScatter3D::Surface::getPosition(std::uint32_t vertex) const noexcept {
    if (heights.empty()) {
        return positions[vertex];
    }

    const auto row = static_cast<std::uint32_t>(width);
    return origin + math::Vec3{static_cast<float>(vertex % row) * spacing, heights[vertex], static_cast<float>(vertex / row) * spacing};
}

math::Vec3 SurfaceScatter3D::Surface::getNormal(std::uint32_t vertex) const noexcept {
    if (heights.empty()) {
        return normals.empty() ? math::Vec3{} : normals[vertex];
    }

    // The heights on both sides of the vertex give its slope, and the ones at the rim count from the vertex itself.
    const int x = static_cast<int>(vertex % static_cast<std::uint32_t>(width));
    const int z = static_cast<int>(vertex / static_cast<std::uint32_t>(width));
    const auto stepsX = static_cast<float>(std::min(x + 1, width - 1) - std::max(x - 1, 0));
    const auto stepsZ = static_cast<float>(std::min(z + 1, depth - 1) - std::max(z - 1, 0));
    const float slopeX = (getHeight(x + 1, z) - getHeight(x - 1, z)) / (stepsX * spacing);
    const float slopeZ = (getHeight(x, z + 1) - getHeight(x, z - 1)) / (stepsZ * spacing);
    return math::Vec3{-slopeX, 1.0F, -slopeZ}.getNormalized();
}

std::int64_t SurfaceScatter3D::countCells(float coordinate, float size) noexcept {
    static constexpr double kFarthest = 0x1.0p52;
    return static_cast<std::int64_t>(std::clamp(std::floor(static_cast<double>(coordinate) / static_cast<double>(size)), -kFarthest, kFarthest));
}

// Draws points evenly over the area of the surface, each with its normal and the share of the mask there.
class SurfaceScatter3D::Spots final {
  public:
    struct Spot {
        math::Vec3 position{};
        math::Vec3 normal{};
        float share = 1.0F;
    };

    Spots(const Surface& scattered, const Options& settings) : surface(scattered), options(settings), leastUp(math::Math::cos(settings.maxSlope)) {
        sums.reserve(surface.getTriangleCount());
        double total = 0.0;
        for (std::size_t triangle = 0; triangle < surface.getTriangleCount(); ++triangle) {
            const std::array<std::uint32_t, 3> corners = surface.getCorners(triangle);
            const math::Vec3 first = surface.getPosition(corners[0]);
            total += 0.5 * static_cast<double>(math::Vec3::cross(surface.getPosition(corners[1]) - first, surface.getPosition(corners[2]) - first).getLength());
            sums.push_back(total);
        }

        if (!(total > 0.0) || !std::isfinite(total)) {
            throw std::invalid_argument("The surface of a scatter needs an area above 0 and finite places.");
        }
    }

    [[nodiscard]] double getArea() const noexcept {
        return sums.back();
    }

    // Draws a point, or nothing where it falls on a slope too steep, in an exclusion zone or where the share is 0. Every call draws the same count of numbers.
    [[nodiscard]] std::optional<Spot> draw(math::Random& random) const {
        // A float has too few steps to reach every triangle of a large surface, so 53 bits choose it.
        const double place = static_cast<double>(random.nextU64() >> 11U) * 0x1.0p-53 * sums.back();
        const auto found = std::ranges::upper_bound(sums, place);
        const auto triangle = static_cast<std::size_t>(std::min(found - sums.begin(), static_cast<std::ptrdiff_t>(sums.size()) - 1));

        // The square root spreads the points evenly over the triangle instead of crowding its first corner.
        const float root = std::sqrt(random.nextFloat());
        const float across = random.nextFloat();
        const std::array<float, 3> parts{1.0F - root, root * (1.0F - across), root * across};
        const std::array<std::uint32_t, 3> corners = surface.getCorners(triangle);
        const math::Vec3 first = surface.getPosition(corners[0]);
        const math::Vec3 second = surface.getPosition(corners[1]);
        const math::Vec3 third = surface.getPosition(corners[2]);
        Spot spot{.position = first * parts[0] + second * parts[1] + third * parts[2]};
        math::Vec3 normal = surface.getNormal(corners[0]) * parts[0] + surface.getNormal(corners[1]) * parts[1] + surface.getNormal(corners[2]) * parts[2];
        if (normal.isZero()) {
            normal = math::Vec3::cross(second - first, third - first);
        }
        // A sliver whose area rounds to nothing has no side to stand on.
        if (normal.isZero()) {
            return std::nullopt;
        }

        spot.normal = normal.getNormalized();
        if (spot.normal.y < leastUp || isExcluded(spot.position)) {
            return std::nullopt;
        }

        if (!options.mask.empty()) {
            spot.share = options.mask[corners[0]] * parts[0] + options.mask[corners[1]] * parts[1] + options.mask[corners[2]] * parts[2];
        }
        if (options.densityMap) {
            spot.share *= math::Math::saturate(options.densityMap(spot.position));
        }

        return spot.share > 0.0F ? std::optional<Spot>(spot) : std::nullopt;
    }

  private:
    [[nodiscard]] bool isExcluded(math::Vec3 point) const {
        // clang-format off
        return std::ranges::any_of(options.exclusions, [point](const Exclusion& zone) {
            return std::visit([point](const auto& shape) { return shape.contains(point); }, zone);
        });
        // clang-format on
    }

    const Surface& surface;
    const Options& options;
    float leastUp;
    std::vector<double> sums{};
};

// Finds the points close to a place through a hash of cubic cells. Two cells of one slot only cost a comparison more, since the distance decides.
class SurfaceScatter3D::Neighbors final {
  public:
    // The largest distance is what a search reaches, and the count is how many points may come.
    Neighbors(float smallest, float largestDistance, double count) : cellSize(std::max(smallest, largestDistance * 0.5F)), reach(static_cast<int>(std::ceil(largestDistance / cellSize))), slots(std::bit_ceil(static_cast<std::size_t>(std::max(count, 16.0))), kNone) {}

    // Tells whether every point keeps its own distance and this one from the place.
    [[nodiscard]] bool isFree(math::Vec3 place, float distance) const noexcept {
        const std::array<std::int64_t, 3> cell = getCell(place);
        // The cell of the place comes first, since on a surface that is almost full the point in the way lies there.
        if (!isFree(cell, place, distance)) {
            return false;
        }

        for (int z = -reach; z <= reach; ++z) {
            for (int y = -reach; y <= reach; ++y) {
                for (int x = -reach; x <= reach; ++x) {
                    if ((x != 0 || y != 0 || z != 0) && !isFree({cell[0] + x, cell[1] + y, cell[2] + z}, place, distance)) {
                        return false;
                    }
                }
            }
        }

        return true;
    }

    void add(math::Vec3 place, float distance) {
        std::uint32_t& slot = slots[getSlot(getCell(place))];
        points.push_back({place, distance, slot});
        slot = static_cast<std::uint32_t>(points.size() - 1);
    }

  private:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;

    struct Point {
        math::Vec3 place{};
        float distance = 0.0F;
        std::uint32_t next = kNone;
    };

    [[nodiscard]] std::array<std::int64_t, 3> getCell(math::Vec3 place) const noexcept {
        return {countCells(place.x, cellSize), countCells(place.y, cellSize), countCells(place.z, cellSize)};
    }

    [[nodiscard]] std::size_t getSlot(const std::array<std::int64_t, 3>& cell) const noexcept {
        std::uint64_t value = (static_cast<std::uint64_t>(cell[0]) * 0x9E3779B97F4A7C15ULL) ^ (static_cast<std::uint64_t>(cell[1]) * 0xC2B2AE3D27D4EB4FULL) ^ (static_cast<std::uint64_t>(cell[2]) * 0x165667B19E3779F9ULL);
        value = (value ^ (value >> 32U)) * 0xBF58476D1CE4E5B9ULL;
        return static_cast<std::size_t>((value ^ (value >> 29U)) & (slots.size() - 1));
    }

    [[nodiscard]] bool isFree(const std::array<std::int64_t, 3>& cell, math::Vec3 place, float distance) const noexcept {
        for (std::uint32_t index = slots[getSlot(cell)]; index != kNone; index = points[index].next) {
            const float limit = std::max(distance, points[index].distance);
            if ((points[index].place - place).getLengthSquared() < limit * limit) {
                return false;
            }
        }

        return true;
    }

    float cellSize;
    int reach;
    std::vector<std::uint32_t> slots;
    std::vector<Point> points{};
};

void SurfaceScatter3D::check(const Surface& surface, const Options& options) {
    if (!(options.density >= 0.0F) || !std::isfinite(options.density) || !(options.spacing > 0.0F) || !std::isfinite(options.spacing)) {
        throw std::invalid_argument("Scattering needs a finite density of at least zero and a finite positive spacing.");
    }
    if (options.maximumSpacing != 0.0F && (!(options.maximumSpacing >= options.spacing) || !std::isfinite(options.maximumSpacing))) {
        throw std::invalid_argument("The \"maximumSpacing\" of a scatter must be finite and at least its spacing.");
    }
    if (options.biome && options.layers.empty()) {
        throw std::invalid_argument("The biome of a scatter picks a layer, so it needs \"layers\".");
    }
    if (options.attempts < 1 || options.attempts > kMaxAttempts) {
        throw std::invalid_argument(std::format("Poisson sampling needs between 1 and {} attempts.", kMaxAttempts));
    }
    if (!options.mask.empty() && options.mask.size() != surface.getVertexCount()) {
        throw std::invalid_argument(std::format("The mask of a scatter holds a share for each of the {} vertices of its surface, not {}.", surface.getVertexCount(), options.mask.size()));
    }
    if (std::ranges::any_of(options.mask, [](float share) { return !(share >= 0.0F && share <= 1.0F); })) {
        throw std::invalid_argument("The mask of a scatter holds shares from 0 to 1.");
    }
    if (!math::AngleLimit::halfTurn().holds(options.maxSlope)) {
        throw std::invalid_argument("The steepest slope of a scatter runs from 0 to half a turn.");
    }
    if (!(options.minScale > 0.0F) || !(options.maxScale >= options.minScale) || !std::isfinite(options.maxScale) || !std::isfinite(options.offset)) {
        throw std::invalid_argument("The scales of a scatter must be above 0 and finite, the largest at least the smallest, and its offset finite.");
    }
}

std::vector<SurfaceScatter3D::Instance> SurfaceScatter3D::generate(const Surface& surface, const Options& options, math::Random& random) {
    check(surface, options);
    const procedural::ScatterTypes types(options.weights, options.layers);
    const Spots spots(surface, options);
    const auto spacing = static_cast<double>(options.spacing);
    const bool isPoisson = options.method == Method::Poisson;
    const double expected = isPoisson ? std::ceil(spots.getArea() / (spacing * spacing)) : spots.getArea() * static_cast<double>(options.density);
    if (expected > kMaxPoints) {
        throw std::invalid_argument(std::format("Scattering over this surface would need more than {:.0f} points, so the density must be lower or the spacing larger.", kMaxPoints));
    }
    if (isPoisson && expected * static_cast<double>(options.attempts) > kMaxDraws) {
        throw std::invalid_argument(std::format("Poisson sampling draws up to {:.0f} places over a surface, so it needs fewer attempts or a larger spacing.", kMaxDraws));
    }

    std::vector<Spots::Spot> kept;
    if (isPoisson) {
        const float largest = std::max(options.spacing, options.maximumSpacing);
        const auto candidates = static_cast<std::uint64_t>(expected) * static_cast<std::uint64_t>(options.attempts);
        Neighbors neighbors(options.spacing, largest, expected);
        for (std::uint64_t candidate = 0; candidate < candidates; ++candidate) {
            const std::optional<Spots::Spot> spot = spots.draw(random);
            if (!spot) {
                continue;
            }

            const float distance = options.maximumSpacing > 0.0F ? math::Math::lerp(largest, options.spacing, spot->share) : options.spacing;
            if (neighbors.isFree(spot->position, distance)) {
                neighbors.add(spot->position, distance);
                kept.push_back(*spot);
            }
        }
    } else {
        // The fraction of the expected count becomes one more point with that probability, so the count matches the area on average.
        const double whole = std::floor(expected);
        const std::uint64_t count = static_cast<std::uint64_t>(whole) + (random.chance(static_cast<float>(expected - whole)) ? 1U : 0U);
        for (std::uint64_t point = 0; point < count; ++point) {
            if (const std::optional<Spots::Spot> spot = spots.draw(random)) {
                kept.push_back(*spot);
            }
        }
    }

    const bool isThinned = !isPoisson || options.maximumSpacing == 0.0F;
    std::vector<Instance> instances;
    for (const Spots::Spot& spot : kept) {
        if (isThinned && spot.share < 1.0F && !random.chance(spot.share)) {
            continue;
        }

        const float value = options.layers.empty() || !options.biome ? spot.position.y : options.biome(spot.position);
        const std::optional<std::uint32_t> type = types.pick(value, random);
        if (!type) {
            continue;
        }

        const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), random.range(0.0F, math::Math::kTau));
        const math::Vec3 up = options.alignToNormal ? spot.normal : math::Vec3::up();
        const math::Quat rotation = options.alignToNormal ? math::Quat::between(math::Vec3::up(), up) * turn : turn;
        instances.push_back({.position = spot.position + up * options.offset, .rotation = rotation, .scale = random.range(options.minScale, options.maxScale), .type = *type});
    }

    return instances;
}

std::vector<SurfaceScatter3D::Batch> SurfaceScatter3D::group(std::span<const Instance> instances, float regionSize, std::size_t limit) {
    if (!(regionSize >= 0.0F) || !std::isfinite(regionSize)) {
        throw std::invalid_argument("The size of the regions of a scatter must be 0 or a finite number above it.");
    }

    // The map orders the regions row by row and the types within each one.
    std::map<std::tuple<std::int64_t, std::int64_t, std::uint32_t>, std::vector<Batch>> regions;
    for (const Instance& instance : instances) {
        const std::int64_t column = regionSize > 0.0F ? countCells(instance.position.x, regionSize) : 0;
        const std::int64_t row = regionSize > 0.0F ? countCells(instance.position.z, regionSize) : 0;
        std::vector<Batch>& batches = regions[{row, column, instance.type}];
        if (batches.empty() || batches.back().transforms.size() >= limit) {
            batches.push_back({.type = instance.type});
        }

        batches.back().transforms.push_back(math::Mat4::compose(instance.position, instance.rotation, {instance.scale, instance.scale, instance.scale}));
    }

    std::vector<Batch> result;
    for (auto& [region, batches] : regions) {
        std::ranges::move(batches, std::back_inserter(result));
    }

    return result;
}

} // namespace haylen::procedural3d
