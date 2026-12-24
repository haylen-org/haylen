// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `eeb6db1ea15cb24a15151551c95835cc5c678747578467efaadc1f5de23d7e86`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/gltf/ExtensionReaderClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGltf.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::gltf {

// The client of the service `haylen.gltf.Extensions`, which calls the table of its provider. The extensions of glTF that plugins and the app read themselves, besides those that the engine knows. A file that requires one of them reads instead of failing, through `haylen.gltf`, as the mesh of an emitter of particles and as a model from bytes in memory.
class ExtensionsClient final {
  public:
    static constexpr std::string_view kName = "haylen.gltf.Extensions";

    ExtensionsClient() = default;
    explicit ExtensionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenGltfExtensionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, ExtensionReaderClient reader, HaylenOwner owner) const {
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
    const HaylenGltfExtensionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gltf
