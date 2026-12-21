// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `1eef920dc14197dd7ca04e97d8ed2db4db49174854ae4a54f63e4c71b83d7ae2`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.AudioRoute`, which calls the table of its provider. The route of the system audio output: the speakers it plays, on a platform whose audio session opens fewer channels than the route has unless an app asks for them, such as iOS, iPadOS, tvOS and visionOS, and whether headphones play it, which binaural voices follow. The mixer asks for the channels of its layout, or for every channel of the route when its layout follows the output, before it opens the output, opens the output again when a change of the route leaves it with other speakers, and asks for the headphones when it starts, when the app becomes active and whenever the route changes.
class AudioRouteClient final {
  public:
    // Whether headphones play the output.
    enum class Headphones : std::uint32_t {
        Unknown,
        Connected,
        Disconnected,
    };

    static constexpr std::string_view kName = "haylen.platform.AudioRoute";
    static constexpr std::string_view kAbsent = "This platform tells nothing of the route of its output, so the output opens with every channel of its route and the mixer does not know whether headphones play it.";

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

    [[nodiscard]] std::uint32_t getChanges() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getChanges(self);
    }

    [[nodiscard]] AudioRouteClient::Headphones getHeadphones() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<AudioRouteClient::Headphones>(table->getHeadphones(self));
    }

  private:
    const HaylenPlatformAudioRouteTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AudioRouteClient::Headphones> : EnumTable<haylen::platform::AudioRouteClient::Headphones> {
    static constexpr std::array<Entry, 3> kNames{{{"unknown", Value::Unknown}, {"connected", Value::Connected}, {"disconnected", Value::Disconnected}}};
};

} // namespace haylen::core
