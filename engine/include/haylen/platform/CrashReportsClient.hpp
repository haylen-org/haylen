// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8f9026012b80d533596095629a33cd3cab555a7693a64c15dfc3a27f40ab02d4`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.CrashReports`, which calls the table of its provider. The native crashes of the process, which the runtime of the platform catches into a small JSON report that the next start of the app reads. A report holds the reason of the crash and the context that the frame thread published last, and the crash then goes on to the handler that was there before, so the crash reporters of the system and of plugins still see the real crash.
class CrashReportsClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.CrashReports";
    static constexpr std::string_view kAbsent = "This platform catches no native crash for the app, such as a web page, whose browser ends a failing module itself.";

    CrashReportsClient() = default;
    explicit CrashReportsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformCrashReportsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setReport(std::string_view path) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setReport(self, haylen::core::ContractValues::toC(path), failure.getError());
        failure.check(code, kName, "setReport");
    }

    [[nodiscard]] std::uint64_t getContextRoom() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getContextRoom(self);
    }

    void setContext(std::string_view json) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setContext(self, haylen::core::ContractValues::toC(json));
    }

  private:
    const HaylenPlatformCrashReportsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
