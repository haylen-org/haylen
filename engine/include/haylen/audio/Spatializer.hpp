#pragma once

#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// Turns the place of a positional voice relative to the listener into what the mix applies to it. The mixer holds one, a `PanSpatializer` from the start, which `Mixer::setSpatializer` replaces, such as with the spatializer of a plugin. The mixer asks it on the frame thread whenever a voice moves or the settings change and once in every update, never on the audio thread.
class Spatializer {
  public:
    // What the mix applies to a voice on top of its own volume, pan and pitch: a gain from 0, a pan from -1 on the left to 1 on the right, which the mix adds to the pan of the voice and applies as a stereo balance on a stereo output, the ratio of its pitch, the gain of its highs above 5000 hertz from 0 to 1, which a high shelf of the voice applies, so a voice behind its source or far away sounds muffled, the azimuth in radians, 0 ahead and growing to the right, with the spread from 0 to 1 that a surround output places the voice at, from a point between two speakers to every speaker alike, and the elevation in radians, 0 level with the ears and growing upward, with the distance in meters, which a binaural voice on headphones plays from, and the share of its sound, from 0 to 1, that the ear away from a voice right at its side still hears, which the mixer raises to `Mixer::kFarEarGain` unless speakers play the mix.
    struct Mix {
        float gain = 1.0F;
        float pan = 0.0F;
        float pitch = 1.0F;
        float highGain = 1.0F;
        float azimuth = 0.0F;
        float spread = 0.0F;
        float elevation = 0.0F;
        float distance = 0.0F;
        float farEarGain = 0.0F;

        // Returns how far the balance leans, from -1 to 1, with what the far ear hears left in.
        [[nodiscard]] float getBalance() const noexcept;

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
