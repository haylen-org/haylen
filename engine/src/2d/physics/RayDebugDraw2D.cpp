#include "haylen/2d/physics/RayDebugDraw2D.hpp"

namespace haylen::physics2d {

const math::Color RayDebugDraw2D::kMissColor = math::Color::fromHex(0x66CC66CCU);
const math::Color RayDebugDraw2D::kHitColor = math::Color::fromHex(0xFF5544EEU);
const math::Color RayDebugDraw2D::kNormalColor = math::Color::fromHex(0x55AAFFEEU);

math::Vec3 RayDebugDraw2D::toPoint(math::Vec2 point) noexcept {
    return {point.x, point.y, 0.0F};
}

void RayDebugDraw2D::add(std::uint64_t frameIndex, math::Vec2 from, math::Vec2 to, const std::optional<Hit>& hit) {
    if (frameIndex != frame) {
        rays.clear();
        frame = frameIndex;
    }

    rays.push_back({.from = from, .to = to, .hit = hit});
}

void RayDebugDraw2D::drawRay(const debug::DebugDrawClient& target, math::Vec2 from, math::Vec2 to, const std::optional<Hit>& hit) {
    if (!hit) {
        target.drawLine(toPoint(from), toPoint(to), kLineWidth, kMissColor);
        return;
    }

    target.drawLine(toPoint(from), toPoint(hit->point), kLineWidth, kHitColor);
    target.drawCircle(toPoint(hit->point), kHitRadius, kHitColor);

    if (!hit->normal.isZero()) {
        target.drawLine(toPoint(hit->point), toPoint(hit->point + hit->normal * kNormalLength), kLineWidth, kNormalColor);
    }
}

void RayDebugDraw2D::draw(const debug::DebugDrawClient& target) {
    for (const Ray& ray : rays) {
        drawRay(target, ray.from, ray.to, ray.hit);
    }

    rays.clear();
}

} // namespace haylen::physics2d
