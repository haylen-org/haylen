// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b752561786445a6a4dd8c7965fb18dc523c56f8afc5758536dbdbb79ca7d3194`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/AudioStreamClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.AudioStream`, whose object fills the table of the contract with the functions of the class.
class AudioStreamProvider {
  public:
    virtual ~AudioStreamProvider() = default;

    AudioStreamProvider(const AudioStreamProvider&) = delete;
    AudioStreamProvider& operator=(const AudioStreamProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AudioStreamClient getClient() noexcept {
        return AudioStreamClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AudioStreamProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AudioStreamProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t push(std::span<const std::byte> samples) = 0;

  protected:
    AudioStreamProvider() = default;

  private:
    static HaylenResult pushEntry(void* self, HaylenBytes samples, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<AudioStreamProvider*>(self)->push(haylen::core::ContractValues::fromC(samples)); });
    }

    [[nodiscard]] static const HaylenPlatformAudioStreamTable& getTable() noexcept {
        static constexpr HaylenPlatformAudioStreamTable table{.push = &AudioStreamProvider::pushEntry};
        return table;
    }
};

} // namespace haylen::platform
