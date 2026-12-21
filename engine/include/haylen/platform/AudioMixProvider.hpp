// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `97f2cd34fd8178bc2b7c530aa2449d589c1db4f4d528737248be008fe5d90d70`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AudioMixProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AudioMixProvider*>(object.self) : nullptr;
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
