// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `4dac6ed65370ffc92cc3337bac9dc31ec0927af1c0205b067fb29f6d8ecfbe9c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/navigation/Backend2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The client of the service `haylen.navigation2d.Backends2D`, which calls the table of its provider. The backends that bake the 2D navigation meshes of an app, by name, with the built-in `delaunay` among them. The key `navigation2d.backend` of `haylen.json` chooses the backend of new meshes, which is the first one added without it, and a mesh that a backend made stays usable after the backend leaves.
class Backends2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.navigation2d.Backends2D";

    Backends2DClient() = default;
    explicit Backends2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation2DBackends2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(Backend2DClient backend, HaylenOwner owner) const {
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

    [[nodiscard]] Backend2DClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<Backend2DClient>(result, kName, "find");
        return Backend2DClient(result);
    }

  private:
    const HaylenNavigation2DBackends2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation2d
