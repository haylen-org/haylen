// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c01769522cb5158131c3a6a06c4390a27ced1a88f85bd94ad7a372204139749d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/ScreensClient.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.ScreenOpener`, which calls the table of its provider. The opener of one screen of a plugin, such as a paywall or a sign-in flow, which a plugin adds to `haylen.platform.ScreenOpeners` and which ends each screen exactly once through `finishScreen` of `haylen.platform.NativeReplies`, at once or later from any thread.
class ScreenOpenerClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.ScreenOpener";

    ScreenOpenerClient() = default;
    explicit ScreenOpenerClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformScreenOpenerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        if (table->cancel == nullptr) {
            return "the function \"cancel\"";
        }
        return {};
    }

    void open(const ScreensClient::Request& request) const {
        const HaylenPlatformScreensRequest requestValue = ScreensClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &requestValue, failure.getError());
        failure.check(code, kName, "open");
    }

    void cancel(std::uint64_t id) const noexcept {
        table->cancel(self, id);
    }

  private:
    const HaylenPlatformScreenOpenerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
