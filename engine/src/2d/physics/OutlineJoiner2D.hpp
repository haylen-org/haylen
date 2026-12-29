#pragma once

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Joins open outlines that go on where another one ends, such as the chains that share the ground of a tile layer, into the whole outline.
class OutlineJoiner2D final {
  public:
    // The outlines hold their `points` and whether they are `closed`. An outline whose ends meet closes, and the outlines keep the order of their first parts. Where several outlines start at the end of one, such as at the corner where two tiles touch, it goes on with the one that turns the most to its right on screen, so each outline stays around its own ground.
    template <typename Outline> static void join(std::vector<Outline>& outlines) {
        std::multimap<std::pair<float, float>, std::size_t> starts;
        for (std::size_t index = 0; index < outlines.size(); ++index) {
            if (!outlines[index].closed && outlines[index].points.size() > 1) {
                starts.emplace(toKey(outlines[index].points.front()), index);
            }
        }

        std::vector<bool> joined(outlines.size(), false);
        for (std::size_t index = 0; index < outlines.size(); ++index) {
            Outline& outline = outlines[index];
            if (joined[index] || outline.closed || outline.points.size() < 2) {
                continue;
            }

            // The outline itself waits among the starts, so it closes where it is the way on.
            for (std::size_t next = takeNext(starts, outlines, outline.points); next != index && next < outlines.size(); next = takeNext(starts, outlines, outline.points)) {
                const std::vector<math::Vec2>& more = outlines[next].points;
                outline.points.insert(outline.points.end(), more.begin() + 1, more.end());
                joined[next] = true;
            }

            if (outline.points.size() > 3 && outline.points.front() == outline.points.back()) {
                outline.points.pop_back();
                outline.closed = true;
            }
        }

        std::size_t index = 0;
        std::erase_if(outlines, [&joined, &index](const Outline&) { return joined[index++]; });
    }

  private:
    // Takes the outline that goes on from the end of the points out of the starts, or returns the count of the outlines when none does.
    template <typename Outline> [[nodiscard]] static std::size_t takeNext(std::multimap<std::pair<float, float>, std::size_t>& starts, const std::vector<Outline>& outlines, const std::vector<math::Vec2>& points) {
        const math::Vec2 end = points.back();
        const math::Vec2 way = end - points[points.size() - 2];
        const auto [first, last] = starts.equal_range(toKey(end));
        auto best = last;
        float most = 0.0F;
        for (auto start = first; start != last; ++start) {
            const math::Vec2 onward = outlines[start->second].points[1] - end;
            const float turn = math::Math::atan2(math::Vec2::cross(way, onward), math::Vec2::dot(way, onward));
            if (best == last || turn > most) {
                best = start;
                most = turn;
            }
        }

        if (best == last) {
            return outlines.size();
        }

        const std::size_t found = best->second;
        starts.erase(best);
        return found;
    }

    [[nodiscard]] static std::pair<float, float> toKey(math::Vec2 point) noexcept {
        return {point.x, point.y};
    }
};

} // namespace haylen::physics2d
