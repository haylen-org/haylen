#include "haylen/2d/graphics/CameraRig2D.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics2d {

void CameraRig2D::requireKind(Kind wanted, const char* refusal) const {
    if (kind != wanted) {
        throw std::logic_error(refusal);
    }
}

math::Insets CameraRig2D::getSlack(math::Vec2 worldView) const noexcept {
    const math::Vec2 half = worldView * 0.5F;
    const math::Vec2 dead = deadZone * 0.5F;
    const math::Insets drag = dragMargins;
    return {
        .left = dead.x + (dragHorizontal ? half.x * drag.left : 0.0F),
        .top = dead.y + (dragVertical ? half.y * drag.top : 0.0F),
        .right = dead.x + (dragHorizontal ? half.x * drag.right : 0.0F),
        .bottom = dead.y + (dragVertical ? half.y * drag.bottom : 0.0F),
    };
}

math::Vec2 CameraRig2D::getRestingPoint(math::Vec2 target, math::Vec2 worldView) const noexcept {
    const math::Vec2 half = worldView * 0.5F;
    math::Vec2 resting = target;
    if (!dragHorizontal) {
        resting.x += half.x * (dragOffset.x < 0.0F ? dragMargins.right : dragMargins.left) * dragOffset.x;
    }

    if (!dragVertical) {
        resting.y += half.y * (dragOffset.y < 0.0F ? dragMargins.bottom : dragMargins.top) * dragOffset.y;
    }

    return resting;
}

// The goal stays put while the target moves inside the slack around its resting point.
void CameraRig2D::moveGoal(math::Vec2 target, math::Vec2 worldView) noexcept {
    if (camera->anchor == Camera2D::Anchor::TopLeft) {
        goal = target;
        return;
    }

    const math::Vec2 resting = getRestingPoint(target, worldView);
    const math::Insets slack = getSlack(worldView);
    goal.x = std::clamp(goal.x, resting.x - slack.right, resting.x + slack.left);
    goal.y = std::clamp(goal.y, resting.y - slack.bottom, resting.y + slack.top);
}

void CameraRig2D::follow(math::Vec2 target, float deltaSeconds, const math::Rect2D& screen) noexcept {
    if (!following) {
        following = true;
        lastTarget = target;
        lead = {};
        goal = camera->position;
    }

    // The look-ahead leads the target by its velocity and eases, so a sudden stop does not jerk the view back.
    if (deltaSeconds > 0.0F) {
        const math::Vec2 wanted = ((target - lastTarget) * (lookAheadTime / deltaSeconds)).clampedLength(maxLookAhead);
        lead += (wanted - lead) * math::Math::dampFactor(lookAheadSmoothingSpeed, deltaSeconds);
    }

    lastTarget = target;
    moveGoal(target + lead, camera->getWorldViewSize(screen));

    if (smoothing == Smoothing::Off) {
        camera->position = camera->limitPosition(goal, screen);
        return;
    }

    const math::Vec2 wanted = smoothing == Smoothing::PositionAndLimits ? camera->limitPosition(goal, screen) : goal;
    camera->position += (wanted - camera->position) * math::Math::dampFactor(smoothingSpeed, deltaSeconds);
    if (smoothing == Smoothing::Position) {
        camera->position = camera->limitPosition(camera->position, screen);
    }
}

void CameraRig2D::update(math::Vec2 target, float deltaSeconds, const math::Rect2D& screen) {
    if (kind == Kind::Zones) {
        frameZone(target, deltaSeconds);
    }

    follow(project(target), deltaSeconds, screen);
}

void CameraRig2D::frame(std::span<const math::Vec2> points, float padding, float deltaSeconds, const math::Rect2D& screen) {
    requireKind(Kind::Follow, "Only a camera rig of the kind \"follow\" frames points.");
    if (points.empty()) {
        throw std::invalid_argument("Framing needs at least one point.");
    }

    const math::Rect2D bounds = math::Geometry2D::bounds(points).expanded(padding);
    const math::Vec2 viewSize = camera->getViewRect(screen).getSize();
    const float fit = std::min(viewSize.x / std::max(bounds.width, 1e-3F), viewSize.y / std::max(bounds.height, 1e-3F));
    const math::Vec2 wanted{fit, fit};
    const math::Vec2 zoom = camera->getZoom();
    camera->setZoom(smoothing == Smoothing::Off ? wanted : zoom + (wanted - zoom) * math::Math::dampFactor(smoothingSpeed, deltaSeconds));

    const math::Vec2 center = bounds.getCenter();
    follow(camera->anchor == Camera2D::Anchor::TopLeft ? center - camera->getWorldViewSize(screen) * 0.5F : center, deltaSeconds, screen);
}

void CameraRig2D::snapTo(math::Vec2 point, const math::Rect2D& screen) noexcept {
    following = true;
    lastTarget = point;
    lead = {};
    goal = point;
    camera->snapTo(point, screen);
}

void CameraRig2D::resetSmoothing(const math::Rect2D& screen) noexcept {
    if (following) {
        camera->position = camera->limitPosition(goal, screen);
    }

    camera->resetSmoothing();
}

void CameraRig2D::align(const math::Rect2D& screen) noexcept {
    if (!following) {
        following = true;
        lastTarget = camera->position;
        lead = {};
    }

    goal = camera->anchor == Camera2D::Anchor::TopLeft ? lastTarget + lead : getRestingPoint(lastTarget + lead, camera->getWorldViewSize(screen));
}

void CameraRig2D::drawDebug(Renderer2D& renderer, const math::Rect2D& screen, const DrawOrder2D& order) const {
    if (camera->anchor == Camera2D::Anchor::TopLeft) {
        return;
    }

    // The target moves inside this box without moving the goal, which the view follows.
    const float thickness = kDebugThickness * renderer.getCanvasUnitSize();
    const math::Vec2 worldView = camera->getWorldViewSize(screen);
    const math::Insets slack = getSlack(worldView);
    const math::Vec2 rest = getRestingPoint({}, worldView);
    const math::Vec2 anchorPoint = following ? goal : camera->position;
    const math::Rect2D box = math::Rect2D::fromMinMax(anchorPoint - math::Vec2{slack.left, slack.top} - rest, anchorPoint + math::Vec2{slack.right, slack.bottom} - rest);
    renderer.drawRectOutline(box, thickness, math::Color::fromHex(0xFFD84AE0U), order);

    if (following) {
        const float arm = thickness * 6.0F;
        renderer.drawLine(lastTarget - math::Vec2{arm, 0.0F}, lastTarget + math::Vec2{arm, 0.0F}, thickness, math::Color::fromHex(0x4AD8FFFFU), order);
        renderer.drawLine(lastTarget - math::Vec2{0.0F, arm}, lastTarget + math::Vec2{0.0F, arm}, thickness, math::Color::fromHex(0x4AD8FFFFU), order);
    }
}

void CameraRig2D::setZoneDefaults(const ZoneDefaults& value) {
    requireKind(Kind::Zones, "Only a camera rig of the kind \"zones\" has zones.");
    if (!(value.blendTime >= 0.0F) || !(value.zoom.x > 0.0F && value.zoom.y > 0.0F)) {
        throw std::invalid_argument("A camera rig needs a blend time of zero or more and a positive zoom.");
    }

    zoneDefaults = value;
}

void CameraRig2D::addZone(Zone zone) {
    requireKind(Kind::Zones, "Only a camera rig of the kind \"zones\" has zones.");
    if (zone.name.empty() || !(zone.area.width > 0.0F && zone.area.height > 0.0F)) {
        throw std::invalid_argument("A camera zone needs a name and an area of a positive size.");
    }

    if (zone.zoom && !(zone.zoom->x > 0.0F && zone.zoom->y > 0.0F)) {
        throw std::invalid_argument("The camera zone \"" + zone.name + "\" needs a positive zoom.");
    }

    const auto found = std::ranges::find(zones, zone.name, &Zone::name);
    if (found != zones.end()) {
        *found = std::move(zone);
        return;
    }

    zones.push_back(std::move(zone));
}

void CameraRig2D::removeZone(std::string_view name) noexcept {
    std::erase_if(zones, [name](const Zone& zone) { return zone.name == name; });
}

void CameraRig2D::clearZones() noexcept {
    zones.clear();
}

void CameraRig2D::setRail(std::vector<math::Vec2> points) {
    requireKind(Kind::Rail, "Only a camera rig of the kind \"rail\" has a rail.");
    if (points.size() < 2) {
        throw std::invalid_argument("A camera rail needs two points or more.");
    }

    rail = std::move(points);
}

math::Vec2 CameraRig2D::project(math::Vec2 point) const noexcept {
    if (rail.empty()) {
        return point;
    }

    math::Vec2 nearest = rail.front();
    float best = std::numeric_limits<float>::max();
    for (std::size_t index = 0; index + 1 < rail.size(); ++index) {
        const math::Vec2 start = rail[index];
        const math::Vec2 along = rail[index + 1] - start;
        const float length = along.getLengthSquared();
        const float share = length > 0.0F ? std::clamp(math::Vec2::dot(point - start, along) / length, 0.0F, 1.0F) : 0.0F;
        const math::Vec2 candidate = start + along * share;
        const float distance = math::Vec2::distanceSquared(candidate, point);
        if (distance < best) {
            best = distance;
            nearest = candidate;
        }
    }

    return nearest;
}

// The zone of highest priority that holds the target wins, and between zones of equal priority the zone the target is in already stays.
std::optional<std::size_t> CameraRig2D::pick(math::Vec2 target) const noexcept {
    std::optional<std::size_t> chosen;
    for (std::size_t index = 0; index < zones.size(); ++index) {
        const Zone& zone = zones[index];
        if (!zone.area.contains(target)) {
            continue;
        }

        const bool higher = !chosen || zone.priority > zones[*chosen].priority;
        const bool holds = chosen && zone.priority == zones[*chosen].priority && current == zone.name;
        if (higher || holds) {
            chosen = index;
        }
    }

    return chosen;
}

const CameraRig2D::Zone* CameraRig2D::getZone() const noexcept {
    if (!current) {
        return nullptr;
    }

    const auto found = std::ranges::find(zones, *current, &Zone::name);
    return found != zones.end() ? &*found : nullptr;
}

CameraRig2D::Framing CameraRig2D::framingOf(const Zone* zone) const {
    if (zone == nullptr) {
        return {.limits = zoneDefaults.limits, .zoom = zoneDefaults.zoom};
    }

    return {.limits = zone->limits.value_or(zone->area), .zoom = zone->zoom.value_or(zoneDefaults.zoom), .offset = zone->offset};
}

CameraRig2D::Framing CameraRig2D::mix(const Framing& start, const Framing& end, float amount) {
    Framing result{.zoom = math::Vec2::lerp(start.zoom, end.zoom, amount), .offset = math::Vec2::lerp(start.offset, end.offset, amount)};
    if (start.limits && end.limits) {
        const math::Vec2 low = math::Vec2::lerp(start.limits->getMin(), end.limits->getMin(), amount);
        const math::Vec2 high = math::Vec2::lerp(start.limits->getMax(), end.limits->getMax(), amount);
        result.limits = math::Rect2D::fromMinMax(low, high);
    } else {
        result.limits = end.limits;
    }

    return result;
}

void CameraRig2D::frameZone(math::Vec2 target, float deltaSeconds) {
    const std::optional<std::size_t> chosen = pick(target);
    const std::optional<std::string_view> name = chosen ? std::optional<std::string_view>(zones[*chosen].name) : std::nullopt;
    if (!started) {
        started = true;
        current = name;
        progress = 1.0F;
    } else if (name != current) {
        from = applied;
        current = name;
        progress = 0.0F;
    }

    progress = zoneDefaults.blendTime > 0.0F ? std::min(1.0F, progress + deltaSeconds / zoneDefaults.blendTime) : 1.0F;
    const float eased = progress * progress * (3.0F - 2.0F * progress);
    applied = progress >= 1.0F ? framingOf(getZone()) : mix(from, framingOf(getZone()), eased);

    camera->limits = applied.limits;
    camera->setZoom(applied.zoom);
    camera->offset = applied.offset;
}

} // namespace haylen::graphics2d
