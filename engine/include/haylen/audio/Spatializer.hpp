#pragma once

#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// Turns the place of a positional voice relative to the listener into what the mix applies to it. The mixer holds one, a `PanSpatializer` from the start, which `Mixer::setSpatializer` replaces, such as with the spatializer of a plugin. The mixer asks it on the frame thread whenever a voice moves or the settings change and once in every update, never on the audio thread.
class Spatializer {
  public:
    // What the mix applies to a voice on top of its own volume, pan and pitch: a gain from 0, a pan from -1 on the left to 1 on the right, which the mix adds to the pan of the voice and applies as a stereo balance, and the ratio of its pitch.
    struct Mix {
        float gain = 1.0F;
        float pan = 0.0F;
        float pitch = 1.0F;

        // Return the gain that each ear hears, since the balance lowers only the side away from the pan.
        [[nodiscard]] float getLeftGain() const noexcept;
        [[nodiscard]] float getRightGain() const noexcept;
    };

    Spatializer() = default;
    virtual ~Spatializer() = default;

    Spatializer(const Spatializer&) = delete;
    Spatializer& operator=(const Spatializer&) = delete;

    // Returns how the listener hears the emitter with the settings of its space. The velocity is the one that the emitter gives, or the one that the mixer measured.
    [[nodiscard]] virtual Mix spatialize(const Listener& listener, const Emitter& emitter, math::Vec3 velocity, const Spatialization& settings) = 0;
};

} // namespace haylen::audio
