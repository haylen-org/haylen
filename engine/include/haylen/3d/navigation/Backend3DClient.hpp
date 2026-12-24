// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `46bcece28c82ba8a3a577ed66df99f7495de04a21ff3e002e1aa890d188c69bd`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/BakeSettings3D.hpp"
#include "haylen/3d/navigation/Geometry3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

// The client of the interface `haylen.navigation3d.Backend3D`, which calls the table of its provider. A backend of 3D navigation by name, such as the built-in `recast`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend.
class Backend3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.navigation3d.Backend3D";

    Backend3DClient() = default;
    explicit Backend3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation3DBackend3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] NavMesh3DClient bake(const Geometry3D& geometry, const BakeSettings3D& settings) const {
        const HaylenNavigation3DGeometry3D geometryValue = Geometry3D::toC(geometry);
        const HaylenNavigation3DBakeSettings3D settingsValue = BakeSettings3D::toC(settings);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->bake(self, &geometryValue, &settingsValue, &result, failure.getError());
        failure.check(code, kName, "bake");
        failure.require(result, kName, "bake");
        return NavMesh3DClient(result);
    }

    [[nodiscard]] NavMesh3DClient decode(std::span<const std::byte> bytes, std::string_view file) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(bytes), haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "decode");
        failure.require(result, kName, "decode");
        return NavMesh3DClient(result);
    }

  private:
    const HaylenNavigation3DBackend3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation3d
