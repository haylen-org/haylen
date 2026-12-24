#include "haylen/3d/terrain/TerrainScatter3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::terrain3d {

void TerrainScatter3D::check(const Terrain3D& terrain, const Options& options) {
    if (options.map < 0 || options.map >= terrain.getOptions().densityMaps) {
        throw std::invalid_argument(std::format("A scatter reads one of the density maps of the terrain, and this terrain has {}.", terrain.getOptions().densityMaps));
    }
    if (!(options.spacing > 0.0F) || !std::isfinite(options.spacing)) {
        throw std::invalid_argument("The \"spacing\" of a scatter is a finite number of meters above zero.");
    }
    if (!(options.minScale > 0.0F) || !std::isfinite(options.maxScale) || options.maxScale < options.minScale) {
        throw std::invalid_argument("The \"minScale\" of a scatter is above zero and its \"maxScale\" a finite number from \"minScale\" on.");
    }
    if (!std::isfinite(options.maxSlope)) {
        throw std::invalid_argument("The \"maxSlope\" of a scatter is a finite number of radians.");
    }
    if (options.region && (!options.region->min.isFinite() || !options.region->max.isFinite())) {
        throw std::invalid_argument("The \"region\" of a scatter must be a finite box.");
    }
}

// Mixes the seed with the cell by the finalizer of SplitMix64, so neighboring cells draw unrelated numbers.
std::uint64_t TerrainScatter3D::getCellSeed(std::uint64_t seed, std::int64_t column, std::int64_t row) noexcept {
    std::uint64_t value = seed ^ (static_cast<std::uint64_t>(column) * 0x9E3779B97F4A7C15ULL) ^ (static_cast<std::uint64_t>(row) * 0xC2B2AE3D27D4EB4FULL);
    value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31U);
}

void TerrainScatter3D::scatter(const Terrain3D& terrain, const Options& options, std::vector<Instance>& instances) {
    check(terrain, options);
    const math::Box3D bounds = terrain.getBounds();
    const float minX = options.region ? std::max(options.region->min.x, bounds.min.x) : bounds.min.x;
    const float maxX = options.region ? std::min(options.region->max.x, bounds.max.x) : bounds.max.x;
    const float minZ = options.region ? std::max(options.region->min.z, bounds.min.z) : bounds.min.z;
    const float maxZ = options.region ? std::min(options.region->max.z, bounds.max.z) : bounds.max.z;
    if (minX > maxX || minZ > maxZ) {
        return;
    }

    // A small spacing makes more cells than a whole number holds, so they are counted before their places become whole numbers.
    const float left = std::floor(minX / options.spacing);
    const float right = std::floor(maxX / options.spacing);
    const float front = std::floor(minZ / options.spacing);
    const float back = std::floor(maxZ / options.spacing);
    const double cells = (static_cast<double>(right) - static_cast<double>(left) + 1.0) * (static_cast<double>(back) - static_cast<double>(front) + 1.0);
    if (!(cells <= static_cast<double>(kMaxCells))) {
        throw std::invalid_argument(std::format("A scatter covers at most {} cells, and this one covers {:.0f}. Scatter a smaller region or with a larger \"spacing\".", kMaxCells, cells));
    }

    const auto firstColumn = static_cast<std::int64_t>(left);
    const auto lastColumn = static_cast<std::int64_t>(right);
    const auto firstRow = static_cast<std::int64_t>(front);
    const auto lastRow = static_cast<std::int64_t>(back);
    const float minUp = math::Math::cos(std::clamp(options.maxSlope, 0.0F, math::Math::kPi));
    for (std::int64_t row = firstRow; row <= lastRow; ++row) {
        for (std::int64_t column = firstColumn; column <= lastColumn; ++column) {
            // Every cell draws the same numbers in the same order whether it keeps its instance or not.
            math::Random random(getCellSeed(options.seed, column, row));
            const float x = (static_cast<float>(column) + random.nextFloat()) * options.spacing;
            const float z = (static_cast<float>(row) + random.nextFloat()) * options.spacing;
            const float draw = random.nextFloat();
            const float yaw = random.range(0.0F, math::Math::kTau);
            const float scale = random.range(options.minScale, options.maxScale);
            if (x < minX || x > maxX || z < minZ || z > maxZ || draw >= terrain.sampleDensity(options.map, x, z)) {
                continue;
            }

            const std::optional<float> height = terrain.getHeight(x, z);
            const std::optional<math::Vec3> normal = terrain.getNormal(x, z);
            if (!height || !normal || normal->y < minUp) {
                continue;
            }

            const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), yaw);
            const math::Quat rotation = options.alignToNormal ? math::Quat::between(math::Vec3::up(), *normal) * turn : turn;
            instances.push_back(Instance{.position = {x, *height, z}, .rotation = rotation, .scale = scale});
        }
    }
}

} // namespace haylen::terrain3d
