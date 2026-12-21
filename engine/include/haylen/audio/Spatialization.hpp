#pragma once

#include <cstdint>

#include "haylen/audio/Emitter.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// How the positional voices of one space fade, pan and shift in pitch with their place relative to the listener, in the units of that space. The fade models are those of OpenAL between the minimum and the maximum distance: linear reaches silence at the maximum distance with a rolloff of 1, inverse and exponential keep fading more slowly and stop at the maximum distance. A voice reaches its full pan at the pan distance, the air absorbs its highs above 5000 hertz by the decibels of `airAbsorption` for every unit of distance past the minimum distance up to the maximum distance, and a Doppler factor above 0 shifts the pitch of voices that move toward or away from the listener, with the speed of sound in units per second. The values of a new settings are the defaults of the plane, and `getDefault` gives those of each space.
struct Spatialization {
    enum class Model : std::uint8_t {
        Linear,
        Inverse,
        Exponential,
    };

    Model model = Model::Linear;
    float minDistance = 100.0F;
    float maxDistance = 1500.0F;
    float rolloff = 1.0F;
    float panDistance = 1500.0F;
    float doppler = 0.0F;
    float speedOfSound = 3430.0F;
    float airAbsorption = 0.0F;

    static constexpr float kMinDopplerPitch = 0.25F;
    static constexpr float kMaxDopplerPitch = 4.0F;

    // Returns the defaults of the space. The plane fades linearly from 100 to 1500 units of the world, pans over 1500 units, keeps the air absorption and the Doppler effect off, with the speed of sound of 343 meters per second at 10 units per meter. The world fades by the inverse of the distance from 1 meter to 500 meters, pans fully from 1 meter away, lets the air absorb 0.05 decibels of the highs in every meter and shifts the pitch with the Doppler effect, with the speed of sound of 343 meters per second.
    [[nodiscard]] static Spatialization getDefault(Emitter::Space space) noexcept;

    // Return the gain and the gain of the highs of a voice at the distance from the listener.
    [[nodiscard]] float getGain(float distance) const noexcept;
    [[nodiscard]] float getHighGain(float distance) const noexcept;

    // Returns the pitch ratio of a voice at the offset from the listener, which stays within two octaves up or down.
    [[nodiscard]] float getDopplerPitch(math::Vec3 offset, math::Vec3 listenerVelocity, math::Vec3 voiceVelocity) const noexcept;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<audio::Spatialization::Model> : EnumTable<audio::Spatialization::Model> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"inverse", Value::Inverse}, {"exponential", Value::Exponential}}};
};

} // namespace haylen::core
