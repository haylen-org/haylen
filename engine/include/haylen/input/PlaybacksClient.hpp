// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `a84bcbaf104253f18ac83421e41a99558963573202adc753f70b5c6fd5d9efa7`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::input {

// The client of the service `haylen.input.Playbacks`, which calls the table of its provider. The playbacks of the recordings of `haylen.input.Recordings`, which hand the steps of a run back one at a time in place of the devices, for replays and automated playtests. The function `play` of `haylen.input.ActionMaps` plays one into an action map, so its actions press again as they did.
class PlaybacksClient final {
  public:
    // How a playback starts.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_PLAYBACKS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Playbacks.Options";

        std::uint32_t step{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputPlaybacksOptions toC(const Options& value) noexcept {
            HaylenInputPlaybacksOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.step = value.step;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenInputPlaybacksOptions& value) noexcept {
            Options result;
            result.step = value.step;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a playback stands.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_PLAYBACKS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.Playbacks.State";

        std::uint32_t step{};
        std::uint32_t steps{};
        bool finished{};
        bool hashed{};
        std::uint32_t hash{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputPlaybacksState toC(const State& value) noexcept {
            HaylenInputPlaybacksState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.step = value.step;
            result.steps = value.steps;
            result.finished = value.finished;
            result.hashed = value.hashed;
            result.hash = value.hash;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenInputPlaybacksState& value) noexcept {
            State result;
            result.step = value.step;
            result.steps = value.steps;
            result.finished = value.finished;
            result.hashed = value.hashed;
            result.hash = value.hash;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.Playbacks";

    PlaybacksClient() = default;
    explicit PlaybacksClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputPlaybacksTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenHandle recording, HaylenOwner owner, const PlaybacksClient::Options& options) const {
        const HaylenInputPlaybacksOptions optionsValue = PlaybacksClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, recording, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle playback) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, playback, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] PlaybacksClient::State getState(HaylenHandle playback) const {
        HaylenInputPlaybacksState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, playback, &result, failure.getError());
        failure.check(code, kName, "getState");
        return PlaybacksClient::State::fromC(result);
    }

    [[nodiscard]] std::uint32_t getMask(HaylenHandle playback, std::uint32_t player) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMask(self, playback, player, &result, failure.getError());
        failure.check(code, kName, "getMask");
        return result;
    }

    void advance(HaylenHandle playback) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->advance(self, playback, failure.getError());
        failure.check(code, kName, "advance");
    }

    void seek(HaylenHandle playback, std::uint32_t step) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->seek(self, playback, step, failure.getError());
        failure.check(code, kName, "seek");
    }

  private:
    const HaylenInputPlaybacksTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
