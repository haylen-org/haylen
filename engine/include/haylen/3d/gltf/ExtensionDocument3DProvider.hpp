// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `21560b3566d492b8810f0694d7bdd656b124625ead386133282a519703650cfa`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/gltf/ExtensionDocument3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::gltf {

// The base of an implementation of `haylen.gltf.ExtensionDocument3D`, whose object fills the table of the contract with the functions of the class.
class ExtensionDocument3DProvider {
  public:
    virtual ~ExtensionDocument3DProvider() = default;

    ExtensionDocument3DProvider(const ExtensionDocument3DProvider&) = delete;
    ExtensionDocument3DProvider& operator=(const ExtensionDocument3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ExtensionDocument3DClient getClient() noexcept {
        return ExtensionDocument3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ExtensionDocument3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ExtensionDocument3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getFile() noexcept = 0;
    [[nodiscard]] virtual std::span<const std::byte> getBytes(std::uint64_t bufferView) = 0;
    [[nodiscard]] virtual ExtensionDocument3DClient::Accessor getAccessor(std::uint64_t accessor) = 0;
    [[nodiscard]] virtual std::int64_t getIndices(std::uint64_t mesh, std::uint64_t primitive) = 0;
    virtual void listAttributes(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes) = 0;
    virtual void readFloats(std::uint64_t accessor, varn_dataview* target) = 0;
    [[nodiscard]] virtual std::uint64_t addBufferView(std::span<const std::byte> bytes, std::uint32_t byteStride) = 0;
    virtual void setAccessorView(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset) = 0;
    virtual void setData(const haylen::core::Variant& data) = 0;

  protected:
    ExtensionDocument3DProvider() = default;

  private:
    static HaylenString getFileEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ExtensionDocument3DProvider*>(self)->getFile()); });
    }

    static HaylenResult getBytesEntry(void* self, uint64_t bufferView, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = haylen::core::ContractValues::toC(static_cast<ExtensionDocument3DProvider*>(self)->getBytes(bufferView)); });
    }

    static HaylenResult getAccessorEntry(void* self, uint64_t accessor, HaylenGltfExtensionDocument3DAccessor* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = ExtensionDocument3DClient::Accessor::toC(static_cast<ExtensionDocument3DProvider*>(self)->getAccessor(accessor)); });
    }

    static HaylenResult getIndicesEntry(void* self, uint64_t mesh, uint64_t primitive, int64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<ExtensionDocument3DProvider*>(self)->getIndices(mesh, primitive); });
    }

    static HaylenResult listAttributesEntry(void* self, uint64_t mesh, uint64_t primitive, HaylenSink attributes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<ExtensionDocument3DProvider*>(self)->listAttributes(mesh, primitive, attributes); });
    }

    static HaylenResult readFloatsEntry(void* self, uint64_t accessor, varn_dataview* target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<ExtensionDocument3DProvider*>(self)->readFloats(accessor, target); });
    }

    static HaylenResult addBufferViewEntry(void* self, HaylenBytes bytes, uint32_t byteStride, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<ExtensionDocument3DProvider*>(self)->addBufferView(haylen::core::ContractValues::fromC(bytes), byteStride); });
    }

    static HaylenResult setAccessorViewEntry(void* self, uint64_t accessor, uint64_t bufferView, uint64_t byteOffset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<ExtensionDocument3DProvider*>(self)->setAccessorView(accessor, bufferView, byteOffset); });
    }

    static HaylenResult setDataEntry(void* self, HaylenVariant data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<ExtensionDocument3DProvider*>(self)->setData(haylen::core::ContractValues::fromC(data)); });
    }

    [[nodiscard]] static const HaylenGltfExtensionDocument3DTable& getTable() noexcept {
        static constexpr HaylenGltfExtensionDocument3DTable table{.getFile = &ExtensionDocument3DProvider::getFileEntry, .getBytes = &ExtensionDocument3DProvider::getBytesEntry, .getAccessor = &ExtensionDocument3DProvider::getAccessorEntry, .getIndices = &ExtensionDocument3DProvider::getIndicesEntry, .listAttributes = &ExtensionDocument3DProvider::listAttributesEntry, .readFloats = &ExtensionDocument3DProvider::readFloatsEntry, .addBufferView = &ExtensionDocument3DProvider::addBufferViewEntry, .setAccessorView = &ExtensionDocument3DProvider::setAccessorViewEntry, .setData = &ExtensionDocument3DProvider::setDataEntry};
        return table;
    }
};

} // namespace haylen::gltf
