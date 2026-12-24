#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::gltf {

// The document of a file while the reader of an extension reads its data, which takes the bytes that the reader unpacks, such as the vertices of a compression of a studio.
class ExtensionDocument3D final {
  public:
    ExtensionDocument3D(GltfDocument3D& target, const GltfLimits3D& readerLimits) noexcept : document(target), limits(readerLimits) {}

    [[nodiscard]] const GltfDocument3D& getDocument() const noexcept {
        return document;
    }

    // Returns the bytes of a buffer view, which stay where they are while the reader adds others. Throws `std::out_of_range` for a buffer view that the document lacks and `GltfReadError3D` for one that reaches past its buffer.
    [[nodiscard]] std::span<const std::uint8_t> getBytes(std::size_t bufferView) const;

    // Adds the bytes as a buffer of their own with the storage `Extension` and returns the buffer view that holds them all, whose elements start `byteStride` bytes apart, or follow each other for 0. Throws `std::invalid_argument` for no bytes or a stride that glTF does not allow, and `GltfReadError3D` for more bytes than `GltfLimits3D::maxBufferBytes` leaves to the buffers of the file.
    std::size_t addBufferView(std::vector<std::uint8_t> bytes, std::uint32_t byteStride = 0);

    // Gives an accessor the bytes of a buffer view from an offset, in place of the bytes that it had. Throws `std::out_of_range` for an accessor or a buffer view that the document lacks, and `GltfReadError3D` for elements that do not fit in the view, which leaves the accessor as it was.
    void setAccessorView(std::size_t accessor, std::size_t bufferView, std::uint64_t byteOffset = 0);

    // Checks the data of accessors that took bytes by the rules of glTF, for bytes that arrive after the document was read, since the reader itself checks what an `ExtensionReader3D` unpacks. Throws `GltfReadError3D` for data that breaks a rule of glTF.
    void check(std::span<const std::size_t> accessors) const;

  private:
    // The strides that glTF allows, which are multiples of the smallest.
    static constexpr std::uint32_t kStrideStep = 4;
    static constexpr std::uint32_t kMaxStride = 252;

    static void require(std::size_t index, std::size_t count, std::string_view kind);

    GltfDocument3D& document;
    const GltfLimits3D& limits;

    // The bytes of every buffer of the document, summed once the first bytes arrive.
    std::optional<std::uint64_t> held;
};

} // namespace haylen::gltf
