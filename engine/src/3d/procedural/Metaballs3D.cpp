#include "haylen/3d/procedural/Metaballs3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "3d/procedural/MarchingCubes3D.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::procedural3d {

class Metaballs3D::Samples final {
  public:
    explicit Samples(const Metaballs3D& source) : metaballs(source) {}

    [[nodiscard]] float getSample(int x, int y, int z) const noexcept {
        return metaballs.values[metaballs.getIndex(x, y, z)];
    }
    [[nodiscard]] math::Vec3 getPlace(int x, int y, int z) const noexcept {
        return metaballs.options.box.min + math::Vec3{static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)} * metaballs.options.spacing;
    }

    // The slope between the samples beside a sample, which points out of the balls.
    [[nodiscard]] math::Vec3 getGradient(int x, int y, int z) const noexcept {
        const Cells& range = metaballs.active;
        const int left = std::max(x - 1, range.first.x);
        const int right = std::min(x + 1, range.end.x);
        const int below = std::max(y - 1, range.first.y);
        const int above = std::min(y + 1, range.end.y);
        const int back = std::max(z - 1, range.first.z);
        const int front = std::min(z + 1, range.end.z);
        return {
            (getSample(right, y, z) - getSample(left, y, z)) / static_cast<float>(right - left),
            (getSample(x, above, z) - getSample(x, below, z)) / static_cast<float>(above - below),
            (getSample(x, y, front) - getSample(x, y, back)) / static_cast<float>(front - back),
        };
    }

    // The vertices take their colors from the balls once the walk placed them.
    [[nodiscard]] static bool hasColors() noexcept {
        return false;
    }
    [[nodiscard]] static math::Color getColor(int, int, int) noexcept {
        return math::Color::white();
    }

  private:
    const Metaballs3D& metaballs;
};

Metaballs3D::Metaballs3D(const Options& value) : options(value) {
    const math::Vec3 size = value.box.getSize();
    if (!value.box.min.isFinite() || !value.box.max.isFinite() || !(size.x > 0.0F && size.y > 0.0F && size.z > 0.0F)) {
        throw std::invalid_argument("The box of metaballs needs finite corners and a size above 0 along every axis.");
    }

    if (!(value.spacing > 0.0F) || !std::isfinite(value.spacing)) {
        throw std::invalid_argument("The spacing of metaballs must be a number of meters above 0.");
    }

    if (!(value.reach > 1.0F && value.reach <= kMaxReach)) {
        throw std::invalid_argument(std::format("The reach of metaballs must be a number of radii above 1 and up to {}.", kMaxReach));
    }

    const std::array<float, 3> counts{std::ceil(size.x / value.spacing), std::ceil(size.y / value.spacing), std::ceil(size.z / value.spacing)};
    if (!(counts[0] * counts[1] * counts[2] <= static_cast<float>(kMaxCells))) {
        throw std::invalid_argument(std::format("The box of the metaballs holds more than {} cells. Give it a longer \"spacing\" or a smaller \"box\".", kMaxCells));
    }

    cells.end = {static_cast<int>(counts[0]), static_cast<int>(counts[1]), static_cast<int>(counts[2])};
    const float share = 1.0F - 1.0F / (value.reach * value.reach);
    threshold = share * share;
}

std::optional<Metaballs3D::Cells> Metaballs3D::findCells(std::span<const Ball> balls) const {
    if (balls.size() > kMaxBalls) {
        throw std::invalid_argument(std::format("Metaballs take at most {} balls, not {}.", kMaxBalls, balls.size()));
    }

    std::optional<Cells> found;
    for (std::size_t place = 0; place < balls.size(); ++place) {
        const Ball& ball = balls[place];
        if (!ball.position.isFinite() || !std::isfinite(ball.strength) || !(ball.radius > 0.0F) || !std::isfinite(getReach(ball))) {
            throw std::invalid_argument(std::format("The ball {} of the metaballs needs a finite position and strength and a radius above 0.", place + 1));
        }

        if (ball.strength <= 0.0F) {
            continue;
        }

        const float distance = getReach(ball);
        const Range x = findRange(ball.position.x, distance, options.box.min.x, 0, cells.end.x);
        const Range y = findRange(ball.position.y, distance, options.box.min.y, 0, cells.end.y);
        const Range z = findRange(ball.position.z, distance, options.box.min.z, 0, cells.end.z);
        if (x.first >= x.last || y.first >= y.last || z.first >= z.last) {
            continue;
        }

        if (!found) {
            found = Cells{.first = {x.first, y.first, z.first}, .end = {x.last, y.last, z.last}};
            continue;
        }

        found->first = {std::min(found->first.x, x.first), std::min(found->first.y, y.first), std::min(found->first.z, z.first)};
        found->end = {std::max(found->end.x, x.last), std::max(found->end.y, y.last), std::max(found->end.z, z.last)};
    }

    return found;
}

// The numbers stay floats until they lie inside the range, so a ball far away overflows no integer.
Metaballs3D::Range Metaballs3D::findRange(float center, float distance, float origin, int first, int end) const noexcept {
    const float from = std::floor((center - distance - origin) / options.spacing);
    const float to = std::ceil((center + distance - origin) / options.spacing);
    const auto lowest = static_cast<float>(first);
    const auto highest = static_cast<float>(end);
    return {.first = static_cast<int>(std::clamp(from, lowest, highest)), .last = static_cast<int>(std::clamp(to, lowest, highest))};
}

void Metaballs3D::build(std::span<const Ball> balls, core::JobSystem& jobs, Geometry3D& surface) {
    surface.positions.clear();
    surface.normals.clear();
    surface.colors.clear();
    surface.indices.clear();
    const std::optional<Cells> found = findCells(balls);
    if (!found) {
        return;
    }

    active = *found;
    values.resize(getIndex(active.end.x, active.end.y, active.end.z) + 1);
    const auto layers = static_cast<std::size_t>(active.end.z - active.first.z);
    const std::size_t count = (layers + kSlabLayers - 1) / kSlabLayers;
    slabs.resize(std::max(slabs.size(), count));

    // clang-format off
    jobs.parallelFor(0, layers + 1, 1, [this, balls](std::size_t first, std::size_t end) {
        for (std::size_t layer = first; layer < end; ++layer) {
            sampleLayer(balls, active.first.z + static_cast<int>(layer));
        }
    });
    jobs.parallelFor(0, count, 1, [this, balls](std::size_t first, std::size_t end) {
        for (std::size_t slab = first; slab < end; ++slab) {
            buildSlab(balls, static_cast<int>(slab));
        }
    });
    // clang-format on

    for (const Geometry3D& slab : std::span(slabs).first(count)) {
        const auto base = static_cast<std::uint32_t>(surface.positions.size());
        surface.positions.insert(surface.positions.end(), slab.positions.begin(), slab.positions.end());
        surface.normals.insert(surface.normals.end(), slab.normals.begin(), slab.normals.end());
        surface.colors.insert(surface.colors.end(), slab.colors.begin(), slab.colors.end());
        for (const std::uint32_t index : slab.indices) {
            surface.indices.push_back(base + index);
        }
    }
}

// The value of a sample is the threshold less the pulls of the balls, so it lies below zero inside them as a distance does.
void Metaballs3D::sampleLayer(std::span<const Ball> balls, int z) {
    const Samples samples(*this);
    const auto layer = std::span(values).subspan(getIndex(active.first.x, active.first.y, z), getIndex(active.end.x, active.end.y, z) - getIndex(active.first.x, active.first.y, z) + 1);
    std::ranges::fill(layer, threshold);
    for (const Ball& ball : balls) {
        const float reach = getReach(ball);
        const Range layers = findRange(ball.position.z, reach, options.box.min.z, active.first.z, active.end.z);
        if (z < layers.first || z > layers.last) {
            continue;
        }

        const float reachSquared = reach * reach;
        const Range columns = findRange(ball.position.x, reach, options.box.min.x, active.first.x, active.end.x);
        const Range rows = findRange(ball.position.y, reach, options.box.min.y, active.first.y, active.end.y);
        for (int y = rows.first; y <= rows.last; ++y) {
            for (int x = columns.first; x <= columns.last; ++x) {
                const float distanceSquared = math::Vec3::distanceSquared(samples.getPlace(x, y, z), ball.position);
                if (distanceSquared < reachSquared) {
                    const float share = 1.0F - distanceSquared / reachSquared;
                    values[getIndex(x, y, z)] -= ball.strength * share * share;
                }
            }
        }
    }

    closeRim(z);
}

// No ball reaches the samples on the faces of the box, which closes the surface there.
void Metaballs3D::closeRim(int z) {
    const bool isFace = z == 0 || z == cells.end.z;
    for (int y = active.first.y; y <= active.end.y; ++y) {
        const bool isEdge = isFace || y == 0 || y == cells.end.y;
        for (int x = active.first.x; x <= active.end.x; ++x) {
            if (isEdge || x == 0 || x == cells.end.x) {
                values[getIndex(x, y, z)] = threshold;
            }
        }
    }
}

void Metaballs3D::buildSlab(std::span<const Ball> balls, int slab) {
    Cells part = active;
    part.first.z = active.first.z + slab * kSlabLayers;
    part.end.z = std::min(part.first.z + kSlabLayers, active.end.z);
    Geometry3D& geometry = slabs[static_cast<std::size_t>(slab)];
    geometry.positions.clear();
    geometry.normals.clear();
    geometry.indices.clear();
    MarchingCubes3D(Samples(*this), part, 0.0F, geometry).build();
    paint(balls, geometry);
}

void Metaballs3D::paint(std::span<const Ball> balls, Geometry3D& slab) const {
    slab.colors.assign(slab.positions.size(), math::Color::transparent());
    for (std::size_t vertex = 0; vertex < slab.positions.size(); ++vertex) {
        math::Color sum = math::Color::transparent();
        float total = 0.0F;
        for (const Ball& ball : balls) {
            const float reach = getReach(ball);
            const float distanceSquared = math::Vec3::distanceSquared(slab.positions[vertex], ball.position);
            if (ball.strength <= 0.0F || distanceSquared >= reach * reach) {
                continue;
            }

            const float share = 1.0F - distanceSquared / (reach * reach);
            const float weight = ball.strength * share * share;
            sum = {sum.r + ball.color.r * weight, sum.g + ball.color.g * weight, sum.b + ball.color.b * weight, sum.a + ball.color.a * weight};
            total += weight;
        }

        slab.colors[vertex] = total > 0.0F ? math::Color{sum.r / total, sum.g / total, sum.b / total, sum.a / total} : math::Color::white();
    }
}

} // namespace haylen::procedural3d
