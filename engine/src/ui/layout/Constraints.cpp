#include "haylen/ui/layout/Constraints.hpp"

#include <algorithm>

namespace haylen::ui {

Constraints Constraints::forWidth(float width) noexcept {
    Constraints constraints;
    if (width < kUnbounded) {
        constraints.width = {.minimum = 0.0F, .maximum = std::max(0.0F, width), .mode = Mode::AtMost};
    }

    return constraints;
}

Constraints Constraints::forExactWidth(float width) noexcept {
    Constraints constraints;
    constraints.width = {.minimum = std::max(0.0F, width), .maximum = std::max(0.0F, width), .mode = Mode::Exactly};
    return constraints;
}

Constraints Constraints::exactly(math::Vec2 size) noexcept {
    Constraints constraints;
    constraints.width = {.minimum = std::max(0.0F, size.x), .maximum = std::max(0.0F, size.x), .mode = Mode::Exactly};
    constraints.height = {.minimum = std::max(0.0F, size.y), .maximum = std::max(0.0F, size.y), .mode = Mode::Exactly};
    return constraints;
}

Constraints Constraints::atMost(math::Vec2 size) noexcept {
    Constraints constraints;
    constraints.width = {.minimum = 0.0F, .maximum = std::max(0.0F, size.x), .mode = Mode::AtMost};
    constraints.height = {.minimum = 0.0F, .maximum = std::max(0.0F, size.y), .mode = Mode::AtMost};
    return constraints;
}

Constraints Constraints::fromRoom(math::Vec2 room) noexcept {
    Constraints constraints;
    if (room.x >= 0.0F) {
        constraints.width = {.minimum = 0.0F, .maximum = room.x, .mode = Mode::AtMost};
    }

    if (room.y >= 0.0F) {
        constraints.height = {.minimum = 0.0F, .maximum = room.y, .mode = Mode::AtMost};
    }

    return constraints;
}

Constraints::Axis Constraints::deflateAxis(const Axis& axis, float length) noexcept {
    if (axis.mode == Mode::Unbounded) {
        return {.minimum = std::max(0.0F, axis.minimum - length), .maximum = 0.0F, .mode = Mode::Unbounded};
    }

    return {.minimum = std::max(0.0F, axis.minimum - length), .maximum = std::max(0.0F, axis.maximum - length), .mode = axis.mode};
}

Constraints Constraints::deflate(float horizontal, float vertical) const noexcept {
    Constraints constraints;
    constraints.width = deflateAxis(width, horizontal);
    constraints.height = deflateAxis(height, vertical);
    return constraints;
}

float Constraints::constrainAxis(const Axis& axis, float length) noexcept {
    switch (axis.mode) {
    case Mode::Exactly:
        return axis.maximum;
    case Mode::AtMost:
        return std::clamp(length, axis.minimum, std::max(axis.minimum, axis.maximum));
    case Mode::Unbounded:
        break;
    }

    return std::max(length, axis.minimum);
}

math::Vec2 Constraints::constrain(math::Vec2 size) const noexcept {
    return {constrainAxis(width, size.x), constrainAxis(height, size.y)};
}

} // namespace haylen::ui
