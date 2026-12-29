#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Joins open outlines that go on where another one ends, such as the chains that share the ground of a tile layer, into the whole outline.
class OutlineJoiner2D final {
  public:
    // Ends closer than this many meters meet, just over the 5 millimeters within which the physics merges two points of a chain.
    static constexpr float kGap = 0.006F;

    // The outlines hold their `points` and whether they are `closed`. An outline whose ends meet closes, and the outlines keep the order of their first parts. Where several outlines start at the end of one, such as at the corner where two tiles touch, it goes on with the one that turns the most to its right on screen, so each outline stays around its own ground. Ends that lie no farther apart than the gap in world units meet, since a piece that short makes no chain, and the ones at the same place come first. Two outlines that lead to one place and back make a slit without width, which is left out.
    template <typename Outline> static void join(std::vector<Outline>& outlines, float gap) {
        std::multimap<Place, std::size_t> starts;
        for (std::size_t index = 0; index < outlines.size(); ++index) {
            if (!outlines[index].closed && outlines[index].points.size() > 1) {
                starts.emplace(toPlace(outlines[index].points.front(), gap), index);
            }
        }

        std::vector<bool> joined(outlines.size(), false);
        for (std::size_t index = 0; index < outlines.size(); ++index) {
            Outline& outline = outlines[index];
            if (joined[index] || outline.closed || outline.points.size() < 2) {
                continue;
            }

            // The outline itself waits among the starts, so it closes where it is the way on.
            int parts = 1;
            for (std::size_t next = takeNext(starts, outlines, outline.points, gap); next != index && next < outlines.size(); next = takeNext(starts, outlines, outline.points, gap)) {
                const std::vector<math::Vec2>& more = outlines[next].points;
                outline.points.insert(outline.points.end(), more.begin() + 1, more.end());
                joined[next] = true;
                ++parts;
            }

            if (math::Vec2::distance(outline.points.front(), outline.points.back()) > gap) {
                continue;
            }

            if (outline.points.size() > 3) {
                outline.points.pop_back();
                outline.closed = true;
            } else if (parts > 1) {
                joined[index] = true;
            }
        }

        std::size_t index = 0;
        std::erase_if(outlines, [&joined, &index](const Outline&) { return joined[index++]; });
    }

  private:
    // A square of the world, twice as wide as the gap that ends meet over, so the ends that meet lie in squares side by side.
    using Place = std::pair<std::int64_t, std::int64_t>;

    // The two sides of a joint may round a slanted line this many world units apart.
    static constexpr float kRounding = 0.01F;

    // Takes the outline that goes on from the end of the points out of the starts, or returns the count of the outlines when none does.
    template <typename Outline> [[nodiscard]] static std::size_t takeNext(std::multimap<Place, std::size_t>& starts, const std::vector<Outline>& outlines, const std::vector<math::Vec2>& points, float gap) {
        const math::Vec2 end = points.back();
        const math::Vec2 way = end - points[points.size() - 2];
        auto best = starts.end();
        std::pair<bool, float> most;
        const Place around = toPlace(end, gap);
        for (int near = 0; near < 9; ++near) {
            const auto [first, last] = starts.equal_range({around.first + near % 3 - 1, around.second + near / 3 - 1});
            for (auto start = first; start != last; ++start) {
                const std::vector<math::Vec2>& next = outlines[start->second].points;
                const float distance = math::Vec2::distance(next.front(), end);
                if (distance > gap) {
                    continue;
                }

                const math::Vec2 onward = next[1] - next[0];
                const std::pair turn{distance <= kRounding, math::Math::atan2(math::Vec2::cross(way, onward), math::Vec2::dot(way, onward))};
                if (best == starts.end() || turn > most) {
                    best = start;
                    most = turn;
                }
            }
        }

        if (best == starts.end()) {
            return outlines.size();
        }

        const std::size_t found = best->second;
        starts.erase(best);
        return found;
    }

    [[nodiscard]] static Place toPlace(math::Vec2 point, float gap) noexcept {
        return {std::llround(point.x / (gap * 2.0F)), std::llround(point.y / (gap * 2.0F))};
    }
};

} // namespace haylen::physics2d
