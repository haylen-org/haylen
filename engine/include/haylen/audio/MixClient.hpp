// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `6da26a22f8d773585fa7c0bef94078c3be0f36bcc6561965b997a08aed60c4e2`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        return {};
    }

    [[nodiscard]] std::span<const std::byte> render(std::uint32_t frames) const noexcept {
        return haylen::core::ContractValues::fromC(table->render(self, frames));
    }

  private:
    const HaylenAudioMixTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
