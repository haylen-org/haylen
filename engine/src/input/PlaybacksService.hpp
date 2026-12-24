#pragma once

#include <cstdint>
#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/input/Playback.hpp"
#include "haylen/input/PlaybacksClient.hpp"
#include "haylen/input/PlaybacksProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {

class RecordingsService;

// The provider of `haylen.input.Playbacks`, which keeps the playbacks that plugins make of their recordings by their handles, until they are released or their owners end.
class PlaybacksService final : public PlaybacksProvider {
  public:
    explicit PlaybacksService(const RecordingsService& source) noexcept : recordings(source) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every playback once the plugin stops.
    void stop() {
        entries.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle recording, HaylenOwner owner, const PlaybacksClient::Options& options) override;
    void release(HaylenHandle playback) override;
    [[nodiscard]] PlaybacksClient::State getState(HaylenHandle playback) override;
    [[nodiscard]] std::uint32_t getMask(HaylenHandle playback, std::uint32_t player) override;
    void advance(HaylenHandle playback) override;
    void seek(HaylenHandle playback, std::uint32_t step) override;

    // Returns the playback of the handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released.
    [[nodiscard]] const std::shared_ptr<Playback>& require(HaylenHandle playback) const;

  private:
    // Moves a playback to a step of its recording. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a step past its end.
    static void move(Playback& playback, std::uint32_t step);

    const RecordingsService& recordings;
    core::Engine* engine = nullptr;
    core::OwnedEntries<std::shared_ptr<Playback>> entries{[](const std::shared_ptr<Playback>&) {}};
};

} // namespace haylen::input
