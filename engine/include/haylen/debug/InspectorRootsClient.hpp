// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `9c8e767ec57bac6f289464f7b0e3827ca1a936061d07cee17ce78235c2cda88f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/InspectorRootClient.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.InspectorRoots`, which calls the table of its provider. The roots that plugins add to the inspector, which list after the roots of the scripts and before `objects`, and each of which takes the place of a root of the scripts with the same name while it lasts.
class InspectorRootsClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.InspectorRoots";

    InspectorRootsClient() = default;
    explicit InspectorRootsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugInspectorRootsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, InspectorRootClient root, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), root.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle root) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, root, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenDebugInspectorRootsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
