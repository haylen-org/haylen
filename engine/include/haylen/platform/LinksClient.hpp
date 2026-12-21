// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `2e75bb3ba28c932680fefdf69e4da9cd66b2a1dba09184ac681504b71b13926b`.
#pragma once

#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Links`, which calls the table of its provider. The links of a platform that starts a new process of the app for every link, as Windows and Linux do, whose new process hands its link to the instance of the app that runs.
class LinksClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.Links";
    static constexpr std::string_view kAbsent = "This platform hands the links that open the app to the app that runs, so no process of the app forwards a link.";

    LinksClient() = default;
    explicit LinksClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformLinksTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool forward(std::string_view identifier, std::string_view url) const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->forward(self, haylen::core::ContractValues::toC(identifier), haylen::core::ContractValues::toC(url));
    }

    void listen(std::string_view identifier) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, haylen::core::ContractValues::toC(identifier), failure.getError());
        failure.check(code, kName, "listen");
    }

  private:
    const HaylenPlatformLinksTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
