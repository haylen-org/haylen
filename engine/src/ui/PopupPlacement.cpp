#include "haylen/ui/PopupPlacement.hpp"

#include <algorithm>

namespace haylen::ui {

PopupPlacement::Placement PopupPlacement::place(const Request& request) noexcept {
    const Side side = chooseSide(request);
    const float room = std::max(0.0F, getRoom(request, side));
    const math::Rect2D& anchor = request.anchor;
    const math::Rect2D& area = request.area;

    // The popup shrinks to the room on its side across the anchor and to the area along it, so its content scrolls when it is larger.
    math::Rect2D frame;
    if (isVertical(side)) {
        frame.width = std::min(request.size.x, area.width);
        frame.height = std::min(request.size.y, room);
        frame.x = shiftInside(alignAlong(anchor.x, anchor.width, frame.width, request.align), frame.width, area.x, area.width);
        frame.y = side == Side::Bottom ? anchor.getBottom() + request.gap : anchor.y - request.gap - frame.height;
    } else {
        frame.width = std::min(request.size.x, room);
        frame.height = std::min(request.size.y, area.height);
        frame.x = side == Side::Right ? anchor.getRight() + request.gap : anchor.x - request.gap - frame.width;
        frame.y = shiftInside(alignAlong(anchor.y, anchor.height, frame.height, request.align), frame.height, area.y, area.height);
    }

    const math::Vec2 middle = anchor.getCenter();
    const float arrow = isVertical(side) ? std::clamp(middle.x - frame.x, 0.0F, frame.width) : std::clamp(middle.y - frame.y, 0.0F, frame.height);
    return {.frame = frame, .side = side, .arrow = arrow};
}

PopupPlacement::Side PopupPlacement::getOpposite(Side side) noexcept {
    switch (side) {
    case Side::Bottom:
        return Side::Top;
    case Side::Top:
        return Side::Bottom;
    case Side::Right:
        return Side::Left;
    case Side::Left:
        return Side::Right;
    }

    return Side::Top;
}

bool PopupPlacement::isVertical(Side side) noexcept {
    return side == Side::Bottom || side == Side::Top;
}

float PopupPlacement::getRoom(const Request& request, Side side) noexcept {
    const math::Rect2D& anchor = request.anchor;
    const math::Rect2D& area = request.area;
    switch (side) {
    case Side::Bottom:
        return area.getBottom() - anchor.getBottom() - request.gap;
    case Side::Top:
        return anchor.y - request.gap - area.y;
    case Side::Right:
        return area.getRight() - anchor.getRight() - request.gap;
    case Side::Left:
        return anchor.x - request.gap - area.x;
    }

    return 0.0F;
}

// The preferred side wins while the content fits there, then the opposite side, and otherwise the side with more room, the preferred one on a tie.
PopupPlacement::Side PopupPlacement::chooseSide(const Request& request) noexcept {
    const Side opposite = getOpposite(request.side);
    const float needed = isVertical(request.side) ? request.size.y : request.size.x;
    const float preferredRoom = getRoom(request, request.side);
    const float oppositeRoom = getRoom(request, opposite);
    if (needed <= preferredRoom) {
        return request.side;
    }

    if (needed <= oppositeRoom) {
        return opposite;
    }

    return oppositeRoom > preferredRoom ? opposite : request.side;
}

float PopupPlacement::alignAlong(float anchorStart, float anchorLength, float length, Align align) noexcept {
    switch (align) {
    case Align::Start:
        return anchorStart;
    case Align::Center:
        return anchorStart + (anchorLength - length) * 0.5F;
    case Align::End:
        return anchorStart + anchorLength - length;
    }

    return anchorStart;
}

float PopupPlacement::shiftInside(float start, float length, float areaStart, float areaLength) noexcept {
    const float last = areaStart + std::max(0.0F, areaLength - length);
    return std::clamp(start, areaStart, last);
}

} // namespace haylen::ui
