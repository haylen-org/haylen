// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `67b2c8ecd7bf1f68c9ab4759374c20643236bbb975cb4ca19db124378f631546`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/gltf/ExtensionDocument3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGltf.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::gltf {

// The client of the interface `haylen.gltf.ExtensionReader3D`, which calls the table of its provider. Reads the data of an extension of glTF in every file that uses it, before the engine checks the data of the accessors, so what the reader unpacks is checked like the data of the file. Several files read at once call it from several threads, so it keeps no state of a file.
class ExtensionReader3DClient final {
  public:
    // One use of the extension by an object of the file.
    struct Use {
        static constexpr std::uint64_t kType = HAYLEN_GLTF_EXTENSION_READER3D_USE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gltf.ExtensionReader3D.Use";

        std::string_view extension{};
        std::string_view pointer{};
        haylen::core::Variant data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGltfExtensionReader3DUse toC(const Use& value) {
            HaylenGltfExtensionReader3DUse result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.extension = haylen::core::ContractValues::toC(value.extension);
            result.pointer = haylen::core::ContractValues::toC(value.pointer);
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Use fromC(const HaylenGltfExtensionReader3DUse& value) {
            Use result;
            result.extension = haylen::core::ContractValues::fromC(value.extension);
            result.pointer = haylen::core::ContractValues::fromC(value.pointer);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gltf.ExtensionReader3D";

    ExtensionReader3DClient() = default;
    explicit ExtensionReader3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGltfExtensionReader3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        return {};
    }

    void read(const ExtensionReader3DClient::Use& use, ExtensionDocument3DClient document) const {
        const HaylenGltfExtensionReader3DUse useValue = ExtensionReader3DClient::Use::toC(use);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, &useValue, document.getObject(), failure.getError());
        failure.check(code, kName, "read");
    }

  private:
    const HaylenGltfExtensionReader3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gltf
