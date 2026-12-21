#pragma once

#include "haylen/audio/Spatializer.hpp"

namespace haylen::audio {

// The spatializer that the mixer starts with. It fades a voice with its distance by the model of the settings, turns it down and muffles it outside its cone, muffles it with the air absorption of its distance, pans it as a stereo balance and shifts its pitch by the Doppler effect. An emitter on the plane pans by its offset along the right of the listener over the pan distance. An emitter in the world pans by its direction, its offset along the right of the listener over its distance, and moves toward the center within the pan distance, so a voice that passes through the head of the listener sweeps across instead of jumping from one ear to the other. On a surround output an emitter on the plane stands between the front speakers by its pan, and an emitter in the world stands at its direction around the listener and spreads over every speaker as it comes within the pan distance or rises above or below the listener. On headphones a binaural voice plays from the azimuth, the elevation and the distance of its emitter in the world, and from the front pair of speakers by its pan on the plane.
class PanSpatializer final : public Spatializer {
  public:
    [[nodiscard]] Mix spatialize(const Listener& listener, const Emitter& emitter, math::Vec3 velocity, const Spatialization& settings) override;

  private:
    // The speed of sound in air in meters per second, which turns the speed of sound of the plane into its units for each meter.
    static constexpr float kSpeedOfSound = 343.0F;

    [[nodiscard]] static float getPan(const Emitter& emitter, math::Vec3 offset, math::Vec3 right, const Spatialization& settings) noexcept;
    [[nodiscard]] static float getConeAngle(const Emitter& emitter, math::Vec3 offset);
    static void place(Mix& mix, const Listener& listener, const Emitter& emitter, math::Vec3 offset, math::Vec3 right, const Spatialization& settings);
};

} // namespace haylen::audio
