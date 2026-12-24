// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `3b8fae94b682b813b930935f4239e485112ef353870b65f468431f1dbeb12d89`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/Backend2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Backends2D`, which calls the table of its provider. The backends that simulate the 2D worlds of an app, by name, with the built-in `box2d` among them. The key `physics2d.backend` of `haylen.json` chooses the backend of new worlds, which is the first one added without it, and a backend that leaves destroys the worlds that it simulates.
class Backends2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics2d.Backends2D";

    Backends2DClient() = default;
    explicit Backends2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DBackends2DTable*>(object.table)), self(object.self) {}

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
    const HaylenPhysics2DBackends2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
