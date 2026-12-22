// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `ce77dec84322f6e184b5a9f8e0b94825bd69220ed9aafbca102c5c4a37fb6216`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ReloadHandlerClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.ReloadHandlers`, which calls the table of its provider. The handlers that decide how the changed files of a folder or an extension reload in development, before the rules of hot reload and the handlers added before them. Hot reload watches the files of their folders and extensions, and the development server pushes them by the same rules.
class ReloadHandlersClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.ReloadHandlers";

    ReloadHandlersClient() = default;
    explicit ReloadHandlersClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformReloadHandlersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view folder, std::string_view extension, ReloadHandlerClient handler, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(folder), haylen::core::ContractValues::toC(extension), handler.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle handler) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, handler, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPlatformReloadHandlersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
