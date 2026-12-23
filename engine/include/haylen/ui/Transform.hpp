#pragma once

#include <memory>

#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// How a node draws on top of the place its layout gives it, and the form its box takes there. The offset moves the node and its children together with their input areas, while the scale around the center of the node, the opacity and the tint change only how they look. Children inherit the transform of their parents, and tweens animate it natively through the transform handle of a GUI node.
struct Transform {
    math::Vec2 offset{};
    math::Vec2 scale{1.0F, 1.0F};
    float opacity = 1.0F;
    math::Color tint = math::Color::white();

    // The polygon that the box of the node takes as its form in place of the one of its style, whose progress is read as the node draws, so a morph that a tween moves records and lays out nothing. The children keep their own forms.
    std::shared_ptr<graphics2d::PolygonShape2D> polygon{};

    // Returns whether scale, opacity or tint change the drawing, which is when the vertices of the node need reshaping.
    [[nodiscard]] bool isReshaping() const noexcept {
        return scale != math::Vec2{1.0F, 1.0F} || opacity != 1.0F || tint != math::Color::white();
    }
};

} // namespace haylen::ui
