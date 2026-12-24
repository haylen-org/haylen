// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `88e14fa6ad8a76d9e80ede2d3576d3d7dda34989f1615ff1d2278622e199d19e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ScreenOpenerClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.ScreenOpeners`, which calls the table of its provider. The openers of the screens of plugins that plugins add in any language that calls C, which open their screens before the screens of the platform on every platform. A screen of a plugin holds one opener at a time.
class ScreenOpenersClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.ScreenOpeners";

    ScreenOpenersClient() = default;
    explicit ScreenOpenersClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformScreenOpenersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view plugin, std::string_view screen, ScreenOpenerClient opener, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(plugin), haylen::core::ContractValues::toC(screen), opener.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle opener) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, opener, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] ScreenOpenerClient find(std::string_view plugin, std::string_view screen) const noexcept {
        return ScreenOpenerClient(table->find(self, haylen::core::ContractValues::toC(plugin), haylen::core::ContractValues::toC(screen)));
    }

  private:
    const HaylenPlatformScreenOpenersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
