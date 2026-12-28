#include "debug/AudioDrawing.hpp"

#include <array>
#include <cmath>
#include <cstddef>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::debug {

void AudioDrawing::draw(const core::Engine& engine, const DebugDrawClient& target) {
    using Space = audio::SpatializerClient::Space;
    const DrawingDestination destination = target.getDestination();
    const auto mixer = engine.findClient<audio::MixerClient>();
    if (destination == DrawingDestination::Screen || !mixer.isPresent()) {
        return;
    }

    emitters.clear();
    mixer.readEmitters(HaylenSink{.write = &AudioDrawing::collect, .user = &emitters});

    const Space space = destination == DrawingDestination::View ? Space::World : Space::Plane;
    const audio::SpatializerClient::Spatialization settings = mixer.getSpatialization(space);
    for (const audio::SpatializerClient::Emitter& emitter : emitters) {
        if (emitter.space == space) {
            drawVoice(target, emitter, emitter.ownFalloff ? emitter.falloff.minDistance : settings.minDistance, emitter.ownFalloff ? emitter.falloff.maxDistance : settings.maxDistance);
        }
    }
}

void AudioDrawing::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        static_cast<std::vector<audio::SpatializerClient::Emitter>*>(user)->push_back(core::ContractStruct::read<audio::SpatializerClient::Emitter>(item));
    });
    // clang-format on
}

void AudioDrawing::drawVoice(const DebugDrawClient& target, const audio::SpatializerClient::Emitter& emitter, float minDistance, float maxDistance) {
    const float unit = target.getUnitSize();
    const math::Color faint{kColor.r, kColor.g, kColor.b, kEndOpacity};
    target.drawRing(emitter.position, maxDistance, kLineWidth * unit, faint);
    if (minDistance > 0.0F) {
        target.drawRing(emitter.position, minDistance, kLineWidth * unit, kColor);
    }

    const auto drawCone = emitter.space == audio::SpatializerClient::Space::Plane ? &AudioDrawing::drawPlaneCone : &AudioDrawing::drawWorldCone;
    const float length = math::Math::lerp(minDistance, maxDistance, kConeReach);
    if (emitter.cone.innerAngle < math::Math::kTau) {
        drawCone(target, emitter, emitter.cone.innerAngle, length, kColor);
    }

    if (emitter.cone.outerAngle < math::Math::kTau && emitter.cone.outerAngle > emitter.cone.innerAngle) {
        drawCone(target, emitter, emitter.cone.outerAngle, length, faint);
    }
}

// A direction that leaves the plane straight up or down has no side on it to draw.
void AudioDrawing::drawPlaneCone(const DebugDrawClient& target, const audio::SpatializerClient::Emitter& emitter, float angle, float length, math::Color color) {
    if (emitter.direction.x == 0.0F && emitter.direction.y == 0.0F) {
        return;
    }

    const float width = kLineWidth * target.getUnitSize();
    const float middle = std::atan2(emitter.direction.y, emitter.direction.x);
    const float start = middle - angle * 0.5F;
    const float end = middle + angle * 0.5F;
    for (const float side : {start, end}) {
        target.drawLine(emitter.position, emitter.position + math::Vec3{std::cos(side), std::sin(side), 0.0F} * length, width, color);
    }

    target.drawArc(emitter.position, length, width, start, end, color);
}

void AudioDrawing::drawWorldCone(const DebugDrawClient& target, const audio::SpatializerClient::Emitter& emitter, float angle, float length, math::Color color) {
    const math::Quat rotation = math::Quat::between(math::Vec3::forward(), emitter.direction);
    const math::Vec3 center = emitter.position + rotation.rotate(math::Vec3::forward()) * (length * std::cos(angle * 0.5F));
    const math::Vec3 right = rotation.rotate(math::Vec3::right()) * (length * std::sin(angle * 0.5F));
    const math::Vec3 up = rotation.rotate(math::Vec3::up()) * (length * std::sin(angle * 0.5F));

    std::array<HaylenVec3, kRimPoints> rim{};
    for (std::size_t point = 0; point < rim.size(); ++point) {
        const float turn = math::Math::kTau * static_cast<float>(point) / static_cast<float>(kRimPoints);
        rim[point] = core::ContractValues::toC(center + right * std::cos(turn) + up * std::sin(turn));
    }

    target.drawOutline(rim, kLineWidth, color);
    for (const math::Vec3 side : {right, -right, up, -up}) {
        target.drawLine(emitter.position, center + side, kLineWidth, color);
    }
}

} // namespace haylen::debug
