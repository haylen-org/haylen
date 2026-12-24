// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `f934c01d399dcc70db658e768b5e4df617467313ee287fae21e7516500b7e32b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Shapes3D`, which calls the table of its provider. The collision shapes that plugins make for the shape casts and overlaps of `Worlds3D`, as handles. The selected backend of `Backends3D` builds them, so they suit the worlds that the plugin makes. A shape never changes.
class Shapes3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.physics3d.Shapes3D";

    Shapes3DClient() = default;
    explicit Shapes3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DShapes3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Backend3DClient::ShapeSettings& options) const {
        const HaylenPhysics3DBackend3DShapeSettings optionsValue = Backend3DClient::ShapeSettings::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] Shape3DClient lend(HaylenHandle shape) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->lend(self, shape, &result, failure.getError());
        failure.check(code, kName, "lend");
        failure.requireWhole<Shape3DClient>(result, kName, "lend");
        return Shape3DClient(result);
    }

    void release(HaylenHandle shape) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, shape, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenPhysics3DShapes3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
