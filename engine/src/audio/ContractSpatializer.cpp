#include "audio/ContractSpatializer.hpp"

#include "haylen/audio/MixerValues.hpp"

namespace haylen::audio {

Spatializer::Mix ContractSpatializer::spatialize(const Listener& listener, const Emitter& emitter, math::Vec3 velocity, const Spatialization& settings) {
    const SpatializerClient::SpatialMix mix = client.spatialize(MixerValues::fromListener(listener), MixerValues::fromEmitter(emitter), velocity, MixerValues::fromSpatialization(settings));
    return MixerValues::toMix(mix);
}

} // namespace haylen::audio
