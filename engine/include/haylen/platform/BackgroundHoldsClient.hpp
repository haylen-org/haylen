// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `523aa13fc0efbb92372c3e17f07b16ec29f006e14282a5c7ad3d33cec2e4aefc`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.BackgroundHolds`, which calls the table of its provider. The time that a platform which suspends apps in the background gives an app to finish what it started, such as the writes of the storage when the app goes to the background or stops. While any hold lasts, the platform keeps the process running in the background as far as its system allows, through the API that the system offers for it, and the system may end that time first, which the hold hears.
class BackgroundHoldsClient final {
  public:
    // What the expiry of a hold receives when the system ends the time in the background before the hold ends.
    struct Expired {
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBackgroundHoldsExpired toC(const Expired& value) noexcept {
            HaylenPlatformBackgroundHoldsExpired result{};
            result.header.type = HAYLEN_PLATFORM_BACKGROUND_HOLDS_EXPIRED_TYPE;
            result.header.next = value.next;
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Expired fromC(const HaylenPlatformBackgroundHoldsExpired& value) noexcept {
            Expired result;
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    // How a hold keeps the process running.
    struct Options {
        HaylenOwner owner{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBackgroundHoldsOptions toC(const Options& value) noexcept {
            HaylenPlatformBackgroundHoldsOptions result{};
            result.header.type = HAYLEN_PLATFORM_BACKGROUND_HOLDS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.owner = value.owner;
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPlatformBackgroundHoldsOptions& value) noexcept {
            Options result;
            result.owner = value.owner;
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.BackgroundHolds";
    static constexpr std::string_view kAbsent = "This platform keeps every app running in the background, so what an app starts there finishes without a hold.";

    BackgroundHoldsClient() = default;
    explicit BackgroundHoldsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformBackgroundHoldsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] BackgroundHoldClient hold(HaylenCallback expired, const BackgroundHoldsClient::Options& options) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformBackgroundHoldsOptions optionsValue = BackgroundHoldsClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->hold(self, expired, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "hold");
        failure.require(result, kName, "hold");
        return BackgroundHoldClient(result);
    }

  private:
    const HaylenPlatformBackgroundHoldsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
