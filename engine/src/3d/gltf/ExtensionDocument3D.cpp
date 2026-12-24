#include "haylen/3d/gltf/ExtensionDocument3D.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/gltf/AccessorView3D.hpp"
#include "3d/gltf/DataValidator3D.hpp"
#include "3d/gltf/Diagnostics3D.hpp"
#include "3d/gltf/ValueMeter3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::gltf {

std::span<const std::uint8_t> ExtensionDocument3D::getBytes(std::size_t bufferView) const {
    require(bufferView, document.bufferViews.size(), "buffer view");
    const GltfBufferView3D& view = document.bufferViews[bufferView];
    const std::span<const std::uint8_t> bytes = document.buffers[view.buffer].data;
    if (view.byteOffset > bytes.size() || view.byteLength > bytes.size() - view.byteOffset) {
        Diagnostics3D(document.file).invalid(GltfReadError3D::Problem::BufferViewOutOfRange, Diagnostics3D::item("buffer view", bufferView) + " reaches past the bytes of its buffer");
    }

    return bytes.subspan(static_cast<std::size_t>(view.byteOffset), static_cast<std::size_t>(view.byteLength));
}

std::size_t ExtensionDocument3D::addBufferView(std::vector<std::uint8_t> bytes, std::uint32_t byteStride) {
    if (bytes.empty()) {
        throw std::invalid_argument("A buffer view needs at least one byte.");
    }

    if (byteStride % kStrideStep != 0 || byteStride > kMaxStride || byteStride > bytes.size()) {
        throw std::invalid_argument(std::format("The stride of a buffer view is a multiple of {} up to {} within its bytes, or 0 for elements without a gap, but got {}.", kStrideStep, kMaxStride, byteStride));
    }

    if (!held) {
        held = 0;
        for (const GltfBuffer3D& buffer : document.buffers) {
            *held += buffer.data.size();
        }
    }

    if (bytes.size() > limits.maxBufferBytes - std::min(limits.maxBufferBytes, *held)) {
        Diagnostics3D(document.file).exceed("maxBufferBytes", limits.maxBufferBytes, "unpacks its extensions into too many bytes of buffers");
    }

    *held += bytes.size();
    GltfBufferView3D view;
    view.buffer = document.buffers.size();
    view.byteLength = bytes.size();
    view.byteStride = byteStride > 0 ? std::optional(byteStride) : std::nullopt;

    GltfBuffer3D buffer;
    buffer.storage = GltfBuffer3D::Storage::Extension;
    buffer.byteLength = bytes.size();
    buffer.data = std::move(bytes);
    document.buffers.push_back(std::move(buffer));
    document.bufferViews.push_back(std::move(view));
    return document.bufferViews.size() - 1;
}

void ExtensionDocument3D::setAccessorView(std::size_t accessor, std::size_t bufferView, std::uint64_t byteOffset) {
    require(accessor, document.accessors.size(), "accessor");
    require(bufferView, document.bufferViews.size(), "buffer view");
    GltfAccessor3D& target = document.accessors[accessor];
    const std::optional<std::size_t> previousView = std::exchange(target.bufferView, bufferView);
    const std::uint64_t previousOffset = std::exchange(target.byteOffset, byteOffset);
    try {
        static_cast<void>(AccessorView3D(document, accessor));
    } catch (...) {
        target.bufferView = previousView;
        target.byteOffset = previousOffset;
        throw;
    }
}

void ExtensionDocument3D::require(std::size_t index, std::size_t count, std::string_view kind) {
    if (index >= count) {
        throw std::out_of_range(std::format("The document has no {} {}, since it holds {}.", kind, index, count));
    }
}

void ExtensionDocument3D::check(std::span<const std::size_t> accessors) const {
    const Diagnostics3D diagnostics(document.file);
    ValueMeter3D meter(limits, diagnostics);
    DataValidator3D::validateFilled(document, limits, meter, diagnostics, accessors);
}

} // namespace haylen::gltf
