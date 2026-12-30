// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9e6ae0d37bab3c85ab22625cbaf11ed4ea0cdd1be5821b0116dbcc132b98123d`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.StartScreen`, which calls the table of its provider. The screen of a platform that covers an app from its launch to its first complete frame and shows how much of the start downloaded, such as the loading page of a site. The content that the app needs before it starts then goes on in the bar that the person already looks at, instead of in a second one.
class StartScreenClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.StartScreen";
    static constexpr std::string_view kAbsent = "The launch screen of this platform shows no progress, so the engine shows the content that the start waits for on its update screen.";

    StartScreenClient() = default;
    explicit StartScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformStartScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool showProgress(std::uint64_t receivedBytes, std::uint64_t totalBytes) const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->showProgress(self, receivedBytes, totalBytes);
    }

  private:
    const HaylenPlatformStartScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
