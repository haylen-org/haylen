// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `8a7a2b3f567e87d36f119bd7d4aa42e941e0d689fbe59d149a6b4870bcecd498`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenProcedural3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::procedural3d {

// The client of the service `haylen.procedural3d.Booleans3D`, which calls the table of its provider. The booleans of meshes that plugins add, such as the optional built-in plugin `haylen.procedural3d.manifold`. The one added last combines the meshes of the app.
class Booleans3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.procedural3d.Booleans3D";

    Booleans3DClient() = default;
    explicit Booleans3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenProcedural3DBooleans3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(Boolean3DClient boolean, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, boolean.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle boolean) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, boolean, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] Boolean3DClient getLatest() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLatest(self, &result, failure.getError());
        failure.check(code, kName, "getLatest");
        failure.require(result, kName, "getLatest");
        return Boolean3DClient(result);
    }

  private:
    const HaylenProcedural3DBooleans3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::procedural3d
