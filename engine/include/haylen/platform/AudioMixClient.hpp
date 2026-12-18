// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `790d12756214b1aa16850bbcc4183a23c7a433178afc6b154e59b71dd41c8f7c`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.AudioMix`, which calls the table of its provider. The mix of the engine, which a playback of the audio output reads between its start and its stop from the one thread it plays on, such as the audio thread of the system or the run loop of a platform without threads. The engine keeps it until the playback that reads it is released.
class AudioMixClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.AudioMix";

    AudioMixClient() = default;
    explicit AudioMixClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAudioMixTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::span<const std::byte> render(std::uint32_t frames) const noexcept {
        return core::ContractValues::fromC(table->render(self, frames));
    }

  private:
    const HaylenPlatformAudioMixTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
