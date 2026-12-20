// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `2ebfd4773a6598fe88bd78ea39a21dd3d60d45bd57b7e83cc26db0b12667555a`.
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
            result.reason = core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Expired fromC(const HaylenPlatformBackgroundHoldsExpired& value) noexcept {
            Expired result;
            result.reason = core::ContractValues::fromC(value.reason);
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

    [[nodiscard]] BackgroundHoldClient hold(std::string_view reason, HaylenCallback expired) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->hold(self, core::ContractValues::toC(reason), expired, &result, failure.getError());
        failure.check(code, kName, "hold");
        return BackgroundHoldClient(result);
    }

  private:
    const HaylenPlatformBackgroundHoldsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
