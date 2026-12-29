#include "haylen/2d/graphics/Camera2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Noise2D.hpp"

namespace haylen::graphics2d {

const math::Noise2D& Camera2D::getShakeNoise() {
    static const math::Noise2D noise(0x5A4B3C2D);
    return noise;
}

float Camera2D::lerpAngle(float from, float to, float amount) noexcept {
    return from + math::Math::wrapAngle(to - from) * amount;
}

Camera2D Camera2D::blend(const Camera2D& from, const Camera2D& to, float amount) {
    Camera2D result = to;
    result.position = math::Vec2::lerp(from.position, to.position, amount);
    result.offset = math::Vec2::lerp(from.offset, to.offset, amount);
    result.rotation = lerpAngle(from.getViewRotation(), to.getViewRotation(), amount);
    result.smoothedRotation = result.rotation;
    if (to.rotationMode == RotationMode::Upright && from.rotationMode != RotationMode::Upright) {
        result.rotationMode = RotationMode::Instant;
        result.shakeAngle = 0.0F;
    }

    result.zoom = {std::exp(math::Math::lerp(std::log(from.zoom.x), std::log(to.zoom.x), amount)), std::exp(math::Math::lerp(std::log(from.zoom.y), std::log(to.zoom.y), amount))};
    if (from.viewport && to.viewport) {
        result.viewport = math::Rect2D::fromMinMax(math::Vec2::lerp(from.viewport->getMin(), to.viewport->getMin(), amount), math::Vec2::lerp(from.viewport->getMax(), to.viewport->getMax(), amount));
    }

    return result;
}

void Camera2D::setZoom(math::Vec2 value) {
    if (std::isnan(value.x) || std::isnan(value.y)) {
        throw std::invalid_argument("The camera zoom must be a number.");
    }

    zoom = {std::clamp(value.x, minZoom, maxZoom), std::clamp(value.y, minZoom, maxZoom)};
}

void Camera2D::setMinZoom(float value) {
    if (!(value > 0.0F && value <= maxZoom)) {
        throw std::invalid_argument("The smallest zoom must be above 0 and not above the largest zoom.");
    }

    minZoom = value;
    setZoom(zoom);
}

void Camera2D::setMaxZoom(float value) {
    if (!(value >= minZoom)) {
        throw std::invalid_argument("The largest zoom must not be below the smallest zoom.");
    }

    maxZoom = value;
    setZoom(zoom);
}

math::Vec2 Camera2D::getWorldViewSize(const math::Rect2D& screen) const noexcept {
    return getViewRect(screen).getSize() / zoom;
}

math::Vec2 Camera2D::limitPosition(math::Vec2 point, const math::Rect2D& screen) const noexcept {
    if (!limits) {
        return point;
    }

    const math::Vec2 worldView = getWorldViewSize(screen);
    const math::Vec2 before = anchor == Anchor::Center ? worldView * 0.5F : math::Vec2{};
    const math::Rect2D& area = *limits;
    const float x = area.width <= worldView.x ? area.getCenter().x - worldView.x * 0.5F + before.x : std::clamp(point.x, area.getLeft() + before.x, area.getRight() - worldView.x + before.x);
    const float y = area.height <= worldView.y ? area.getCenter().y - worldView.y * 0.5F + before.y : std::clamp(point.y, area.getTop() + before.y, area.getBottom() - worldView.y + before.y);
    return {x, y};
}

float Camera2D::getViewRotation() const noexcept {
    if (rotationMode == RotationMode::Upright) {
        return 0.0F;
    }

    return rotationMode == RotationMode::Smooth ? smoothedRotation : rotation;
}

void Camera2D::update(float deltaSeconds) noexcept {
    // An eased rotation that is not a number would never reach a number again, so it starts anew from the rotation.
    const bool eases = rotationMode == RotationMode::Smooth && std::isfinite(smoothedRotation);
    smoothedRotation = eases ? lerpAngle(smoothedRotation, rotation, math::Math::dampFactor(rotationSmoothingSpeed, deltaSeconds)) : rotation;

    // A time that is not a number starts anew too, so one bad step never ends every later shake.
    time += static_cast<double>(deltaSeconds);
    time = std::isfinite(time) ? time : 0.0;
    flashLeft = std::max(0.0F, flashLeft - deltaSeconds);
    trauma = std::max(0.0F, trauma - traumaDecay * deltaSeconds);
    if (trauma <= 0.0F) {
        shakeDirection = {};
    }

    // Shake strength grows with the square of trauma so small hits stay subtle.
    const float strength = trauma * trauma;
    const math::Noise2D::Slide way = math::Noise2D::slide(time * static_cast<double>(shakeFrequency), 0.0);
    const math::Noise2D& noise = getShakeNoise();
    if (!shakeDirection.isZero()) {
        shakeOffset = shakeDirection * (noise.simplex(0.0F, 1.0F, way) * maxShakeOffset * strength);
        shakeAngle = 0.0F;
        return;
    }

    shakeOffset = math::Vec2{noise.simplex(0.0F, 1.0F, way), noise.simplex(0.0F, 2.0F, way)} * (maxShakeOffset * strength);
    shakeAngle = noise.simplex(0.0F, 3.0F, way) * maxShakeAngle * strength;
}

void Camera2D::clampToLimits(const math::Rect2D& screen) noexcept {
    position = limitPosition(position, screen);
}

void Camera2D::resetSmoothing() noexcept {
    smoothedRotation = rotation;
}

void Camera2D::snapTo(math::Vec2 point, const math::Rect2D& screen) noexcept {
    position = limitPosition(point, screen);
    smoothedRotation = rotation;
}

void Camera2D::zoomAt(float factor, math::Vec2 screenPoint, const math::Rect2D& screen) {
    const math::Vec2 before = screenToWorld(screenPoint, screen);
    setZoom(zoom * factor);
    position += before - screenToWorld(screenPoint, screen);
}

void Camera2D::addTrauma(float amount) noexcept {
    trauma = math::Math::saturate(trauma + amount);
    shakeDirection = {};
}

void Camera2D::shake(float amount, math::Vec2 direction) {
    shakeDirection = direction.getNormalized();
    trauma = math::Math::saturate(trauma + amount);
}

void Camera2D::flash(math::Color color, float duration) noexcept {
    flashColor = color;
    flashLength = std::max(duration, 0.0F);
    flashLeft = flashLength;
}

// The flash fades fast at first and slowly at the end, which reads as a bright hit that settles.
math::Color Camera2D::getFlashColor() const noexcept {
    if (!(flashLeft > 0.0F)) {
        return math::Color::transparent();
    }

    const float left = flashLeft / flashLength;
    return flashColor.withAlpha(flashColor.a * left * left);
}

void Camera2D::setTrauma(float value) noexcept {
    trauma = math::Math::saturate(value);
}

math::Vec2 Camera2D::getRenderPosition() const noexcept {
    const math::Vec2 shaken = position + offset + shakeOffset;
    return pixelSnap ? math::Vec2::round(shaken * zoom) / zoom : shaken;
}

audio::Listener Camera2D::getAudioListener() const noexcept {
    const math::Vec2 heard = position + offset;
    return {.position = {heard.x, heard.y, 0.0F}};
}

float Camera2D::getRenderRotation() const noexcept {
    return rotationMode == RotationMode::Upright ? 0.0F : getViewRotation() + shakeAngle;
}

// A snapped view keeps its center on a whole view pixel too, so a view of an odd size does not put the world half a pixel off.
math::Vec2 Camera2D::getPivot(math::Vec2 viewSize) const noexcept {
    if (anchor != Anchor::Center) {
        return {};
    }

    const math::Vec2 middle = viewSize * 0.5F;
    return pixelSnap ? math::Vec2::floor(middle) : middle;
}

math::Transform2D Camera2D::viewTransform(math::Vec2 viewSize) const noexcept {
    return math::Transform2D::translation(getPivot(viewSize)) * math::Transform2D::scaling(zoom) * math::Transform2D::rotation(-getRenderRotation()) * math::Transform2D::translation(-getRenderPosition());
}

math::Vec2 Camera2D::worldToScreen(math::Vec2 world, const math::Rect2D& screen) const noexcept {
    const math::Rect2D view = getViewRect(screen);
    return view.getMin() + viewTransform(view.getSize()).apply(world);
}

math::Vec2 Camera2D::screenToWorld(math::Vec2 point, const math::Rect2D& screen) const noexcept {
    const math::Rect2D view = getViewRect(screen);
    const math::Vec2 fromPivot = (point - view.getMin() - getPivot(view.getSize())) / zoom;
    return getRenderPosition() + fromPivot.rotated(getRenderRotation());
}

std::array<math::Vec2, 4> Camera2D::getViewCorners(const math::Rect2D& screen) const noexcept {
    const math::Rect2D view = getViewRect(screen);
    return {screenToWorld(view.getMin(), screen), screenToWorld({view.getRight(), view.getTop()}, screen), screenToWorld(view.getMax(), screen), screenToWorld({view.getLeft(), view.getBottom()}, screen)};
}

math::Rect2D Camera2D::visibleBounds(const math::Rect2D& screen) const noexcept {
    return math::Geometry2D::bounds(getViewCorners(screen));
}

math::Ray2D Camera2D::screenRay(math::Vec2 point, const math::Rect2D& screen) const noexcept {
    return math::Ray2D::between(screenToWorld(getViewRect(screen).getCenter(), screen), screenToWorld(point, screen));
}

void Camera2D::debugDraw(Renderer2D& renderer, const math::Rect2D& screen, const DrawOrder2D& order) const {
    const float thickness = kDebugThickness * renderer.getCanvasUnitSize();
    const std::array<math::Vec2, 4> corners = getViewCorners(screen);
    renderer.drawPolyline(corners, thickness, math::Color::fromHex(0xC0FFFFFFU), true, order);

    if (limits) {
        renderer.drawRectOutline(*limits, thickness, math::Color::fromHex(0xE0FF5A4AU), order);
    }
}

} // namespace haylen::graphics2d
