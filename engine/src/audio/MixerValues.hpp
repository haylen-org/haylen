#pragma once

#include <cstdint>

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

    // Throws `core::ContractError` with `stale` for the handle 0, which names no bus.
    [[nodiscard]] static Mixer::Zone toZone(const MixerClient::Zone& value);
    [[nodiscard]] static Mixer::BusId toBus(HaylenHandle bus);
    [[nodiscard]] static HaylenHandle fromBus(Mixer::BusId bus) noexcept;

  private:
    [[nodiscard]] static Emitter::Cone toCone(const SpatializerClient::Cone& value) noexcept;
    [[nodiscard]] static SpatializerClient::Cone fromCone(const Emitter::Cone& value) noexcept;
};

} // namespace haylen::audio
