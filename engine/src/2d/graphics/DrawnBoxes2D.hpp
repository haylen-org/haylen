#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

#include "2d/graphics/FrameStorage2D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// The boxes of pixels that a run of draws changed, which tell whether a later draw reads any of them. The boxes stay apart up to a bound, past which the last one takes the rest.
class DrawnBoxes2D final {
  public:
    void clear() noexcept {
        boxes.clear();
    }

    void add(const math::Rect2D& box) {
        if (box.isEmpty()) {
            return;
        }

        if (boxes.size() < kMaxBoxes) {
            FrameStorage2D::append(boxes, box);
        } else {
            boxes.back() = boxes.back().merged(box);
        }
    }

    [[nodiscard]] bool intersects(const math::Rect2D& area) const noexcept {
        return std::ranges::any_of(boxes, [&area](const math::Rect2D& box) { return box.intersects(area); });
    }

  private:
    static constexpr std::size_t kMaxBoxes = 64;

    std::vector<math::Rect2D> boxes;
};

} // namespace haylen::graphics2d
