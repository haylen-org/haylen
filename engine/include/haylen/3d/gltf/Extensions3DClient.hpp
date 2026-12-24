// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `9686f8cd956c46a3662a157d32ef8507d7477bdc317412e3b0dd8f81c1d847c9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/gltf/ExtensionReader3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGltf.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::gltf {

// The client of the service `haylen.gltf.Extensions3D`, which calls the table of its provider. The extensions of glTF that plugins and the app read themselves, besides those that the engine knows. A file that requires one of them reads instead of failing, through `haylen.gltf`, as the mesh of an emitter of particles and as a model from bytes in memory.
class Extensions3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.gltf.Extensions3D";

    Extensions3DClient() = default;
    explicit Extensions3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGltfExtensions3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, ExtensionReader3DClient reader, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), reader.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle extension) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, extension, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGltfExtensions3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gltf
