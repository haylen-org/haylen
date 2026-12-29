#pragma once

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// Joins open outlines that go on where another one ends, such as the chains that share the ground of a tile layer, into the whole outline.
class OutlineJoiner2D final {
  public:
    // The outlines hold their `points` and whether they are `closed`. An outline whose ends meet closes, and the outlines keep the order of their first parts.
    template <typename Outline> static void join(std::vector<Outline>& outlines) {
        std::map<std::pair<float, float>, std::size_t> starts;
        for (std::size_t index = 0; index < outlines.size(); ++index) {
            if (!outlines[index].closed && outlines[index].points.size() > 1) {
                starts.try_emplace(toKey(outlines[index].points.front()), index);
            }
        }

        std::vector<bool> joined(outlines.size(), false);
        for (std::size_t index = 0; index < outlines.size(); ++index) {
            Outline& outline = outlines[index];
            if (joined[index] || outline.closed || outline.points.size() < 2) {
                continue;
            }

            for (auto next = starts.find(toKey(outline.points.back())); next != starts.end() && next->second != index && !joined[next->second]; next = starts.find(toKey(outline.points.back()))) {
                const std::vector<math::Vec2>& more = outlines[next->second].points;
                outline.points.insert(outline.points.end(), more.begin() + 1, more.end());
                joined[next->second] = true;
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
    [[nodiscard]] static std::pair<float, float> toKey(math::Vec2 point) noexcept {
        return {point.x, point.y};
    }
};

} // namespace haylen::physics2d
