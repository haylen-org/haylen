// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `00d20af4ec47e6b4bf84d9519c538ef7ddff79f052c81758dc917520b097eb20`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/AudioMixClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AudioMix`, whose object fills the table of the contract with the functions of the class.
class AudioMixProvider {
  public:
    virtual ~AudioMixProvider() = default;

    AudioMixProvider(const AudioMixProvider&) = delete;
    AudioMixProvider& operator=(const AudioMixProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AudioMixClient getClient() noexcept {
        return AudioMixClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::span<const std::byte> render(std::uint32_t frames) noexcept = 0;

  protected:
    AudioMixProvider() = default;

  private:
    static HaylenBytes renderEntry(void* self, uint32_t frames) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<AudioMixProvider*>(self)->render(frames)); });
    }

    [[nodiscard]] static const HaylenPlatformAudioMixTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioMixTable table{.render = &AudioMixProvider::renderEntry};
        return table;
    }
};

} // namespace haylen::platform
