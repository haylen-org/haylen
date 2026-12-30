#include "2d/physics/SoundOcclusions2DService.hpp"

#include <algorithm>
#include <iterator>
#include <memory>

#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Owners.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

SoundOcclusions2DClient::Options SoundOcclusions2DService::getDefaultOptions() noexcept {
    const SoundOcclusion2D::Options defaults;
    return {.direct = defaults.direct, .reverb = defaults.reverb, .spread = defaults.spread, .smoothing = defaults.smoothing, .mask = defaults.mask, .sensors = defaults.sensors};
}

HaylenHandle SoundOcclusions2DService::add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions2DClient::Options& options) {
    const std::shared_ptr<PhysicsWorld2D> holder = worlds.require(world);
    const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
    const auto mixer = engine->findClient<audio::MixerClient>();
    if (!mixer.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The app has no audio, so no occlusion of sounds can follow its voices. Keep the plugin \"haylen.audio\" in the \"engine\" section of \"haylen.json\".");
    }

    return occlusions.add(holder, physics::WorldCalls::run([&] { return std::make_shared<SoundOcclusion2D>(*holder, mixer, readOptions(*holder, options)); }), lifetime);
}

void SoundOcclusions2DService::configure(HaylenHandle occlusion, const SoundOcclusions2DClient::Options& options) {
    SoundOcclusion2D& changed = occlusions.require(occlusion);
    physics::WorldCalls::run([&] { changed.setOptions(readOptions(changed.getWorld(), options)); });
}

void SoundOcclusions2DService::addVoice(HaylenHandle occlusion, HaylenHandle voice) {
    SoundOcclusion2D& following = occlusions.require(occlusion);
    physics::WorldCalls::run([&] { following.addVoice(voice); });
}

void SoundOcclusions2DService::removeVoice(HaylenHandle occlusion, HaylenHandle voice) {
    occlusions.require(occlusion).removeVoice(voice);
}

float SoundOcclusions2DService::getBlocked(HaylenHandle occlusion, HaylenHandle voice) {
    return occlusions.require(occlusion).getBlocked(voice);
}

void SoundOcclusions2DService::remove(HaylenHandle occlusion) {
    occlusions.remove(occlusion);
}

SoundOcclusion2D::Options SoundOcclusions2DService::readOptions(PhysicsWorld2D& world, const SoundOcclusions2DClient::Options& options) {
    SoundOcclusion2D::Options read{.direct = options.direct, .reverb = options.reverb, .spread = options.spread, .smoothing = options.smoothing, .mask = options.mask, .sensors = options.sensors};
    std::ranges::transform(options.ignore, std::back_inserter(read.ignore), [&world](HaylenHandle body) { return Body2D(&world, body); });
    return read;
}

} // namespace haylen::physics2d
