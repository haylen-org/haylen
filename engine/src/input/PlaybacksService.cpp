#include "input/PlaybacksService.hpp"

#include <format>
#include <optional>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/Recording.hpp"
#include "input/RecordingsService.hpp"

namespace haylen::input {

HaylenHandle PlaybacksService::create(HaylenHandle recording, HaylenOwner owner, const PlaybacksClient::Options& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    auto playback = std::make_shared<Playback>(recordings.require(recording));
    move(*playback, options.step);
    return entries.add(std::move(playback), lifetime);
}

void PlaybacksService::release(HaylenHandle playback) {
    entries.remove(playback, std::format("The input playback {}", playback));
}

PlaybacksClient::State PlaybacksService::getState(HaylenHandle playback) {
    const Playback& found = *require(playback);
    const std::optional<std::uint32_t> hash = found.getHash();
    return {
        .step = found.getStep(),
        .steps = found.getRecording().getStepCount(),
        .finished = found.isFinished(),
        .hashed = hash.has_value(),
        .hash = hash.value_or(0),
        .next = nullptr,
    };
}

std::uint32_t PlaybacksService::getMask(HaylenHandle playback, std::uint32_t player) {
    const Playback& found = *require(playback);
    return found.getMask(RecordingsService::toPlayer(found.getRecording(), player));
}

void PlaybacksService::advance(HaylenHandle playback) {
    require(playback)->advance();
}

void PlaybacksService::seek(HaylenHandle playback, std::uint32_t step) {
    move(*require(playback), step);
}

const std::shared_ptr<Playback>& PlaybacksService::require(HaylenHandle playback) const {
    const std::shared_ptr<Playback>* found = entries.find(playback);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The input playback {} was released or its owner ended.", playback));
    }

    return *found;
}

void PlaybacksService::move(Playback& playback, std::uint32_t step) {
    const std::uint32_t steps = playback.getRecording().getStepCount();
    if (step > steps) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The input playback has steps from 0 to {}, not {}.", steps, step));
    }

    playback.seek(step);
}

} // namespace haylen::input
