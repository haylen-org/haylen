#include "3d/physics/SoundOcclusions3DService.hpp"

#include <algorithm>
#include <iterator>
#include <memory>

#include "3d/physics/Worlds3DService.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics3d {

SoundOcclusions3DClient::Options SoundOcclusions3DService::getDefaultOptions() noexcept {
    const SoundOcclusion3D::Options defaults;
    return {.direct = defaults.direct, .reverb = defaults.reverb, .spread = defaults.spread, .smoothing = defaults.smoothing, .mask = defaults.mask, .sensors = defaults.sensors};
}

HaylenHandle SoundOcclusions3DService::add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions3DClient::Options& options) {
    const std::shared_ptr<PhysicsWorld3D> holder = worlds.require(world);
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const auto mixer = engine->findClient<audio::MixerClient>();
    if (!mixer.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The app has no audio, so no occlusion of sounds can follow its voices. Keep the plugin \"haylen.audio\" in the \"engine\" section of \"haylen.json\".");
    }

    return occlusions.add(holder, physics::WorldCalls::run([&] { return std::make_shared<SoundOcclusion3D>(*holder, mixer, readOptions(*holder, options)); }), lifetime);
}

void SoundOcclusions3DService::configure(HaylenHandle occlusion, const SoundOcclusions3DClient::Options& options) {
    SoundOcclusion3D& changed = occlusions.require(occlusion);
    physics::WorldCalls::run([&] { changed.setOptions(readOptions(changed.getWorld(), options)); });
}

void SoundOcclusions3DService::addVoice(HaylenHandle occlusion, HaylenHandle voice) {
    SoundOcclusion3D& following = occlusions.require(occlusion);
    physics::WorldCalls::run([&] { following.addVoice(voice); });
}

void SoundOcclusions3DService::removeVoice(HaylenHandle occlusion, HaylenHandle voice) {
    occlusions.require(occlusion).removeVoice(voice);
}

float SoundOcclusions3DService::getBlocked(HaylenHandle occlusion, HaylenHandle voice) {
    return occlusions.require(occlusion).getBlocked(voice);
}

void SoundOcclusions3DService::remove(HaylenHandle occlusion) {
    occlusions.remove(occlusion);
}

SoundOcclusion3D::Options SoundOcclusions3DService::readOptions(PhysicsWorld3D& world, const SoundOcclusions3DClient::Options& options) {
    SoundOcclusion3D::Options read{.direct = options.direct, .reverb = options.reverb, .spread = options.spread, .smoothing = options.smoothing, .mask = options.mask, .sensors = options.sensors};
    std::ranges::transform(options.ignore, std::back_inserter(read.ignore), [&world](HaylenHandle body) { return Body3D(&world, world.getKey(), body); });
    return read;
}

} // namespace haylen::physics3d
