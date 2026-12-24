// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `2809f2b31ad3059736bea6d2440f1245fcff24940c9103b2bf8af3fc47205a94`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGltf.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::gltf {

// The client of the interface `haylen.gltf.ExtensionDocument`, which calls the table of its provider. The document of a file while a reader reads one use of its extension, which the reader reads the packed bytes and the accessors from and hands what it unpacked. It is valid during the call that received it, on the thread of that call alone.
class ExtensionDocumentClient final {
  public:
    // One attribute of the vertices of a primitive.
    struct Attribute {
        std::string_view name{};
        std::uint64_t accessor{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGltfExtensionDocumentAttribute toC(const Attribute& value) noexcept {
            HaylenGltfExtensionDocumentAttribute result{};
            result.header.type = HAYLEN_GLTF_EXTENSION_DOCUMENT_ATTRIBUTE_TYPE;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.accessor = value.accessor;
            return result;
        }
        [[nodiscard]] static Attribute fromC(const HaylenGltfExtensionDocumentAttribute& value) noexcept {
            Attribute result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.accessor = value.accessor;
            result.next = value.header.next;
            return result;
        }
    };

    // What an accessor holds, as the file declares it.
    struct Accessor {
        std::uint32_t componentType{};
        std::string_view type{};
        std::uint32_t components{};
        bool normalized{};
        std::uint64_t count{};
        std::int64_t bufferView{};
        std::uint64_t byteOffset{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGltfExtensionDocumentAccessor toC(const Accessor& value) noexcept {
            HaylenGltfExtensionDocumentAccessor result{};
            result.header.type = HAYLEN_GLTF_EXTENSION_DOCUMENT_ACCESSOR_TYPE;
            result.header.next = value.next;
            result.componentType = value.componentType;
            result.type = haylen::core::ContractValues::toC(value.type);
            result.components = value.components;
            result.normalized = value.normalized;
            result.count = value.count;
            result.bufferView = value.bufferView;
            result.byteOffset = value.byteOffset;
            return result;
        }
        [[nodiscard]] static Accessor fromC(const HaylenGltfExtensionDocumentAccessor& value) noexcept {
            Accessor result;
            result.componentType = value.componentType;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.components = value.components;
            result.normalized = value.normalized;
            result.count = value.count;
            result.bufferView = value.bufferView;
            result.byteOffset = value.byteOffset;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gltf.ExtensionDocument";

    ExtensionDocumentClient() = default;
    explicit ExtensionDocumentClient(HaylenObject object) noexcept : table(static_cast<const HaylenGltfExtensionDocumentTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getFile() const noexcept {
        return haylen::core::ContractValues::fromC(table->getFile(self));
    }

    [[nodiscard]] std::span<const std::byte> getBytes(std::uint64_t bufferView) const {
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBytes(self, bufferView, &result, failure.getError());
        failure.check(code, kName, "getBytes");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] ExtensionDocumentClient::Accessor getAccessor(std::uint64_t accessor) const {
        HaylenGltfExtensionDocumentAccessor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAccessor(self, accessor, &result, failure.getError());
        failure.check(code, kName, "getAccessor");
        return ExtensionDocumentClient::Accessor::fromC(result);
    }

    [[nodiscard]] std::int64_t getIndices(std::uint64_t mesh, std::uint64_t primitive) const {
        int64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getIndices(self, mesh, primitive, &result, failure.getError());
        failure.check(code, kName, "getIndices");
        return result;
    }

    void listAttributes(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listAttributes(self, mesh, primitive, attributes, failure.getError());
        failure.check(code, kName, "listAttributes");
    }

    void readFloats(std::uint64_t accessor, varn_dataview* target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readFloats(self, accessor, target, failure.getError());
        failure.check(code, kName, "readFloats");
    }

    [[nodiscard]] std::uint64_t addBufferView(std::span<const std::byte> bytes, std::uint32_t byteStride) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addBufferView(self, haylen::core::ContractValues::toC(bytes), byteStride, &result, failure.getError());
        failure.check(code, kName, "addBufferView");
        return result;
    }

    void setAccessorView(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAccessorView(self, accessor, bufferView, byteOffset, failure.getError());
        failure.check(code, kName, "setAccessorView");
    }

    void setData(const haylen::core::Variant& data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setData(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "setData");
    }

  private:
    const HaylenGltfExtensionDocumentTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gltf
