#include "2d/graphics/GroupAtlas2D.hpp"

#include <algorithm>
#include <cmath>

#include "2d/graphics/FrameStorage2D.hpp"

namespace haylen::graphics2d {

void GroupAtlas2D::begin(math::Vec2 pageLimit, Spacing pageSpacing) noexcept {
    limit = pageLimit;
    spacing = pageSpacing;
    pages.clear();
}

GroupAtlas2D::Place GroupAtlas2D::add(math::Vec2 size) {
    if (!pages.empty() && cursor.x + size.x > limit.x) {
        cursor = {0.0F, getNext(cursor.y + shelfHeight)};
        shelfHeight = 0.0F;
    }

    if (pages.empty() || cursor.y + size.y > limit.y) {
        FrameStorage2D::append(pages, {});
        cursor = {};
        shelfHeight = 0.0F;
    }

    const Place place{.page = pages.size() - 1, .position = cursor};
    pages.back() = math::Vec2::max(pages.back(), cursor + size);
    shelfHeight = std::max(shelfHeight, size.y);
    cursor.x = getNext(cursor.x + size.x);
    return place;
}

float GroupAtlas2D::getNext(float length) const noexcept {
    return std::ceil((length + spacing.gap) / spacing.step) * spacing.step;
}

math::Vec2 GroupAtlas2D::getPageSize(std::size_t page) const noexcept {
    return getImageSize(pages[page], limit);
}

math::Vec2 GroupAtlas2D::getImageSize(math::Vec2 size, math::Vec2 largest) noexcept {
    return {getStep(size.x, largest.x), getStep(size.y, largest.y)};
}

float GroupAtlas2D::getStep(float length, float longest) noexcept {
    float step = kSmallestSide;
    while (step < length) {
        const float half = step * 1.5F;
        step = half < length ? step * 2.0F : half;
    }

    return std::min(step, longest);
}

} // namespace haylen::graphics2d
