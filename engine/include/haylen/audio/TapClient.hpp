// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `d789a8a8be529b08ef7a44dbf0f9f55d780101169d4357049c8c31ac697a7dbc`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Tap`, which calls the table of its provider. A tap on the master bus of the mixer, which hears each block of the mix as it leaves for the output, at the sample rate and in the channels of the mixer, such as to record the sound of the app or to send it to a plugin. The mix never waits for a tap and drops what does not fit.
class TapClient final {
  public:
    static constexpr std::string_view kName = "haylen.audio.Tap";

    TapClient() = default;
    explicit TapClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioTapTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint64_t read(varn_dataview* target) const noexcept {
        return table->read(self, target);
    }

    [[nodiscard]] std::uint64_t getDroppedFrames() const noexcept {
        return table->getDroppedFrames(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenAudioTapTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
