// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `02b4a9b86dc4a64ff1dacf1fae64afa85b027b99cad9983712ee7c7ef514641f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// The client of the interface `haylen.physics2d.Backend2D`, which calls the table of its provider. A physics engine that simulates 2D worlds, such as the built-in `box2d` or the solver of a plugin, which `Backends2D` holds by name.
class Backend2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics2d.Backend2D";

    Backend2DClient() = default;
    explicit Backend2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DBackend2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] Simulation2DClient createSimulation(const Simulation2DClient::Settings& options) const {
        const HaylenPhysics2DSimulation2DSettings optionsValue = Simulation2DClient::Settings::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createSimulation(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createSimulation");
        return Simulation2DClient(result);
    }

  private:
    const HaylenPhysics2DBackend2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
