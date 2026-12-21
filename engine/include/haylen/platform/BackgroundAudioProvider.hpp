// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fc3aa01c8a60b666a7bbe5626ec687a070e659e21bb2bf4347ff484b39647e10`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/BackgroundAudioClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BackgroundAudio`, whose object fills the table of the contract with the functions of the class.
class BackgroundAudioProvider {
  public:
    virtual ~BackgroundAudioProvider() = default;

    BackgroundAudioProvider(const BackgroundAudioProvider&) = delete;
    BackgroundAudioProvider& operator=(const BackgroundAudioProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BackgroundAudioClient getClient() noexcept {
        return BackgroundAudioClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool isDeclared() noexcept = 0;
    virtual void setEnabled(bool value) noexcept = 0;

  protected:
    BackgroundAudioProvider() = default;

  private:
    static bool isDeclaredEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BackgroundAudioClient::kName, "isDeclared", {}}, [&]() noexcept { return static_cast<BackgroundAudioProvider*>(self)->isDeclared(); });
    }

    static void setEnabledEntry(void* self, bool value) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BackgroundAudioClient::kName, "setEnabled", {}}, [&]() noexcept { static_cast<BackgroundAudioProvider*>(self)->setEnabled(value); });
    }

    [[nodiscard]] static const HaylenPlatformBackgroundAudioTable& getTable() noexcept {
        static constexpr HaylenPlatformBackgroundAudioTable table{.isDeclared = &BackgroundAudioProvider::isDeclaredEntry, .setEnabled = &BackgroundAudioProvider::setEnabledEntry};
        return table;
    }
};

} // namespace haylen::platform
