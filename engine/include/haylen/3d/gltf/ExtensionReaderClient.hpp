// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `9302ae2e4e0643d0379d736cdc3ec6b1254bd2f3933f62b8fe70f016ea5e01c8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/3d/gltf/ExtensionDocumentClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGltf.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::gltf {

// The client of the interface `haylen.gltf.ExtensionReader`, which calls the table of its provider. Reads the data of an extension of glTF in every file that uses it, before the engine checks the data of the accessors, so what the reader unpacks is checked like the data of the file. Several files read at once call it from several threads, so it keeps no state of a file.
class ExtensionReaderClient final {
  public:
    // One use of the extension by an object of the file.
    struct Use {
        std::string_view extension{};
        std::string_view pointer{};
        haylen::core::Variant data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGltfExtensionReaderUse toC(const Use& value) {
            HaylenGltfExtensionReaderUse result{};
            result.header.type = HAYLEN_GLTF_EXTENSION_READER_USE_TYPE;
            result.header.next = value.next;
            result.extension = haylen::core::ContractValues::toC(value.extension);
            result.pointer = haylen::core::ContractValues::toC(value.pointer);
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Use fromC(const HaylenGltfExtensionReaderUse& value) {
            Use result;
            result.extension = haylen::core::ContractValues::fromC(value.extension);
            result.pointer = haylen::core::ContractValues::fromC(value.pointer);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gltf.ExtensionReader";

    ExtensionReaderClient() = default;
    explicit ExtensionReaderClient(HaylenObject object) noexcept : table(static_cast<const HaylenGltfExtensionReaderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void read(const ExtensionReaderClient::Use& use, ExtensionDocumentClient document) const {
        const HaylenGltfExtensionReaderUse useValue = ExtensionReaderClient::Use::toC(use);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, &useValue, document.getObject(), failure.getError());
        failure.check(code, kName, "read");
    }

  private:
    const HaylenGltfExtensionReaderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gltf
