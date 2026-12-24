// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `e2d28a68f7b092930500c1221bcf45117c9f0738a1ba47258beb6a018191fe45`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Backends3D`, which calls the table of its provider. The backends that simulate the 3D worlds of an app, by name, with the built-in `jolt` among them. The key `physics3d.backend` of `haylen.json` chooses the backend of new worlds and shapes, which is the first one added without it, and a backend that leaves destroys the worlds that it simulates.
class Backends3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics3d.Backends3D";

    Backends3DClient() = default;
    explicit Backends3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DBackends3DTable*>(object.table)), self(object.self) {}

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
    const HaylenPhysics3DBackends3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
