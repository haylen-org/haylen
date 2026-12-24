// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `87c8d359ad60ec7a116be3dc4db51acb64aa8105e1a0ee96db47912d4255e5ff`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The client of the service `haylen.particles3d.Modules3D`, which calls the table of its provider. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
class Modules3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.particles3d.Modules3D";

    Modules3DClient() = default;
    explicit Modules3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles3DModules3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, Module3DClient module, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), module.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle module) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, module, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] Module3DClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<Module3DClient>(result, kName, "find");
        return Module3DClient(result);
    }

  private:
    const HaylenParticles3DModules3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles3d
