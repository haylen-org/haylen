#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/gltf/ExtensionDocument3D.hpp"
#include "haylen/3d/gltf/ExtensionDocument3DProvider.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// The document of a read lent to the reader of a plugin for one call through `haylen.gltf.ExtensionDocument3D`.
class ContractExtensionDocument3D final : public ExtensionDocument3DProvider {
  public:
    explicit ContractExtensionDocument3D(ExtensionDocument3D& lent) noexcept : target(lent) {}

    // The value that the reader put in the place of the data, or nothing when it kept the data.
    [[nodiscard]] std::optional<core::Json>& getData() noexcept {
        return value;
    }

    // Throws the failure of the file that a call of the reader met, if one did, which reaches the reader as a result of the contract and would otherwise lose its problem on the way back.
    void raiseRefusal() const;

    [[nodiscard]] std::string_view getFile() noexcept override;
    [[nodiscard]] std::span<const std::byte> getBytes(std::uint64_t bufferView) override;
    [[nodiscard]] ExtensionDocument3DClient::Accessor getAccessor(std::uint64_t accessor) override;
    [[nodiscard]] std::int64_t getIndices(std::uint64_t mesh, std::uint64_t primitive) override;
    void listAttributes(std::uint64_t mesh, std::uint64_t primitive, HaylenSink attributes) override;
    void readFloats(std::uint64_t accessor, varn_dataview* memory) override;
    [[nodiscard]] std::uint64_t addBufferView(std::span<const std::byte> bytes, std::uint32_t byteStride) override;
    void setAccessorView(std::uint64_t accessor, std::uint64_t bufferView, std::uint64_t byteOffset) override;
    void setData(const core::Variant& data) override;

  private:
    // Runs what fails with a `GltfReadError3D` for the file itself, such as one that takes more than the limits of the read, and keeps that failure. A view that does not fit its accessor is a mistake in the data of the extension, whose failure names the extension instead.
    template <typename Body> decltype(auto) keepRefusal(Body&& body);

    // Returns the index, failing with `notFound` for one past the count of its list.
    [[nodiscard]] static std::size_t find(std::uint64_t index, std::size_t count, std::string_view kind);
    [[nodiscard]] const GltfAccessor3D& findAccessor(std::uint64_t accessor) const;
    [[nodiscard]] const GltfMesh3D::Primitive& findPrimitive(std::uint64_t mesh, std::uint64_t primitive) const;

    ExtensionDocument3D& target;
    std::optional<core::Json> value;
    std::exception_ptr refusal;
};

} // namespace haylen::gltf
