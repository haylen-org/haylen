// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c2899b51cb6f5b458a0daf76a113806ed3ef750b73d38f477f4f9d490239795f`.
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
