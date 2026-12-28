// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `36623703ed62a1a466d9d6c869afae503521a7b8e94a153eb5aaabe0b55d909a`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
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
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_BACKGROUND_HOLDS_EXPIRED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.BackgroundHolds.Expired";

        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBackgroundHoldsExpired toC(const Expired& value) noexcept {
            HaylenPlatformBackgroundHoldsExpired result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_BACKGROUND_HOLDS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.BackgroundHolds.Options";

        HaylenOwner owner{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBackgroundHoldsOptions toC(const Options& value) noexcept {
            HaylenPlatformBackgroundHoldsOptions result{};
            result.header.type = kType;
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
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(expired);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformBackgroundHoldsOptions optionsValue = BackgroundHoldsClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->hold(self, expired, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "hold");
        failure.requireWhole<BackgroundHoldClient>(result, kName, "hold");
        return BackgroundHoldClient(result);
    }

  private:
    const HaylenPlatformBackgroundHoldsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
