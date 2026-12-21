// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c231f9ef001e66f4da202b5eaaa44b773069bc4023af8a434c4386bc08d85ea4`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/AudioPlaybackClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AudioPlayback`, whose object fills the table of the contract with the functions of the class.
class AudioPlaybackProvider {
  public:
    virtual ~AudioPlaybackProvider() = default;

    AudioPlaybackProvider(const AudioPlaybackProvider&) = delete;
    AudioPlaybackProvider& operator=(const AudioPlaybackProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AudioPlaybackClient getClient() noexcept {
        return AudioPlaybackClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AudioPlaybackProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AudioPlaybackProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual AudioPlaybackClient::Format getFormat() noexcept = 0;
    virtual void start() noexcept = 0;
    virtual void stop() noexcept = 0;
    [[nodiscard]] virtual bool isLocked() noexcept = 0;
    [[nodiscard]] virtual std::string_view getFailure() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    AudioPlaybackProvider() = default;

  private:
    static void getFormatEntry(void* self, HaylenPlatformAudioPlaybackFormat* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = AudioPlaybackClient::Format::toC(static_cast<AudioPlaybackProvider*>(self)->getFormat()); });
    }

    static void startEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<AudioPlaybackProvider*>(self)->start(); });
    }

    static void stopEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<AudioPlaybackProvider*>(self)->stop(); });
    }

    static bool isLockedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<AudioPlaybackProvider*>(self)->isLocked(); });
    }

    static HaylenString getFailureEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<AudioPlaybackProvider*>(self)->getFailure()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<AudioPlaybackProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformAudioPlaybackTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioPlaybackTable table{.getFormat = &AudioPlaybackProvider::getFormatEntry, .start = &AudioPlaybackProvider::startEntry, .stop = &AudioPlaybackProvider::stopEntry, .isLocked = &AudioPlaybackProvider::isLockedEntry, .getFailure = &AudioPlaybackProvider::getFailureEntry, .release = &AudioPlaybackProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
