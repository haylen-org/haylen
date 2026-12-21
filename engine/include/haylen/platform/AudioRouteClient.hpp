// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `2a4a1cf781359b5b2e8ba17e4bc49cf980eddfe08d2b6f7cd1bb12797359ef81`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.AudioRoute`, which calls the table of its provider. The speakers of the route of the system audio output, on a platform whose audio session opens fewer channels than the route has unless an app asks for them, such as iOS, iPadOS, tvOS and visionOS. The mixer asks for the channels of its layout, or for every channel of the route when its layout follows the output, before it opens the output, and opens the output again when a change of the route leaves it with other speakers.
class AudioRouteClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.AudioRoute";
    static constexpr std::string_view kAbsent = "This platform opens the system audio output with every channel of its route, or the audio output of the platform follows the route itself.";

    AudioRouteClient() = default;
    explicit AudioRouteClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAudioRouteTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::uint32_t getChannels() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getChannels(self);
    }

    void request(std::uint32_t channels) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->request(self, channels, failure.getError());
        failure.check(code, kName, "request");
    }

  private:
    const HaylenPlatformAudioRouteTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
