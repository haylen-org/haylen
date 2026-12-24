// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `50a581d7c17bd0c3235835d189c02a17a7cec5fbf5f24799370165f3df647a40`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/BakeSettings3D.hpp"
#include "haylen/3d/navigation/NavGeometry3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNavigation3D.h"
#include "haylen/core/ContractCapabilities.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::navigation3d {

// The client of the interface `haylen.navigation3d.Backend3D`, which calls the table of its provider. A backend of 3D navigation by name, such as the built-in `recast`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend. Every function that belongs to a capability is there exactly when the backend names the capability in `getCapabilities`.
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getName == nullptr) {
            return "the function \"getName\"";
        }
        if (table->bake == nullptr) {
            return "the function \"bake\"";
        }
        return {};
    }

    // What a backend without a capability lacks, as the end of a sentence about the backend.
    static constexpr std::string_view kWithoutFiles = "reads and writes no files of meshes";

    // Finds the first function that the table lacks for a capability that the backend names, or gives for one that it does not name.
    [[nodiscard]] std::optional<haylen::core::ContractCapabilities::Mismatch> findMismatch(const NavigationCapabilities3D& capabilities) const noexcept {
        if (const auto found = haylen::core::ContractCapabilities::find("files", capabilities.files, {{"decode", table->decode != nullptr}})) {
            return found;
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] NavigationCapabilities3D getCapabilities() const noexcept {
        if (table->getCapabilities == nullptr) {
            return {};
        }
        HaylenNavigation3DNavigationCapabilities3D result{};
        table->getCapabilities(self, &result);
        return NavigationCapabilities3D::fromC(result);
    }

    [[nodiscard]] NavMesh3DClient bake(const NavGeometry3D& geometry, const BakeSettings3D& settings) const {
        const HaylenNavigation3DNavGeometry3D geometryValue = NavGeometry3D::toC(geometry);
        const HaylenNavigation3DBakeSettings3D settingsValue = BakeSettings3D::toC(settings);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->bake(self, &geometryValue, &settingsValue, &result, failure.getError());
        failure.check(code, kName, "bake");
        failure.requireWhole<NavMesh3DClient>(result, kName, "bake");
        return NavMesh3DClient(result);
    }

    [[nodiscard]] NavMesh3DClient decode(std::span<const std::byte> bytes, std::string_view file) const {
        if (table->decode == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend reads and writes no files of meshes.");
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(bytes), haylen::core::ContractValues::toC(file), &result, failure.getError());
        failure.check(code, kName, "decode");
        failure.requireWhole<NavMesh3DClient>(result, kName, "decode");
        return NavMesh3DClient(result);
    }

  private:
    const HaylenNavigation3DBackend3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::navigation3d
