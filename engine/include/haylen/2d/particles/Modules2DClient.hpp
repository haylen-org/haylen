// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `bfd4960210d55f985759d30b9964d123e67830f8cce2d2c7ac81e612c907f132`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/particles/Module2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles2d {

// The client of the service `haylen.particles2d.Modules2D`, which calls the table of its provider. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles2d` files of their effects.
class Modules2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.particles2d.Modules2D";

    Modules2DClient() = default;
    explicit Modules2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles2DModules2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, Module2DClient module, HaylenOwner owner) const {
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

    [[nodiscard]] Module2DClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<Module2DClient>(result, kName, "find");
        return Module2DClient(result);
    }

  private:
    const HaylenParticles2DModules2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles2d
