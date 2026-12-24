// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `4671f047d89b333769361d19f7a32c68de3ab07cb1dcc14c3b907c364b8037eb`.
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

// The client of the interface `haylen.platform.AudioStream`, which calls the table of its provider. An audio stream of a plugin, which the app plays through `audioStream` of the handle of the plugin from a ring of samples. It lives as long as the process, so the plugin keeps it for good.
class AudioStreamClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.AudioStream";

    AudioStreamClient() = default;
    explicit AudioStreamClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAudioStreamTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->push == nullptr) {
            return "the function \"push\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t push(std::span<const std::byte> samples) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->push(self, haylen::core::ContractValues::toC(samples), &result, failure.getError());
        failure.check(code, kName, "push");
        return result;
    }

  private:
    const HaylenPlatformAudioStreamTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
