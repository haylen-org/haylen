#pragma once

#include <optional>

#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// The place that a positional voice sounds from, with the velocity that the Doppler effect reads and the cone of a source that sounds louder in front of it, such as a speaker or a horn. An emitter lives in one space, which picks its settings in the mixer and how it pans: on the plane of a 2D scene it measures in the units of the world at `z` 0 and pans by its offset to the side of the listener, and in the world of a 3D scene it measures in meters and pans by its direction from the listener.
struct Emitter {
    using Space = SpatializerClient::Space;

    // The angles of the cone around the direction of the emitter, in radians from one side of the cone to the other. A listener inside the inner cone hears the full volume, one outside the outer cone hears the outer gain, with its highs above 5000 hertz at the outer high gain on top, and one between them hears a blend, so a source sounds muffled from behind as well as quieter. Two full turns, the default, sound the same in every direction.
    struct Cone {
        float innerAngle = math::Math::kTau;
        float outerAngle = math::Math::kTau;
        float outerGain = 0.0F;
        float outerHighGain = 1.0F;

        // Return the gain and the gain of the highs of a listener at the angle in radians from the direction of the emitter.
        [[nodiscard]] float getGain(float angle) const noexcept;
        [[nodiscard]] float getHighGain(float angle) const noexcept;

      private:
        // Returns how far the angle lies from the inner cone toward the outer one, from 0 inside the inner cone to 1 outside the outer cone.
        [[nodiscard]] float getOuterShare(float angle) const noexcept;
    };

    // How the voice fades with its distance from the listener in place of the settings of its space, with the meaning that `Spatialization` gives each value.
    struct Falloff {
        SpatializerClient::DistanceModel model = SpatializerClient::DistanceModel::Inverse;
        float minDistance = 1.0F;
        float maxDistance = 500.0F;
        float rolloff = 1.0F;
    };

    Space space = Space::World;
    math::Vec3 position{};

    // The velocity in units of the space per second, or none for the velocity that the mixer measures from the movement of the emitter between its updates.
    std::optional<math::Vec3> velocity{};

    // The direction that the cone faces.
    math::Vec3 direction = math::Vec3::forward();
    Cone cone{};

    // The fade of this voice alone, or none for the settings of its space.
    std::optional<Falloff> falloff{};

    // Returns an emitter on the plane of a 2D scene at the position.
    [[nodiscard]] static Emitter onPlane(math::Vec2 position) noexcept;
};

} // namespace haylen::audio
