// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `b69cf1790e2e14f4259f69cd74e4789cab20f07ef3148ca3e5fff3f37e473142`.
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

// The client of the interface `haylen.audio.Sink`, which calls the table of its provider. Where a recording of the audio input writes its samples, which the engine keeps until the recording that writes into it is released.
class SinkClient final {
  public:
    static constexpr std::string_view kName = "haylen.audio.Sink";

    SinkClient() = default;
    explicit SinkClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioSinkTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->write == nullptr) {
            return "the function \"write\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t write(std::span<const std::byte> samples) const noexcept {
        return table->write(self, haylen::core::ContractValues::toC(samples));
    }

  private:
    const HaylenAudioSinkTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
