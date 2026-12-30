// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `dff6605c1dac3951ddb91f1bcd403c6a178e6cba12b2ee63c7c452c42c9a3c3f`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Spatializer`, which calls the table of its provider. Turns the place of a positional voice relative to the listener into what the mix applies to it, such as the spatializer of a plugin that models a room, which the mixer asks on the frame thread whenever a voice moves or a setting changes and once in every update.
class SpatializerClient final {
  public:
    // The space that a positional voice lives in, which picks its settings in the mixer and how it pans.
    enum class Space : std::uint32_t {
        Plane,
        World,
    };

    // How a positional voice fades between the minimum and the maximum distance of its space.
    enum class DistanceModel : std::uint32_t {
        Linear,
        Inverse,
        Exponential,
    };

    // The cone of a source that sounds louder in front of it, with its angles in radians from one side of the cone to the other.
    struct Cone {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SPATIALIZER_CONE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Spatializer.Cone";

        float innerAngle{};
        float outerAngle{};
        float outerGain{};
        float outerHighGain{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSpatializerCone toC(const Cone& value) noexcept {
            HaylenAudioSpatializerCone result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.innerAngle = value.innerAngle;
            result.outerAngle = value.outerAngle;
            result.outerGain = value.outerGain;
            result.outerHighGain = value.outerHighGain;
            return result;
        }
        [[nodiscard]] static Cone fromC(const HaylenAudioSpatializerCone& value) noexcept {
            Cone result;
            result.innerAngle = value.innerAngle;
            result.outerAngle = value.outerAngle;
            result.outerGain = value.outerGain;
            result.outerHighGain = value.outerHighGain;
            result.next = value.header.next;
            return result;
        }
    };

    // How one voice fades with its distance from the listener in place of the settings of its space.
    struct Falloff {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SPATIALIZER_FALLOFF_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Spatializer.Falloff";

        SpatializerClient::DistanceModel model{};
        float minDistance{};
        float maxDistance{};
        float rolloff{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSpatializerFalloff toC(const Falloff& value) noexcept {
            HaylenAudioSpatializerFalloff result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.model = static_cast<std::uint32_t>(value.model);
            result.minDistance = value.minDistance;
            result.maxDistance = value.maxDistance;
            result.rolloff = value.rolloff;
            return result;
        }
        [[nodiscard]] static Falloff fromC(const HaylenAudioSpatializerFalloff& value) noexcept {
            Falloff result;
            result.model = static_cast<SpatializerClient::DistanceModel>(value.model);
            result.minDistance = value.minDistance;
            result.maxDistance = value.maxDistance;
            result.rolloff = value.rolloff;
            result.next = value.header.next;
            return result;
        }
    };

    // The place that a positional voice sounds from.
    struct Emitter {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SPATIALIZER_EMITTER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Spatializer.Emitter";

        SpatializerClient::Space space{};
        haylen::math::Vec3 position{};
        bool measuresVelocity{};
        haylen::math::Vec3 velocity{};
        haylen::math::Vec3 direction{};
        SpatializerClient::Cone cone{};
        bool ownFalloff{};
        SpatializerClient::Falloff falloff{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSpatializerEmitter toC(const Emitter& value) noexcept {
            HaylenAudioSpatializerEmitter result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.space = static_cast<std::uint32_t>(value.space);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.measuresVelocity = value.measuresVelocity;
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            result.direction = haylen::core::ContractValues::toC(value.direction);
            result.cone = SpatializerClient::Cone::toC(value.cone);
            result.ownFalloff = value.ownFalloff;
            result.falloff = SpatializerClient::Falloff::toC(value.falloff);
            return result;
        }
        [[nodiscard]] static Emitter fromC(const HaylenAudioSpatializerEmitter& value) noexcept {
            Emitter result;
            result.space = static_cast<SpatializerClient::Space>(value.space);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.measuresVelocity = value.measuresVelocity;
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.direction = haylen::core::ContractValues::fromC(value.direction);
            result.cone = SpatializerClient::Cone::fromC(value.cone);
            result.ownFalloff = value.ownFalloff;
            result.falloff = SpatializerClient::Falloff::fromC(value.falloff);
            result.next = value.header.next;
            return result;
        }
    };

    // The point of the world that hears positional voices, in the units of the world.
    struct Listener {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SPATIALIZER_LISTENER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Spatializer.Listener";

        haylen::math::Vec3 position{};
        haylen::math::Vec3 forward{};
        haylen::math::Vec3 up{};
        haylen::math::Vec3 velocity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSpatializerListener toC(const Listener& value) noexcept {
            HaylenAudioSpatializerListener result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            result.up = haylen::core::ContractValues::toC(value.up);
            result.velocity = haylen::core::ContractValues::toC(value.velocity);
            return result;
        }
        [[nodiscard]] static Listener fromC(const HaylenAudioSpatializerListener& value) noexcept {
            Listener result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.velocity = haylen::core::ContractValues::fromC(value.velocity);
            result.next = value.header.next;
            return result;
        }
    };

    // How the positional voices of one space fade, pan and shift in pitch with their place relative to the listener, in the units of that space.
    struct Spatialization {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SPATIALIZER_SPATIALIZATION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Spatializer.Spatialization";

        SpatializerClient::DistanceModel model{};
        float minDistance{};
        float maxDistance{};
        float rolloff{};
        float panDistance{};
        float doppler{};
        float speedOfSound{};
        float airAbsorption{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSpatializerSpatialization toC(const Spatialization& value) noexcept {
            HaylenAudioSpatializerSpatialization result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.model = static_cast<std::uint32_t>(value.model);
            result.minDistance = value.minDistance;
            result.maxDistance = value.maxDistance;
            result.rolloff = value.rolloff;
            result.panDistance = value.panDistance;
            result.doppler = value.doppler;
            result.speedOfSound = value.speedOfSound;
            result.airAbsorption = value.airAbsorption;
            return result;
        }
        [[nodiscard]] static Spatialization fromC(const HaylenAudioSpatializerSpatialization& value) noexcept {
            Spatialization result;
            result.model = static_cast<SpatializerClient::DistanceModel>(value.model);
            result.minDistance = value.minDistance;
            result.maxDistance = value.maxDistance;
            result.rolloff = value.rolloff;
            result.panDistance = value.panDistance;
            result.doppler = value.doppler;
            result.speedOfSound = value.speedOfSound;
            result.airAbsorption = value.airAbsorption;
            result.next = value.header.next;
            return result;
        }
    };

    // What the mix applies to a positional voice on top of its own volume, pan and pitch.
    struct SpatialMix {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SPATIALIZER_SPATIAL_MIX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Spatializer.SpatialMix";

        float gain{};
        float pan{};
        float pitch{};
        float highGain{};
        float azimuth{};
        float spread{};
        float elevation{};
        float distance{};
        float farEarGain{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSpatializerSpatialMix toC(const SpatialMix& value) noexcept {
            HaylenAudioSpatializerSpatialMix result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.gain = value.gain;
            result.pan = value.pan;
            result.pitch = value.pitch;
            result.highGain = value.highGain;
            result.azimuth = value.azimuth;
            result.spread = value.spread;
            result.elevation = value.elevation;
            result.distance = value.distance;
            result.farEarGain = value.farEarGain;
            return result;
        }
        [[nodiscard]] static SpatialMix fromC(const HaylenAudioSpatializerSpatialMix& value) noexcept {
            SpatialMix result;
            result.gain = value.gain;
            result.pan = value.pan;
            result.pitch = value.pitch;
            result.highGain = value.highGain;
            result.azimuth = value.azimuth;
            result.spread = value.spread;
            result.elevation = value.elevation;
            result.distance = value.distance;
            result.farEarGain = value.farEarGain;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Spatializer";

    SpatializerClient() = default;
    explicit SpatializerClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioSpatializerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->spatialize == nullptr) {
            return "the function \"spatialize\"";
        }
        return {};
    }

    [[nodiscard]] SpatializerClient::SpatialMix spatialize(const SpatializerClient::Listener& listener, const SpatializerClient::Emitter& emitter, haylen::math::Vec3 velocity, const SpatializerClient::Spatialization& settings) const {
        const HaylenAudioSpatializerListener listenerValue = SpatializerClient::Listener::toC(listener);
        const HaylenAudioSpatializerEmitter emitterValue = SpatializerClient::Emitter::toC(emitter);
        const HaylenAudioSpatializerSpatialization settingsValue = SpatializerClient::Spatialization::toC(settings);
        HaylenAudioSpatializerSpatialMix result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->spatialize(self, &listenerValue, &emitterValue, haylen::core::ContractValues::toC(velocity), &settingsValue, &result, failure.getError());
        failure.check(code, kName, "spatialize");
        return SpatializerClient::SpatialMix::fromC(result);
    }

  private:
    const HaylenAudioSpatializerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::SpatializerClient::Space> : EnumTable<haylen::audio::SpatializerClient::Space> {
    static constexpr std::array<Entry, 2> kNames{{{"plane", Value::Plane}, {"world", Value::World}}};
};

template <> struct EnumNames<haylen::audio::SpatializerClient::DistanceModel> : EnumTable<haylen::audio::SpatializerClient::DistanceModel> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"inverse", Value::Inverse}, {"exponential", Value::Exponential}}};
};

} // namespace haylen::core
