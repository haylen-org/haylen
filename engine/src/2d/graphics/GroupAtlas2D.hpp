#pragma once

#include <cstddef>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Places the images of groups and the fields of metaballs side by side on the shelves of pages, so those of one page render in one pass. A page is no larger than the pass that they belong to, and empty texels keep two images apart, one of them unless the images blur. Images that come from the tallest to the smallest waste the least room.
class GroupAtlas2D final {
  public:
    struct Place {
        std::size_t page = 0;
        math::Vec2 position{};
    };

    // How the images lie on a page: every place starts at a multiple of the step, and so many texels at least stay empty between two images.
    struct Spacing {
        float gap = 1.0F;
        float step = 1.0F;
    };

    // Starts without a page.
    void begin(math::Vec2 pageLimit, Spacing pageSpacing) noexcept;
    [[nodiscard]] Place add(math::Vec2 size);

    [[nodiscard]] math::Vec2 getPageSize(std::size_t page) const noexcept;

    // Returns the size of an image that holds what a group draws and is no larger than its pass. It grows in coarse steps, so groups that move and grow take the same images from frame to frame.
    [[nodiscard]] static math::Vec2 getImageSize(math::Vec2 size, math::Vec2 largest) noexcept;

  private:
    static constexpr float kSmallestSide = 64.0F;

    // Returns the first step that holds the length, where steps grow by a half and by a third in turn.
    [[nodiscard]] static float getStep(float length, float longest) noexcept;

    // Returns the first place after an image that ends at the length.
    [[nodiscard]] float getNext(float length) const noexcept;

    math::Vec2 limit{};
    Spacing spacing;
    math::Vec2 cursor{};
    float shelfHeight = 0.0F;
    std::vector<math::Vec2> pages;
};

} // namespace haylen::graphics2d
