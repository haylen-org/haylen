// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `e43f2561d7f53e1f9e7f8e019d698f1e041454a8a34f0ee83224ff0ab1ef9cfe`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/navigation/Backend3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

// The client of the service `haylen.navigation3d.Backends3D`, which calls the table of its provider. The backends that bake the 3D navigation meshes of an app, by name, with the built-in `recast` among them. The key `navigation3d.backend` of `haylen.json` chooses the backend of new meshes, which is the first one added without it, and a mesh that a backend made stays usable after the backend leaves.
class Backends3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.navigation3d.Backends3D";

    Backends3DClient() = default;
    explicit Backends3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation3DBackends3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(Backend3DClient backend, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, backend.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle backend) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, backend, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] Backend3DClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<Backend3DClient>(result, kName, "find");
        return Backend3DClient(result);
    }

  private:
    const HaylenNavigation3DBackends3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation3d
