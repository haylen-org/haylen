#include "haylen/3d/procedural/Erosion3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// Runs the drops over heights measured in spacings, so a slope is the difference between two samples side by side.
class Erosion3D::Drops final {
  public:
    Drops(std::span<float> values, const Grid& size, const Rain& chosen) : heights(values), grid(size), options(chosen), random(chosen.seed) {
        float total = 0.0F;
        for (int z = -options.radius; z <= options.radius; ++z) {
            for (int x = -options.radius; x <= options.radius; ++x) {
                const float weight = static_cast<float>(options.radius) - math::Vec2{static_cast<float>(x), static_cast<float>(z)}.getLength();
                if (weight > 0.0F) {
                    brush.push_back({x, z, weight});
                    total += weight;
                }
            }
        }
        for (Touch& touch : brush) {
            touch.weight /= total;
        }
    }

    void run() {
        for (int drop = 0; drop < options.drops; ++drop) {
            follow();
        }
    }

  private:
    // A sample around the one that a drop digs, with its share of the hole.
    struct Touch {
        int x = 0;
        int z = 0;
        float weight = 0.0F;
    };

    // The height and the slope of the ground under a drop, blended between the four samples around it, whose first one and the shares between them it keeps.
    struct Spot {
        int x = 0;
        int z = 0;
        math::Vec2 share{};
        float height = 0.0F;
        math::Vec2 slope{};
        bool isOnRim = false;
    };

    [[nodiscard]] std::size_t getIndex(int x, int z) const noexcept {
        return static_cast<std::size_t>(z) * static_cast<std::size_t>(grid.width) + static_cast<std::size_t>(x);
    }

    // Tells whether a place lies at least as many samples inside the sides of the grid.
    [[nodiscard]] bool isInside(math::Vec2 place, int margin) const noexcept {
        const auto low = static_cast<float>(margin);
        return place.x >= low && place.y >= low && place.x <= static_cast<float>(grid.width - 1 - margin) && place.y <= static_cast<float>(grid.depth - 1 - margin);
    }

    [[nodiscard]] Spot look(math::Vec2 place) const noexcept {
        Spot spot;
        spot.x = std::min(static_cast<int>(place.x), grid.width - 2);
        spot.z = std::min(static_cast<int>(place.y), grid.depth - 2);
        spot.share = place - math::Vec2{static_cast<float>(spot.x), static_cast<float>(spot.z)};
        const float corner = heights[getIndex(spot.x, spot.z)];
        const float right = heights[getIndex(spot.x + 1, spot.z)];
        const float front = heights[getIndex(spot.x, spot.z + 1)];
        const float across = heights[getIndex(spot.x + 1, spot.z + 1)];
        spot.slope = {math::Math::lerp(right - corner, across - front, spot.share.y), math::Math::lerp(front - corner, across - right, spot.share.x)};
        spot.height = math::Math::lerp(math::Math::lerp(corner, right, spot.share.x), math::Math::lerp(front, across, spot.share.x), spot.share.y);
        spot.isOnRim = !isInside(place, options.radius);
        return spot;
    }

    // Follows one drop, which dries up evenly over its steps and leaves everything it carries behind, besides what it takes out of the grid. It runs over the rim without changing it, so one that climbs onto the rim out of a hollow fills the hollow first.
    void follow() {
        math::Vec2 place{};
        place.x = random.nextFloat() * static_cast<float>(grid.width - 1);
        place.y = random.nextFloat() * static_cast<float>(grid.depth - 1);
        math::Vec2 direction{};
        float speed = 1.0F;
        float carried = 0.0F;
        Spot spot = look(place);
        for (int step = 0; step < options.steps; ++step) {
            direction = direction * options.inertia - spot.slope * (1.0F - options.inertia);
            const float length = direction.getLength();
            if (!(length > 0.0F)) {
                break;
            }

            direction = direction / length;
            place = place + direction;
            if (!isInside(place, 0)) {
                return;
            }

            const Spot next = look(place);
            const float fall = spot.height - next.height;
            const float water = 1.0F - static_cast<float>(step + 1) / static_cast<float>(options.steps);
            const float room = std::max(fall * speed * water * options.capacity, kLeastRoom);
            if (fall < 0.0F || carried > room) {
                // A drop that ran uphill fills the pit behind it, and one that carries too much leaves a share of it.
                carried -= settle(spot, fall < 0.0F ? std::min(-fall, carried) : (carried - room) * options.deposition);
            } else {
                carried += dig(spot, next.height, std::min((room - carried) * options.erosion, fall));
            }

            speed = std::sqrt(std::max(speed * speed + fall * options.gravity, 0.0F));
            spot = next;
        }

        settle(spot, carried);
    }

    // Leaves ground on the four samples around the spot and returns how much, none on the rim.
    float settle(const Spot& spot, float amount) {
        if (spot.isOnRim) {
            return 0.0F;
        }

        const std::array<std::pair<std::size_t, float>, 4> parts{{
            {getIndex(spot.x, spot.z), (1.0F - spot.share.x) * (1.0F - spot.share.y)},
            {getIndex(spot.x + 1, spot.z), spot.share.x * (1.0F - spot.share.y)},
            {getIndex(spot.x, spot.z + 1), (1.0F - spot.share.x) * spot.share.y},
            {getIndex(spot.x + 1, spot.z + 1), spot.share.x * spot.share.y},
        }};
        for (const auto& [index, share] : parts) {
            heights[index] += amount * share;
        }

        return amount;
    }

    // Digs around the spot and returns what the drop took, nothing on the rim. Water never digs a sample below the ground it runs down to, the base of its way, so no pit opens under a slope.
    [[nodiscard]] float dig(const Spot& spot, float base, float amount) {
        if (spot.isOnRim) {
            return 0.0F;
        }

        const int centerX = spot.x + (spot.share.x > 0.5F ? 1 : 0);
        const int centerZ = spot.z + (spot.share.y > 0.5F ? 1 : 0);
        float taken = 0.0F;
        for (const Touch& touch : brush) {
            float& height = heights[getIndex(centerX + touch.x, centerZ + touch.z)];
            const float part = std::min(amount * touch.weight, std::max(height - base, 0.0F));
            height -= part;
            taken += part;
        }

        return taken;
    }

    // What even a slow drop on flat ground carries, in spacings, so plains wear a little too.
    static constexpr float kLeastRoom = 0.005F;

    std::span<float> heights;
    Grid grid;
    const Rain& options;
    math::Random random;
    std::vector<Touch> brush{};
};

void Erosion3D::check(std::span<const float> heights, const Grid& grid) {
    const double samples = static_cast<double>(grid.width) * static_cast<double>(grid.depth);
    if (grid.width < 2 || grid.depth < 2 || samples > static_cast<double>(kMaxSamples)) {
        throw std::invalid_argument(std::format("Erosion works on a grid of at least 2 by 2 heights and of up to {} together.", kMaxSamples));
    }

    if (heights.size() != static_cast<std::size_t>(grid.width) * static_cast<std::size_t>(grid.depth)) {
        throw std::invalid_argument(std::format("The grid of the erosion has {} by {} heights, but the list holds {}.", grid.width, grid.depth, heights.size()));
    }

    if (!(grid.spacing > 0.0F) || !std::isfinite(grid.spacing)) {
        throw std::invalid_argument("The spacing of the erosion must be above 0 and finite.");
    }

    // The drops measure heights in spacings and the slides in meters, so both stay far from the end of the range of a float.
    const double highest = kMaxHeight * std::min(static_cast<double>(grid.spacing), 1.0);
    if (!std::ranges::all_of(heights, [highest](float height) { return std::fabs(static_cast<double>(height)) <= highest; })) {
        throw std::invalid_argument(std::format("The heights of the erosion must stay within {0:.0f} meters and within {0:.0f} spacings from 0.", kMaxHeight));
    }
}

void Erosion3D::check(const Grid& grid, const Rain& rain) {
    const auto isShare = [](float value) { return value >= 0.0F && value <= 1.0F; };
    if (!isShare(rain.inertia) || !isShare(rain.erosion) || !isShare(rain.deposition)) {
        throw std::invalid_argument("The inertia, the erosion and the deposition of the rain are shares from 0 to 1.");
    }

    if (!(rain.capacity >= 0.0F && rain.capacity <= kMaxStrength) || !(rain.gravity >= 0.0F && rain.gravity <= kMaxStrength)) {
        throw std::invalid_argument(std::format("The capacity and the gravity of the rain run from 0 to {:.0f}.", kMaxStrength));
    }

    if (rain.radius < 1 || rain.radius > kMaxRadius) {
        throw std::invalid_argument(std::format("The radius of the rain runs from 1 to {} samples.", kMaxRadius));
    }

    if (std::min(grid.width, grid.depth) < 2 * rain.radius + 2) {
        throw std::invalid_argument("The rain needs a grid whose sides are longer than two of its radii.");
    }

    const double mostSteps = getMaxRainSteps(rain.radius);
    if (rain.drops < 0 || rain.steps < 1 || static_cast<double>(rain.drops) * static_cast<double>(rain.steps) > mostSteps) {
        throw std::invalid_argument(std::format("The drops of a rain with the radius {} take at least one step each and up to {:.0f} together.", rain.radius, mostSteps));
    }
}

// A hole of the radius 8 takes about three times as long as one of the radius 3, and one of the radius 16 about five times.
double Erosion3D::getMaxRainSteps(int radius) noexcept {
    return std::floor(kMaxRainSteps / static_cast<double>(1 + radius / 4));
}

void Erosion3D::check(const Grid& grid, const Slides& slides) {
    const double samples = static_cast<double>(grid.width) * static_cast<double>(grid.depth);
    if (slides.passes < 0 || static_cast<double>(slides.passes) * samples > kMaxSlideSamples) {
        throw std::invalid_argument(std::format("The passes of the slides are from 0 on and work on up to {:.0f} heights together.", kMaxSlideSamples));
    }

    if (!(slides.restAngle >= 0.0F && slides.restAngle < math::Math::kHalfPi) || !(slides.rate > 0.0F && slides.rate <= 1.0F)) {
        throw std::invalid_argument("The angle of rest of the slides runs from 0 to a quarter turn, and their rate from above 0 to 1.");
    }
}

Erosion3D::Marks Erosion3D::erode(std::span<float> heights, const Grid& grid, const Options& options) {
    check(heights, grid);
    if (options.rain) {
        check(grid, *options.rain);
    }

    if (options.slides) {
        check(grid, *options.slides);
    }

    const std::vector<float> before(heights.begin(), heights.end());
    if (options.rain) {
        // Only what the drops changed goes back into meters, since the way through spacings and back rounds a height.
        std::vector<float> ground(heights.begin(), heights.end());
        std::ranges::for_each(ground, [&grid](float& height) { height /= grid.spacing; });
        const std::vector<float> dry = ground;
        Drops(ground, grid, *options.rain).run();
        for (std::size_t sample = 0; sample < heights.size(); ++sample) {
            heights[sample] = ground[sample] == dry[sample] ? heights[sample] : ground[sample] * grid.spacing;
        }
    }

    if (options.slides) {
        slide(heights, grid, *options.slides);
    }

    Marks marks;
    marks.worn.reserve(heights.size());
    marks.settled.reserve(heights.size());
    for (std::size_t sample = 0; sample < heights.size(); ++sample) {
        marks.worn.push_back(std::max(before[sample] - heights[sample], 0.0F));
        marks.settled.push_back(std::max(heights[sample] - before[sample], 0.0F));
    }

    return marks;
}

void Erosion3D::slide(std::span<float> heights, const Grid& grid, const Slides& slides) {
    // The four samples beside each one, whose ground slides toward it where it stands too steep. Half of the difference, shared among four neighbors, evens two samples out without passing the balance.
    static constexpr std::array<std::array<int, 2>, 4> kSides{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
    const float rest = math::Math::sin(slides.restAngle) / math::Math::cos(slides.restAngle) * grid.spacing;
    std::vector<float> before(heights.size());
    for (int pass = 0; pass < slides.passes; ++pass) {
        std::ranges::copy(heights, before.begin());
        for (int z = 0; z < grid.depth; ++z) {
            for (int x = 0; x < grid.width; ++x) {
                const std::size_t index = static_cast<std::size_t>(z) * static_cast<std::size_t>(grid.width) + static_cast<std::size_t>(x);
                float moved = 0.0F;
                for (const std::array<int, 2>& side : kSides) {
                    const int besideX = x + side[0];
                    const int besideZ = z + side[1];
                    if (besideX < 0 || besideZ < 0 || besideX >= grid.width || besideZ >= grid.depth) {
                        continue;
                    }

                    const float fall = before[static_cast<std::size_t>(besideZ) * static_cast<std::size_t>(grid.width) + static_cast<std::size_t>(besideX)] - before[index];
                    moved += std::max(fall - rest, 0.0F) - std::max(-fall - rest, 0.0F);
                }
                heights[index] = before[index] + moved * slides.rate * 0.25F;
            }
        }
    }
}

} // namespace haylen::procedural3d
