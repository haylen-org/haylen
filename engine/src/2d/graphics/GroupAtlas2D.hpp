#pragma once

#include <cstddef>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Places the images of groups side by side on the shelves of pages, so the groups of one page render in one pass. A page is no larger than the pass that the groups belong to, and an empty texel keeps two images apart. Images that come from the tallest to the smallest waste the least room.
class GroupAtlas2D final {
  public:
    struct Place {
        std::size_t page = 0;
        math::Vec2 position{};
    };

    // Starts without a page.
    void begin(math::Vec2 pageLimit) noexcept;
    [[nodiscard]] Place add(math::Vec2 size);

    [[nodiscard]] math::Vec2 getPageSize(std::size_t page) const noexcept;

    // Returns the size of an image that holds what a group draws and is no larger than its pass. It grows in coarse steps, so groups that move and grow take the same images from frame to frame.
    [[nodiscard]] static math::Vec2 getImageSize(math::Vec2 size, math::Vec2 largest) noexcept;

  private:
    static constexpr float kGap = 1.0F;
    static constexpr float kSmallestSide = 64.0F;

    // Returns the first step that holds the length, where steps grow by a half and by a third in turn.
    [[nodiscard]] static float getStep(float length, float longest) noexcept;

    math::Vec2 limit{};
    math::Vec2 cursor{};
    float shelfHeight = 0.0F;
    std::vector<math::Vec2> pages;
};

} // namespace haylen::graphics2d
