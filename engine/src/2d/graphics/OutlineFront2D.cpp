#include "2d/graphics/OutlineFront2D.hpp"

#include <algorithm>
#include <limits>

#include "2d/graphics/FrameStorage2D.hpp"

namespace haylen::graphics2d {

void OutlineFront2D::start(std::span<const math::Vec2> points, std::span<const math::Vec2> normals, Side side) {
    const auto count = static_cast<std::uint32_t>(points.size());
    corners.clear();
    closings.clear();
    FrameStorage2D::reserveFor(corners, count);
    FrameStorage2D::reserveFor(closings, static_cast<std::size_t>(count) * 3);
    direction = side == Side::Outside ? 1.0F : -1.0F;
    current = 0.0F;
    limit = std::numeric_limits<float>::max();
    head = 0;
    alive = count;

    for (std::uint32_t index = 0; index < count; ++index) {
        corners.push_back({.normal = normals[index], .previous = (index + count - 1) % count, .next = (index + 1) % count, .joined = index});
    }

    for (std::uint32_t index = 0; index < count; ++index) {
        aim(index, points[index]);
    }

    for (std::uint32_t index = 0; index < count; ++index) {
        measureClosing(index);
    }

    findMeeting();
}

float OutlineFront2D::advance(float distance) {
    while (!closings.empty() && closings.front().distance <= std::min(distance, limit)) {
        std::ranges::pop_heap(closings, std::ranges::greater{}, &Closing::distance);
        const Closing closing = closings.back();
        closings.pop_back();
        const Corner& corner = corners[closing.corner];
        if (corner.joined != closing.corner || corner.version != closing.version) {
            continue;
        }

        current = std::max(current, closing.distance);
        if (alive <= 3) {
            limit = current;
            break;
        }

        join(closing.corner);
    }

    current = std::max(current, std::min(distance, limit));
    return current;
}

math::Vec2 OutlineFront2D::getPosition(std::size_t point) noexcept {
    auto corner = static_cast<std::uint32_t>(point);
    while (corners[corner].joined != corner) {
        corners[corner].joined = corners[corners[corner].joined].joined;
        corner = corners[corner].joined;
    }

    return corners[corner].origin + corners[corner].velocity * current;
}

void OutlineFront2D::collectCorners(std::vector<std::uint32_t>& list) const {
    list.clear();
    FrameStorage2D::reserveFor(list, alive);
    std::uint32_t corner = head;
    for (std::uint32_t index = 0; index < alive; ++index) {
        list.push_back(corner);
        corner = corners[corner].next;
    }
}

// The corner of two edges that move by one along their normals moves by the sum of the normals over one plus their cosine.
void OutlineFront2D::aim(std::uint32_t index, math::Vec2 position) {
    Corner& corner = corners[index];
    const math::Vec2 before = corners[corner.previous].normal;
    const float opening = 1.0F + math::Vec2::dot(before, corner.normal);
    if (opening < kLeastOpening) {
        limit = std::min(limit, current);
        corner.velocity = {};
    } else {
        corner.velocity = (before + corner.normal) * (direction / opening);
    }

    corner.origin = position - corner.velocity * current;
}

void OutlineFront2D::measureClosing(std::uint32_t index) {
    const Corner& corner = corners[index];
    const Corner& next = corners[corner.next];
    const math::Vec2 along = corner.normal.getPerpendicular();
    const float rate = math::Vec2::dot(next.velocity - corner.velocity, along);
    if (!(rate < 0.0F)) {
        return;
    }

    const float length = math::Vec2::dot(next.origin - corner.origin, along);
    FrameStorage2D::append(closings, {.distance = std::max(-length / rate, current), .corner = index, .version = corner.version});
    std::ranges::push_heap(closings, std::ranges::greater{}, &Closing::distance);
}

// The corner at the start of an edge without a length takes the edge that starts at its other corner, which joins it.
void OutlineFront2D::join(std::uint32_t index) {
    Corner& corner = corners[index];
    const std::uint32_t gone = corner.next;
    const math::Vec2 position = math::Vec2::lerp(corner.origin + corner.velocity * current, corners[gone].origin + corners[gone].velocity * current, 0.5F);
    corners[gone].joined = index;
    corner.normal = corners[gone].normal;
    corner.next = corners[gone].next;
    corners[corner.next].previous = index;
    ++corner.version;
    ++corners[corner.previous].version;
    head = index;
    --alive;

    aim(index, position);
    measureClosing(corner.previous);
    measureClosing(index);
}

// Only an outline that turns both ways meets itself, and only its corners that turn against the way of the front run into another edge, which moves toward them.
void OutlineFront2D::findMeeting() {
    const auto turnOf = [this](const Corner& corner) { return math::Vec2::cross(corners[corner.previous].normal, corner.normal) * -direction; };
    const bool bent = std::ranges::any_of(corners, [&turnOf](const Corner& corner) { return turnOf(corner) < 0.0F; }) && std::ranges::any_of(corners, [&turnOf](const Corner& corner) { return turnOf(corner) > 0.0F; });
    if (!bent) {
        return;
    }

    for (std::uint32_t index = 0; index < corners.size(); ++index) {
        const Corner& corner = corners[index];
        if (!(turnOf(corner) < 0.0F)) {
            continue;
        }

        for (std::uint32_t edge = corner.next; edge != corner.previous; edge = corners[edge].next) {
            const Corner& from = corners[edge];
            const Corner& to = corners[from.next];
            const float apart = math::Vec2::dot(corner.origin - from.origin, from.normal) * direction;
            const float closing = 1.0F - math::Vec2::dot(corner.velocity, from.normal) * direction;
            if (!(apart > 0.0F && closing > 0.0F) || apart >= limit * closing) {
                continue;
            }

            const float distance = apart / closing;
            const math::Vec2 along = from.normal.getPerpendicular();
            const math::Vec2 meeting = corner.origin + corner.velocity * distance;
            const bool reaches = math::Vec2::dot(meeting - from.origin - from.velocity * distance, along) >= 0.0F && math::Vec2::dot(meeting - to.origin - to.velocity * distance, along) <= 0.0F;
            if (reaches) {
                limit = distance;
            }
        }
    }
}

} // namespace haylen::graphics2d
