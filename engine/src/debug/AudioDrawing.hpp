#pragma once

#include <cstddef>
#include <vector>

#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class Engine;
} // namespace haylen::core

namespace haylen::debug {

// The debug drawing `audio` of the positional voices: a ring where each voice starts to fade, a fainter one where its fade ends, and the cones of a voice that sounds louder in front of it. The voices of the plane draw in the canvases of the world and those of the world of 3D in every view of 3D. The debug plugin draws it, since the audio starts before the debug drawings exist.
class AudioDrawing final {
  public:
    // Draws the voices that the mixer of the app plays, and nothing in an app without a mixer.
    void draw(const core::Engine& engine, const DebugDrawClient& target);

  private:
    static constexpr float kLineWidth = 1.5F;
    static constexpr float kEndOpacity = 0.4F;

    // The share of the way from the start of the fade to its end that the lines of a cone cover past the start.
    static constexpr float kConeReach = 0.1F;
    static constexpr std::size_t kRimPoints = 32;
    static constexpr math::Color kColor{0.42F, 0.86F, 0.62F, 1.0F};

    static void collect(void* user, const void* item);
    static void drawVoice(const DebugDrawClient& target, const audio::SpatializerClient::Emitter& emitter, float minDistance, float maxDistance);

    // The cone of an angle from one side to the other: its two sides with an arc between them on the plane, and four sides with its rim in the world.
    static void drawPlaneCone(const DebugDrawClient& target, const audio::SpatializerClient::Emitter& emitter, float angle, float length, math::Color color);
    static void drawWorldCone(const DebugDrawClient& target, const audio::SpatializerClient::Emitter& emitter, float angle, float length, math::Color color);

    // The emitters of the last drawing, whose storage the next one reuses.
    std::vector<audio::SpatializerClient::Emitter> emitters;
};

} // namespace haylen::debug
