// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `0735f1a8ab0ef39648e84e87f459da757d245a846c657c8459d1ced8f8118a4e`.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.Application`, which calls the table of its provider. The application of the apps of one kind that a language runtime runs, which hears when the engine of such an app starts, with the entry of the app, and when it stops. The runtime runs the code of the app in between through the services of its plugin, such as the hooks of the stages of the frame.
class ApplicationClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.Application";

    ApplicationClient() = default;
    explicit ApplicationClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreApplicationTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void start(std::span<const std::byte> entry) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->start(self, core::ContractValues::toC(entry), failure.getError());
        failure.check(code, kName, "start");
    }

    void stop() const noexcept {
        table->stop(self);
    }

  private:
    const HaylenCoreApplicationTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
