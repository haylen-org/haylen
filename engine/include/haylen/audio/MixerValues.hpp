#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::audio {

// Converts the values of the mixer between its C++ form and the form of the contract, where a bus is the handle of its index plus one, so the handle 0 names no bus.
class MixerValues final {
  public:
    [[nodiscard]] static Emitter toEmitter(const SpatializerClient::Emitter& value) noexcept;
    [[nodiscard]] static SpatializerClient::Emitter fromEmitter(const Emitter& value) noexcept;
    [[nodiscard]] static Listener toListener(const SpatializerClient::Listener& value) noexcept;
    [[nodiscard]] static SpatializerClient::Listener fromListener(const Listener& value) noexcept;
    [[nodiscard]] static Spatialization toSpatialization(const SpatializerClient::Spatialization& value) noexcept;
    [[nodiscard]] static SpatializerClient::Spatialization fromSpatialization(const Spatialization& value) noexcept;
    [[nodiscard]] static Spatializer::Mix toMix(const SpatializerClient::SpatialMix& value) noexcept;
    [[nodiscard]] static SpatializerClient::SpatialMix fromMix(const Spatializer::Mix& value) noexcept;
    [[nodiscard]] static Mixer::Limit toLimit(const MixerClient::Limit& value) noexcept;
    [[nodiscard]] static MixerClient::Limit fromLimit(const Mixer::Limit& value) noexcept;

    // The options of a play through the bus with the defaults of `Mixer::PlayOptions`, which a part of the engine changes before it plays through a client of the mixer, whose bus it found by its name.
    [[nodiscard]] static MixerClient::PlayOptions makePlayOptions(HaylenHandle bus) noexcept;

    // The options of a music track through the bus with the defaults of `Mixer::MusicOptions`.
    [[nodiscard]] static MixerClient::MusicOptions makeMusicOptions(HaylenHandle bus) noexcept;

    // Returns the bus of a mixer that the name names, or nothing when the mixer has no such bus, so a part of the engine refuses it with a sentence of its own.
    [[nodiscard]] static std::optional<HaylenHandle> findBus(const MixerClient& mixer, std::string_view name);

    [[nodiscard]] static Mixer::Zone toZone(const MixerClient::Zone& value);
    [[nodiscard]] static MixerClient::Zone fromZone(const Mixer::Zone& value) noexcept;

    // Throws `core::ContractError` with `stale` for the handle 0, which names no bus.
    [[nodiscard]] static Mixer::BusId toBus(HaylenHandle bus);
    [[nodiscard]] static HaylenHandle fromBus(Mixer::BusId bus) noexcept;

  private:
    [[nodiscard]] static Emitter::Cone toCone(const SpatializerClient::Cone& value) noexcept;
    [[nodiscard]] static SpatializerClient::Cone fromCone(const Emitter::Cone& value) noexcept;
};

} // namespace haylen::audio
