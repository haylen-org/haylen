#include "haylen/3d/gltf/GltfWriter3D.hpp"

#include <limits>
#include <stdexcept>
#include <string>

#include "3d/gltf/DocumentWriter3D.hpp"
#include "3d/gltf/GlbContainer3D.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::gltf {

std::vector<std::uint8_t> GltfWriter3D::write(const GltfDocument3D& document) {
    DocumentWriter3D writer(document);
    const core::Json json = writer.write();
    return pack(json, writer.getBinary());
}

std::vector<std::uint8_t> GltfWriter3D::pack(const core::Json& json, std::span<const std::uint8_t> binary) {
    core::JsonValidator::requireWritable(json);
    std::string text = json.dump();
    text.append((4 - text.size() % 4) % 4, ' ');
    const std::uint64_t padding = (4 - binary.size() % 4) % 4;
    const std::uint64_t binaryLength = binary.size() + padding;
    const std::uint64_t binaryChunk = binary.empty() ? 0 : GlbContainer3D::kChunkHeaderSize + binaryLength;
    const std::uint64_t length = GlbContainer3D::kHeaderSize + GlbContainer3D::kChunkHeaderSize + text.size() + binaryChunk;
    if (length > std::numeric_limits<std::uint32_t>::max()) {
        throw std::length_error("The model takes " + std::to_string(length) + " bytes, more than the 4 GB that a GLB file holds. Split it into smaller models.");
    }

    std::vector<std::uint8_t> bytes;
    bytes.reserve(static_cast<std::size_t>(length));
    appendWord(bytes, GlbContainer3D::kMagic);
    appendWord(bytes, GlbContainer3D::kVersion);
    appendWord(bytes, static_cast<std::uint32_t>(length));
    appendWord(bytes, static_cast<std::uint32_t>(text.size()));
    appendWord(bytes, GlbContainer3D::kJsonChunk);
    bytes.insert(bytes.end(), text.begin(), text.end());
    if (binary.empty()) {
        return bytes;
    }

    appendWord(bytes, static_cast<std::uint32_t>(binaryLength));
    appendWord(bytes, GlbContainer3D::kBinaryChunk);
    bytes.insert(bytes.end(), binary.begin(), binary.end());
    bytes.insert(bytes.end(), static_cast<std::size_t>(padding), 0);
    return bytes;
}

void GltfWriter3D::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace haylen::gltf
