// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `38523f6dcd580917170a8aae7cf6653740ba05496d165dc99db46d8cf4efba94`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/particles/ModuleClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The client of the service `haylen.particles3d.Modules`, which calls the table of its provider. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
class ModulesClient final {
  public:
    static constexpr std::string_view kName = "haylen.particles3d.Modules";

    ModulesClient() = default;
    explicit ModulesClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles3DModulesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, ModuleClient module, HaylenOwner owner) const {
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

    [[nodiscard]] ModuleClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.require(result, kName, "find");
        return ModuleClient(result);
    }

  private:
    const HaylenParticles3DModulesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles3d
