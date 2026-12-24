// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `a85b731b1a31e8309825f0f7c2945a268ce404726d9e0b875a4d56d6c8341b5d`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation2d {

// The client of the interface `haylen.navigation2d.Backend2D`, which calls the table of its provider. A backend of 2D navigation by name, such as the built-in `delaunay`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend.
class Backend2DClient final {
  public:
    static constexpr std::string_view kName = "haylen.navigation2d.Backend2D";

    Backend2DClient() = default;
    explicit Backend2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNavigation2DBackend2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getName == nullptr) {
            return "the function \"getName\"";
        }
        if (table->bake == nullptr) {
            return "the function \"bake\"";
        }
        if (table->decode == nullptr) {
            return "the function \"decode\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] NavMesh2DClient bake(const NavGeometry2D& geometry, const BakeSettings2D& settings) const {
        const HaylenNavigation2DNavGeometry2D geometryValue = NavGeometry2D::toC(geometry);
        const HaylenNavigation2DBakeSettings2D settingsValue = BakeSettings2D::toC(settings);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->bake(self, &geometryValue, &settingsValue, &result, failure.getError());
        failure.check(code, kName, "bake");
        failure.requireWhole<NavMesh2DClient>(result, kName, "bake");
        return NavMesh2DClient(result);
    }

    [[nodiscard]] NavMesh2DClient decode(std::span<const std::byte> bytes, std::string_view file) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(bytes), haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "decode");
        failure.requireWhole<NavMesh2DClient>(result, kName, "decode");
        return NavMesh2DClient(result);
    }

  private:
    const HaylenNavigation2DBackend2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation2d
