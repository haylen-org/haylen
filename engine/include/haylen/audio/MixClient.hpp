// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `624a7f65aa936a10ccbc98864e27edc650459181ee2b340014e083a88915d328`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Mix`, which calls the table of its provider. The mix of the engine, which a playback of the audio output reads between its start and its stop from the one thread it plays on, such as the audio thread of the system or the run loop of a platform without threads. The engine keeps it until the playback that reads it is released.
class MixClient final {
  public:
    static constexpr std::string_view kName = "haylen.audio.Mix";

    MixClient() = default;
    explicit MixClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioMixTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::span<const std::byte> render(std::uint32_t frames) const noexcept {
        return haylen::core::ContractValues::fromC(table->render(self, frames));
    }

  private:
    const HaylenAudioMixTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
