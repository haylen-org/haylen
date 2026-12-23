#include "2d/graphics/BlurPyramid2D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::graphics2d {

// Averaging four texels for each halving spreads a pixel evenly over the square of a texel of the size, and the blur of the size and the spline that reads it add their own spread in its texels.
float BlurPyramid2D::getVariance(std::size_t level) noexcept {
    const float texel = std::ldexp(1.0F, static_cast<int>(level) + 1);
    return (texel * texel - 1.0F) / 12.0F + (kKernelVariance + kSplineVariance) * texel * texel;
}

std::size_t BlurPyramid2D::getLevelCount(int width, int height, float radius) noexcept {
    if (!(radius > 0.0F)) {
        return 0;
    }

    const float deviation = radius * kDeviation;
    std::size_t count = 1;
    while (count < kLevels && getVariance(count - 1) < deviation * deviation && std::min(width, height) >> (count + 1) >= kSmallest) {
        ++count;
    }

    return count;
}

math::Vec2 BlurPyramid2D::getLevelSize(int width, int height, std::size_t level) noexcept {
    const int shift = static_cast<int>(level) + 1;
    return {static_cast<float>(std::max(1, width >> shift)), static_cast<float>(std::max(1, height >> shift))};
}

math::Rect2D BlurPyramid2D::getSlot(int width, int height, std::size_t level) noexcept {
    const math::Vec2 size = getLevelSize(width, height, level);
    if (level == 0) {
        return {0.0F, 0.0F, size.x, size.y};
    }

    float top = 0.0F;
    for (std::size_t above = 1; above < level; ++above) {
        top += getLevelSize(width, height, above).y;
    }

    return {getLevelSize(width, height, 0).x, top, size.x, size.y};
}

math::Vec2 BlurPyramid2D::getAtlasSize(int width, int height, std::size_t levels) noexcept {
    math::Vec2 size;
    for (std::size_t level = 0; level < levels; ++level) {
        size = math::Vec2::max(size, getSlot(width, height, level).getMax());
    }

    return size;
}

float BlurPyramid2D::getMargin(std::size_t levels) noexcept {
    return kMargin * std::ldexp(1.0F, static_cast<int>(levels));
}

math::Transform2D BlurPyramid2D::place(const math::Rect2D& area) noexcept {
    return {area.width, 0.0F, 0.0F, area.height, area.x, area.y};
}

BlurPyramid2D::Params BlurPyramid2D::makeParams(const BlurDraw2D& draw, const math::Transform2D& placement, const Box* box, int width, int height, std::size_t levels, math::Vec2 atlas) {
    const math::Vec2 size{static_cast<float>(width), static_cast<float>(height)};
    const BlurMap2D& map = draw.map;
    Params params;
    writeRows(placement, size, params.across, params.down);
    if (map.kind == BlurMap2D::Kind::Linear) {
        const std::array<float, 3> line = map.getLine({params.across[3], params.down[3]});
        params.shape = {line[0], line[1], line[2], 0.0F};
    } else if (map.kind == BlurMap2D::Kind::Radial) {
        params.shape = {map.center.x, map.center.y, 1.0F / map.reach.x, 1.0F / map.reach.y};
    }

    float edge = 0.0F;
    if (box != nullptr) {
        writeRows(place(box->pixels), size, params.boxAcross, params.boxDown);
        edge = box->leavesRest ? 2.0F : 1.0F;
    }

    const float base = draw.radius * kDeviation;
    params.settings = {map.kind == BlurMap2D::Kind::Radial ? 1.0F : 0.0F, static_cast<float>(map.stopCount), static_cast<float>(levels), edge};
    params.base = {base * base, 0.0F, 0.0F, 0.0F};

    for (std::size_t index = 0; index < kLevels; ++index) {
        params.steps[index] = {map.stops[index].offset, map.stops[index].radius * kDeviation, getVariance(index), 0.0F};
        if (index < levels) {
            const math::Rect2D slot = getSlot(width, height, index);
            params.slots[index] = {slot.x / atlas.x, slot.y / atlas.y, slot.width / atlas.x, slot.height / atlas.y};
        }
    }

    return params;
}

void BlurPyramid2D::writeRows(const math::Transform2D& placement, math::Vec2 size, Params::Vector& across, Params::Vector& down) {
    const math::Transform2D inverse = placement.getInverse();
    across = {inverse.a * size.x, inverse.c * size.y, inverse.tx, std::hypot(placement.a, placement.b)};
    down = {inverse.b * size.x, inverse.d * size.y, inverse.ty, std::hypot(placement.c, placement.d)};
}

} // namespace haylen::graphics2d
