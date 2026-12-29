// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `718fe185ad6e1218e86dc246f9ce74dd188de2acd8763e87432f704b5d8792cb`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/PlaybacksClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Playbacks`, whose object fills the table of the contract with the functions of the class.
class PlaybacksProvider {
  public:
    virtual ~PlaybacksProvider() = default;

    PlaybacksProvider(const PlaybacksProvider&) = delete;
    PlaybacksProvider& operator=(const PlaybacksProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PlaybacksClient getClient() noexcept {
        return PlaybacksClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PlaybacksProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PlaybacksProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PlaybacksClient getInner() const noexcept {
        return PlaybacksClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenHandle recording, HaylenOwner owner, const PlaybacksClient::Options& options) = 0;
    virtual void release(HaylenHandle playback) = 0;
    [[nodiscard]] virtual PlaybacksClient::State getState(HaylenHandle playback) = 0;
    [[nodiscard]] virtual std::uint32_t getMask(HaylenHandle playback, std::uint32_t player) = 0;
    virtual void advance(HaylenHandle playback) = 0;
    virtual void seek(HaylenHandle playback, std::uint32_t step) = 0;

  protected:
    PlaybacksProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenHandle recording, HaylenOwner owner, const HaylenInputPlaybacksOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PlaybacksClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_INPUT_PLAYBACKS_OPTIONS_TYPE, "haylen.input.Playbacks.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<PlaybacksProvider*>(self)->getKnownChains(), PlaybacksClient::kName, "create");
            *result = static_cast<PlaybacksProvider*>(self)->create(recording, owner, PlaybacksClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle playback, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PlaybacksClient::kName, "release", {}}, [&] { static_cast<PlaybacksProvider*>(self)->release(playback); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle playback, HaylenInputPlaybacksState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PlaybacksClient::kName, "getState", {}}, [&] { *result = PlaybacksClient::State::toC(static_cast<PlaybacksProvider*>(self)->getState(playback)); });
    }

    static HaylenResult getMaskEntry(void* self, HaylenHandle playback, uint32_t player, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PlaybacksClient::kName, "getMask", {}}, [&] { *result = static_cast<PlaybacksProvider*>(self)->getMask(playback, player); });
    }

    static HaylenResult advanceEntry(void* self, HaylenHandle playback, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PlaybacksClient::kName, "advance", {}}, [&] { static_cast<PlaybacksProvider*>(self)->advance(playback); });
    }

    static HaylenResult seekEntry(void* self, HaylenHandle playback, uint32_t step, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PlaybacksClient::kName, "seek", {}}, [&] { static_cast<PlaybacksProvider*>(self)->seek(playback, step); });
    }

    [[nodiscard]] static const HaylenInputPlaybacksTable& getTable() noexcept {
        static constexpr HaylenInputPlaybacksTable table{.create = &PlaybacksProvider::createEntry, .release = &PlaybacksProvider::releaseEntry, .getState = &PlaybacksProvider::getStateEntry, .getMask = &PlaybacksProvider::getMaskEntry, .advance = &PlaybacksProvider::advanceEntry, .seek = &PlaybacksProvider::seekEntry};
        return table;
    }
};

} // namespace haylen::input
