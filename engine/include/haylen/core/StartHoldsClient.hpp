// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `b6d25369010db7043e3969b4ce332e43d82130252e58333b2c0246ff654c5e9d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.StartHolds`, which calls the table of its provider. The holds of the start of the app: while a hold lasts, the engine and its plugins run frames and the app waits, such as while the content that it needs downloads or a plugin signs in, and the app starts in the first frame after the last hold ends.
class StartHoldsClient final {
  public:
    // How a hold keeps the start of the app.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_CORE_START_HOLDS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.StartHolds.Options";

        HaylenOwner owner{};
        double seconds{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreStartHoldsOptions toC(const Options& value) noexcept {
            HaylenCoreStartHoldsOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.owner = value.owner;
            result.seconds = value.seconds;
            result.reason = core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenCoreStartHoldsOptions& value) noexcept {
            Options result;
            result.owner = value.owner;
            result.seconds = value.seconds;
            result.reason = core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.StartHolds";

    StartHoldsClient() = default;
    explicit StartHoldsClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreStartHoldsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void hold(const StartHoldsClient::Options& options) const {
        const HaylenCoreStartHoldsOptions optionsValue = StartHoldsClient::Options::toC(options);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->hold(self, &optionsValue, failure.getError());
        failure.check(code, kName, "hold");
    }

  private:
    const HaylenCoreStartHoldsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
