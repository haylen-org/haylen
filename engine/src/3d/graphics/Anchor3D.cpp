#include "haylen/3d/graphics/Anchor3D.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <variant>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void Anchor3D::Options::check() const {
    if (!offset.isFinite() || !pivot.isFinite()) {
        throw std::invalid_argument("The offset and the pivot of a 3D anchor must be finite.");
    }

    if (leader && !(std::isfinite(leader->width) && leader->width > 0.0F)) {
        throw std::invalid_argument("The width of the leader of a 3D anchor must be a finite number above 0.");
    }

    if (leader && leader->color) {
        math::ColorCheck::check(*leader->color, "leader.color", "a 3D anchor");
    }

    if (!(std::isfinite(scaleDistance) && scaleDistance >= 0.0F)) {
        throw std::invalid_argument("The scale distance of a 3D anchor must be a finite number of meters of at least 0.");
    }

    if (!(std::isfinite(minScale) && std::isfinite(maxScale) && minScale > 0.0F && minScale <= maxScale)) {
        throw std::invalid_argument("The minimum and maximum scales of a 3D anchor must be finite numbers above 0, the minimum no larger than the maximum.");
    }

    if (!(std::isfinite(fadeTime) && fadeTime >= 0.0F && std::isfinite(occlusionRadius) && occlusionRadius >= 0.0F)) {
        throw std::invalid_argument("The fade time and the occlusion radius of a 3D anchor must be finite numbers of at least 0.");
    }
}

Anchor3D::Anchor3D(const Camera3D& view, Target followed) : Anchor3D(view, std::move(followed), Options{}) {}

Anchor3D::Anchor3D(const Camera3D& view, Target followed, const Options& settings) : camera(view), target(std::move(followed)), options(settings) {
    checkTarget(target);
    options.check();
}

void Anchor3D::checkTarget(const Target& value) {
    const math::Vec3* point = std::get_if<math::Vec3>(&value);
    if (point != nullptr && !point->isFinite()) {
        throw std::invalid_argument("The point that a 3D anchor follows must be finite.");
    }
}

void Anchor3D::setTarget(Target value) {
    checkTarget(value);
    target = std::move(value);
}

void Anchor3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void Anchor3D::setVisibility(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The visibility of a 3D anchor is a share from 0 to 1.");
    }

    visibility = value;
}

std::optional<math::Vec3> Anchor3D::getWorldPoint() const {
    if (const math::Vec3* point = std::get_if<math::Vec3>(&target)) {
        return *point + options.offset;
    }

    if (const nodes3d::Node3D* node = std::get_if<nodes3d::Node3D>(&target)) {
        if (!node->isValid() || !node->isWorldVisible()) {
            return std::nullopt;
        }

        return node->getWorldPosition() + options.offset;
    }

    const InstanceTarget& followed = std::get<InstanceTarget>(target);
    const std::shared_ptr<RenderWorld3D> world = followed.world.lock();
    if (!world || !world->contains(followed.instance) || !world->isVisible(followed.instance)) {
        return std::nullopt;
    }

    const math::Mat4& transform = world->getTransform(followed.instance);
    return math::Vec3{transform.values[12], transform.values[13], transform.values[14]} + options.offset;
}

// A point in front of the camera lands where the camera projects it on the display, which takes the viewport of the camera as a part of the screen, and a GUI that keeps to the screen keeps to the view of the camera. A point behind it lies far past the edge of the view toward the side the camera would turn to see it, so a GUI that keeps to the screen points the way to turn.
ui::GuiAnchor::Spot Anchor3D::locate(const Frame& frame) {
    const std::optional<math::Vec3> point = getWorldPoint();
    if (!point) {
        opacity.reset();
        return {};
    }

    const math::Vec3 local = camera.getViewMatrix().apply(*point);
    const math::Rect2D area = camera.getViewArea(frame.display);
    const math::Vec3 projected = camera.project(*point, frame.display);
    const bool inFront = -local.z > 0.0F && projected.isFinite();

    Spot spot{.pivot = options.pivot, .clampToScreen = options.clampToScreen, .area = area, .arrow = options.arrow};
    spot.visible = inFront || options.clampToScreen;
    spot.distance = (*point - camera.position).getLength();
    if (inFront) {
        spot.point = {projected.x, projected.y};
    } else {
        const math::Vec2 aside{local.x, -local.y};
        const math::Vec2 direction = aside.isZero() || !aside.isFinite() ? math::Vec2{0.0F, 1.0F} : aside.getNormalized();
        spot.point = area.getCenter() + direction * ((area.width + area.height) * 4.0F);
    }

    if (inFront && options.leader) {
        spot.leader = getLeader(*point - options.offset, frame);
    }

    if (options.scaleDistance > 0.0F) {
        spot.scale = std::clamp(options.scaleDistance / std::max(spot.distance, 1e-3F), options.minScale, options.maxScale);
    }

    // Occlusion counts only where the view can see the point: inside its area and in front of the camera.
    const bool measured = inFront && area.contains(spot.point);
    const float goal = measured ? getOccludedOpacity() : 1.0F;
    ease(frame, goal);
    spot.opacity = *opacity;
    spot.moving = std::fabs(*opacity - goal) > 1e-3F;
    return spot;
}

std::optional<ui::GuiAnchor::Leader> Anchor3D::getLeader(math::Vec3 point, const Frame& frame) const {
    const math::Vec3 local = camera.getViewMatrix().apply(point);
    const math::Vec3 projected = camera.project(point, frame.display);
    if (!(-local.z > 0.0F && projected.isFinite())) {
        return std::nullopt;
    }

    return Leader{.point = {projected.x, projected.y}, .color = options.leader->color, .width = options.leader->width};
}

float Anchor3D::getOccludedOpacity() const noexcept {
    switch (options.occlusion) {
    case Occlusion::None:
        return 1.0F;
    case Occlusion::Hide:
        return visibility >= 0.5F ? 1.0F : 0.0F;
    case Occlusion::Fade:
        return visibility;
    }

    return 1.0F;
}

// The first frame that shows the anchor takes the goal at once, and each later frame moves toward it by its share of the fade time.
void Anchor3D::ease(const Frame& frame, float goal) {
    if (!opacity || options.fadeTime <= 0.0F) {
        opacity = goal;
        easedFrame = frame.number;
        return;
    }

    if (frame.number == easedFrame) {
        return;
    }

    easedFrame = frame.number;
    const float step = frame.seconds / options.fadeTime;
    const float difference = goal - *opacity;
    opacity = std::fabs(difference) <= step ? goal : *opacity + std::copysign(step, difference);
}

} // namespace haylen::graphics3d
