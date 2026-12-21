#pragma once

#include "haylen/audio/Spatializer.hpp"
#include "haylen/audio/SpatializerClient.hpp"

namespace haylen::audio {

// A spatializer that a plugin gives the mixer through `haylen.audio.Mixer.setSpatializer`, which places every positional voice through the contract until its owner ends.
class ContractSpatializer final : public Spatializer {
  public:
    explicit ContractSpatializer(SpatializerClient spatializer) noexcept : client(spatializer) {}

    [[nodiscard]] Mix spatialize(const Listener& listener, const Emitter& emitter, math::Vec3 velocity, const Spatialization& settings) override;

  private:
    SpatializerClient client;
};

} // namespace haylen::audio
