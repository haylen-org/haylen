#include "haylen/math/PoissonDisk3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::math {

// The cells of a box, small enough to hold at most one sample each, with the cells whose middle a sample can grow to.
class PoissonDisk3D::Grid final {
  public:
    using Cell = std::array<int, 3>;

    Grid(const Box3D& volume, float minimumDistance) : box(volume), distance(minimumDistance), side(minimumDistance / std::sqrt(3.0F)) {
        const Vec3 size = box.getSize();
        const std::array<double, 3> counts{countCells(size.x), countCells(size.y), countCells(size.z)};
        if (counts[0] * counts[1] * counts[2] > kMaxCells) {
            throw std::invalid_argument("The minimum distance is too small for the box, whose sampling grid would need more than 16777216 cells.");
        }

        cells = {static_cast<int>(counts[0]), static_cast<int>(counts[1]), static_cast<int>(counts[2])};
        const std::size_t count = static_cast<std::size_t>(cells[0]) * static_cast<std::size_t>(cells[1]) * static_cast<std::size_t>(cells[2]);
        held.assign(count, -1);
        reached.assign(count, false);
    }

    [[nodiscard]] const Cell& getCells() const noexcept {
        return cells;
    }

    // The part of a cell that lies in the box, since the last cells of a side may reach past it.
    [[nodiscard]] Box3D getPart(const Cell& cell) const noexcept {
        const Vec3 low = box.min + Vec3{static_cast<float>(cell[0]), static_cast<float>(cell[1]), static_cast<float>(cell[2])} * side;
        const Vec3 high = low + Vec3{side, side, side};
        return {.min = Vec3::min(low, box.max), .max = Vec3::min(high, box.max)};
    }

    [[nodiscard]] bool isReached(const Cell& cell) const noexcept {
        return reached[indexOf(cell)];
    }

    [[nodiscard]] bool isFarEnough(Vec3 point, const std::vector<Vec3>& samples) const noexcept {
        const auto [first, last] = getAround(cellOf(point), 2);
        for (int z = first[2]; z <= last[2]; ++z) {
            for (int y = first[1]; y <= last[1]; ++y) {
                for (int x = first[0]; x <= last[0]; ++x) {
                    const int sample = held[indexOf({x, y, z})];
                    if (sample >= 0 && Vec3::distanceSquared(samples[static_cast<std::size_t>(sample)], point) < distance * distance) {
                        return false;
                    }
                }
            }
        }

        return true;
    }

    void add(Vec3 point, int sample) {
        const Cell center = cellOf(point);
        held[indexOf(center)] = sample;

        const float reach = distance * kGrowth;
        const auto [first, last] = getAround(center, static_cast<int>(std::ceil(reach / side)));
        for (int z = first[2]; z <= last[2]; ++z) {
            for (int y = first[1]; y <= last[1]; ++y) {
                for (int x = first[0]; x <= last[0]; ++x) {
                    if (Vec3::distanceSquared(getPart({x, y, z}).getCenter(), point) < reach * reach) {
                        reached[indexOf({x, y, z})] = true;
                    }
                }
            }
        }
    }

  private:
    [[nodiscard]] double countCells(float length) const noexcept {
        return std::max(1.0, std::ceil(static_cast<double>(length) / side));
    }

    [[nodiscard]] Cell cellOf(Vec3 point) const noexcept {
        const Vec3 offset = (point - box.min) / side;
        return {std::clamp(static_cast<int>(offset.x), 0, cells[0] - 1), std::clamp(static_cast<int>(offset.y), 0, cells[1] - 1), std::clamp(static_cast<int>(offset.z), 0, cells[2] - 1)};
    }

    [[nodiscard]] std::size_t indexOf(const Cell& cell) const noexcept {
        return (static_cast<std::size_t>(cell[2]) * static_cast<std::size_t>(cells[1]) + static_cast<std::size_t>(cell[1])) * static_cast<std::size_t>(cells[0]) + static_cast<std::size_t>(cell[0]);
    }

    // The first and the last cell of the block that reaches a number of cells around one.
    [[nodiscard]] std::pair<Cell, Cell> getAround(const Cell& center, int reach) const noexcept {
        Cell first{};
        Cell last{};
        for (std::size_t axis = 0; axis < 3; ++axis) {
            first[axis] = std::max(0, center[axis] - reach);
            last[axis] = std::min(cells[axis] - 1, center[axis] + reach);
        }

        return {first, last};
    }

    Box3D box;
    float distance;
    float side;
    Cell cells{};
    std::vector<int> held;
    std::vector<bool> reached;
};

// The algorithm of Bridson in three dimensions: a grid whose cells hold at most one sample, a seed point, and new points tried in the shell between one and two distances around a random active point until none fits.
std::vector<Vec3> PoissonDisk3D::sample(const Options& options, Random& random) {
    std::vector<Vec3> samples;
    const Box3D& volume = options.volume;
    if (!std::isfinite(options.minimumDistance) || !volume.min.isFinite() || !volume.max.isFinite()) {
        throw std::invalid_argument("Poisson sampling in 3D needs a finite distance and a box whose sides are finite.");
    }

    if (options.attempts < 1 || options.attempts > kMaxAttempts) {
        throw std::invalid_argument("Poisson sampling needs between 1 and 1000 attempts.");
    }

    if (volume.isEmpty() || options.minimumDistance <= 0.0F) {
        return samples;
    }

    Grid grid(volume, options.minimumDistance);
    std::vector<std::size_t> active;

    // clang-format off
    const auto accepted = [&](Vec3 point) {
        return volume.contains(point) && (!options.accept || options.accept(point));
    };
    const auto addSample = [&](Vec3 point) {
        grid.add(point, static_cast<int>(samples.size()));
        active.push_back(samples.size());
        samples.push_back(point);
    };

    // Grows outward from the active samples until none of them can place a neighbor. A point of the shell spreads evenly through its volume when its radius cubed is even between the cubes of the inner and outer radii.
    const auto grow = [&] {
        while (!active.empty()) {
            const auto slot = static_cast<std::size_t>(random.range(0, static_cast<int>(active.size()) - 1));
            const Vec3 origin = samples[active[slot]];
            bool placed = false;
            for (int attempt = 0; attempt < options.attempts; ++attempt) {
                const float radius = options.minimumDistance * Math::pow(random.range(1.0F, kGrowth * kGrowth * kGrowth), 1.0F / 3.0F);
                const Vec3 candidate = origin + random.onSphere(radius);
                if (accepted(candidate) && grid.isFarEnough(candidate, samples)) {
                    addSample(candidate);
                    placed = true;
                    break;
                }
            }

            if (!placed) {
                active[slot] = active.back();
                active.pop_back();
            }
        }
    };
    // clang-format on

    for (int attempt = 0; attempt < options.attempts * 4; ++attempt) {
        const Vec3 seed = random.inBox(volume);
        if (accepted(seed)) {
            addSample(seed);
            break;
        }
    }

    grow();

    // A part of the box that no sample can grow into, such as the second of two islands, takes a sample of its own to grow from.
    const Grid::Cell& cells = grid.getCells();
    for (int z = 0; z < cells[2]; ++z) {
        for (int y = 0; y < cells[1]; ++y) {
            for (int x = 0; x < cells[0]; ++x) {
                const Box3D part = grid.getPart({x, y, z});
                if (grid.isReached({x, y, z}) || !accepted(part.getCenter())) {
                    continue;
                }

                // A cell measures one distance across, so each of its points lies farther than that from a sample that does not reach its middle.
                const Vec3 shifted = random.inBox(part);
                addSample(accepted(shifted) ? shifted : part.getCenter());
                grow();
            }
        }
    }

    return samples;
}

} // namespace haylen::math
