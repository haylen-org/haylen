// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `4ad7d81a4fcdf0e8ac9ba37f51c13df69ed33b3ff7d8a53dbe4cfb1e2744d8be`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/audio/PlaybackClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Playback`, whose object fills the table of the contract with the functions of the class.
class PlaybackProvider {
  public:
    virtual ~PlaybackProvider() = default;

    PlaybackProvider(const PlaybackProvider&) = delete;
    PlaybackProvider& operator=(const PlaybackProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PlaybackClient getClient() noexcept {
        return PlaybackClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PlaybackProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PlaybackProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PlaybackClient::Format getFormat() noexcept = 0;
    virtual void start() noexcept = 0;
    virtual void stop() noexcept = 0;
    [[nodiscard]] virtual bool isLocked() noexcept {
        return false;
    }
    [[nodiscard]] virtual std::string_view getFailure() noexcept {
        return {};
    }
    [[nodiscard]] virtual bool isInterrupted() noexcept {
        return false;
    }
    [[nodiscard]] virtual bool canRest() noexcept {
        return false;
    }
    virtual void release() noexcept = 0;

  protected:
    PlaybackProvider() = default;

  private:
    static void getFormatEntry(void* self, HaylenAudioPlaybackFormat* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = PlaybackClient::Format::toC(static_cast<PlaybackProvider*>(self)->getFormat()); });
    }

    static void startEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<PlaybackProvider*>(self)->start(); });
    }

    static void stopEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<PlaybackProvider*>(self)->stop(); });
    }

    static bool isLockedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<PlaybackProvider*>(self)->isLocked(); });
    }

    static HaylenString getFailureEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<PlaybackProvider*>(self)->getFailure()); });
    }

    static bool isInterruptedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<PlaybackProvider*>(self)->isInterrupted(); });
    }

    static bool canRestEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<PlaybackProvider*>(self)->canRest(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<PlaybackProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAudioPlaybackTable& getTable() noexcept {
        static constexpr HaylenAudioPlaybackTable table{.getFormat = &PlaybackProvider::getFormatEntry, .start = &PlaybackProvider::startEntry, .stop = &PlaybackProvider::stopEntry, .isLocked = &PlaybackProvider::isLockedEntry, .getFailure = &PlaybackProvider::getFailureEntry, .isInterrupted = &PlaybackProvider::isInterruptedEntry, .canRest = &PlaybackProvider::canRestEntry, .release = &PlaybackProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
