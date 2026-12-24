#include "3d/gltf/MeshoptDecoder3D.hpp"

#include <meshoptimizer.h>

#include <string>

#include "3d/gltf/FormatNames3D.hpp"

namespace haylen::gltf {

using Problem = GltfReadError3D::Problem;
using Mode = GltfBufferView3D::Compression::Mode;
using Filter = GltfBufferView3D::Compression::Filter;

MeshoptDecoder3D::MeshoptDecoder3D(GltfDocument3D& target, ValueMeter3D& valueMeter, const Diagnostics3D& documentDiagnostics) : document(target), meter(valueMeter), diagnostics(documentDiagnostics) {}

void MeshoptDecoder3D::decode(GltfDocument3D& document, ValueMeter3D& meter, const Diagnostics3D& diagnostics) {
    MeshoptDecoder3D decoder(document, meter, diagnostics);
    for (std::size_t view = 0; view < document.bufferViews.size(); ++view) {
        decoder.decodeView(view);
    }
}

void MeshoptDecoder3D::decodeView(std::size_t view) {
    const GltfBufferView3D& target = document.bufferViews[view];
    const std::string owner = Diagnostics3D::item("buffer view", view);
    if (!target.compression) {
        // A view without bytes is one that `BufferTrimmer3D` emptied, since nothing reads it.
        if (target.byteLength > 0 && document.buffers[target.buffer].storage == GltfBuffer3D::Storage::Decoded) {
            diagnostics.invalid(Problem::UsageConflict, owner + " takes bytes of buffer " + std::to_string(target.buffer) + ", a fallback buffer of compressed streams, without decoding a stream of its own");
        }

        return;
    }

    validate(target, owner);
    meter.take(target.byteLength);
    const GltfBufferView3D::Compression& compression = *target.compression;
    const std::span<const std::uint8_t> source = std::span<const std::uint8_t>(document.buffers[compression.buffer].data).subspan(static_cast<std::size_t>(compression.byteOffset), static_cast<std::size_t>(compression.byteLength));
    const std::span<std::uint8_t> bytes = std::span(document.buffers[target.buffer].data).subspan(static_cast<std::size_t>(target.byteOffset), static_cast<std::size_t>(target.byteLength));
    decodeStream(compression, bytes, source, owner);
}

void MeshoptDecoder3D::validate(const GltfBufferView3D& view, const std::string& owner) const {
    const GltfBufferView3D::Compression& compression = *view.compression;
    const std::string stream = "the compressed stream of " + owner;
    const GltfBuffer3D& source = document.buffers[compression.buffer];
    if (source.storage == GltfBuffer3D::Storage::Decoded) {
        diagnostics.invalid(Problem::UsageConflict, stream + " lies in buffer " + std::to_string(compression.buffer) + ", a fallback buffer that holds no stream");
    }

    if (compression.byteOffset > source.byteLength || compression.byteLength > source.byteLength - compression.byteOffset) {
        diagnostics.invalid(Problem::BufferViewOutOfRange, stream + " takes the bytes " + std::to_string(compression.byteOffset) + " to " + std::to_string(compression.byteOffset + compression.byteLength) + " of buffer " + std::to_string(compression.buffer) + ", which holds " + std::to_string(source.byteLength));
    }

    if (view.byteStride && *view.byteStride != compression.byteStride) {
        diagnostics.invalid(Problem::InvalidByteStride, stream + " names a stride of " + std::to_string(compression.byteStride) + " bytes, while " + owner + " names " + std::to_string(*view.byteStride));
    }

    if (compression.count > view.byteLength / compression.byteStride || compression.count * compression.byteStride != view.byteLength) {
        diagnostics.invalid(Problem::CompressedData, stream + " gives " + std::to_string(compression.count) + " elements of " + std::to_string(compression.byteStride) + " bytes, which do not fill the " + std::to_string(view.byteLength) + " bytes of " + owner);
    }

    const std::uint32_t stride = compression.byteStride;
    const bool indices = compression.mode != Mode::Attributes;
    if (indices ? (stride != 2 && stride != 4) : (stride % 4 != 0 || stride > 256)) {
        diagnostics.invalid(Problem::InvalidByteStride, stream + " names a stride of " + std::to_string(stride) + " bytes, while its mode takes " + (indices ? "2 or 4 bytes" : "a multiple of 4 bytes up to 256"));
    }

    if (compression.mode == Mode::Triangles && compression.count % 3 != 0) {
        diagnostics.invalid(Problem::CompressedData, stream + " gives " + std::to_string(compression.count) + " indices of triangles, which is not a multiple of three");
    }

    if (!fitsFilter(compression.filter, compression.mode, stride)) {
        diagnostics.invalid(Problem::InvalidValue, stream + " names the filter \"" + std::string(FormatNames3D::CompressionFilters::name(compression.filter)) + "\", which a stream of its mode and its stride of " + std::to_string(stride) + " bytes does not take");
    }

    if (compression.filter == Filter::Color && compression.extension != "KHR_meshopt_compression") {
        diagnostics.invalid(Problem::InvalidValue, stream + " names the filter \"COLOR\", which only the extension \"KHR_meshopt_compression\" defines");
    }
}

void MeshoptDecoder3D::decodeStream(const GltfBufferView3D::Compression& compression, std::span<std::uint8_t> target, std::span<const std::uint8_t> source, const std::string& owner) const {
    if (source.empty() || !isKnownHeader(compression, source.front())) {
        diagnostics.invalid(Problem::CompressedData, "the compressed stream of " + owner + " does not start with the header of a version of its codec that \"" + compression.extension + "\" defines");
    }

    const auto count = static_cast<std::size_t>(compression.count);
    const std::size_t stride = compression.byteStride;
    int result = 0;
    switch (compression.mode) {
    case Mode::Attributes:
        result = meshopt_decodeVertexBuffer(target.data(), count, stride, source.data(), source.size());
        break;
    case Mode::Triangles:
        result = meshopt_decodeIndexBuffer(target.data(), count, stride, source.data(), source.size());
        break;
    case Mode::Indices:
        result = meshopt_decodeIndexSequence(target.data(), count, stride, source.data(), source.size());
        break;
    }

    if (result != 0) {
        diagnostics.invalid(Problem::CompressedData, "the compressed stream of " + owner + " does not decode into its " + std::to_string(count) + " elements");
    }

    applyFilter(compression, target);
}

void MeshoptDecoder3D::applyFilter(const GltfBufferView3D::Compression& compression, std::span<std::uint8_t> target) {
    const auto count = static_cast<std::size_t>(compression.count);
    const std::size_t stride = compression.byteStride;
    switch (compression.filter) {
    case Filter::None:
        break;
    case Filter::Octahedral:
        meshopt_decodeFilterOct(target.data(), count, stride);
        break;
    case Filter::Quaternion:
        meshopt_decodeFilterQuat(target.data(), count, stride);
        break;
    case Filter::Exponential:
        meshopt_decodeFilterExp(target.data(), count, stride);
        break;
    case Filter::Color:
        meshopt_decodeFilterColor(target.data(), count, stride);
        break;
    }
}

bool MeshoptDecoder3D::fitsFilter(Filter filter, Mode mode, std::uint32_t stride) noexcept {
    const bool attributes = mode == Mode::Attributes;
    switch (filter) {
    case Filter::None:
        return true;
    case Filter::Octahedral:
    case Filter::Color:
        return attributes && (stride == 4 || stride == 8);
    case Filter::Quaternion:
        return attributes && stride == 8;
    case Filter::Exponential:
        return attributes;
    }
    return false;
}

bool MeshoptDecoder3D::isKnownHeader(const GltfBufferView3D::Compression& compression, std::uint8_t header) noexcept {
    switch (compression.mode) {
    case Mode::Attributes:
        return header == kVertexHeader || (header == kVertexHeaderVersion1 && compression.extension == "KHR_meshopt_compression");
    case Mode::Triangles:
        return header == kTriangleHeader;
    case Mode::Indices:
        return header == kIndexHeader;
    }
    return false;
}

} // namespace haylen::gltf
