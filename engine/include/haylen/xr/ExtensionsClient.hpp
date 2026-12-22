// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `c566cc86de497f5cdfd0856399be889e1ee2f4f731f9bcdf85306ca4f4c1055e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/xr/ExtensionClient.hpp"

namespace haylen::xr {

// The client of the service `haylen.xr.Extensions`, which calls the table of its provider. The extensions of the sessions of XR that plugins add, which every session that opens after an extension was added asks for its features and tells of its frames.
class ExtensionsClient final {
  public:
    static constexpr std::string_view kName = "haylen.xr.Extensions";

    ExtensionsClient() = default;
    explicit ExtensionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrExtensionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(ExtensionClient extension, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, extension.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle extension) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, extension, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenXrExtensionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr
