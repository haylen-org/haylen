// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `be52fc032070c45b0d768e454bdcfb595b3441c437549dab0a64364329736b18`.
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
