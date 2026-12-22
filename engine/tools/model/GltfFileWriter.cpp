#include "model/GltfFileWriter.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <fstream>
#include <limits>
#include <stdexcept>

#include "3d/gltf/GlbContainer.hpp"
#include "core/Base64.hpp"

namespace haylen::tools::model {

GltfFileWriter::GltfFileWriter(const io::Package& package, std::string_view model) : original(package.readAsset(model)), glb(gltf::GlbContainer::isGlb(original)) {
    const std::size_t jsonStart = glb ? gltf::GlbContainer::kHeaderSize + gltf::GlbContainer::kChunkHeaderSize : 0;
    const std::size_t jsonEnd = glb ? jsonStart + getJsonLength() : original.size();
    json = core::Json::parse(original.begin() + static_cast<std::ptrdiff_t>(jsonStart), original.begin() + static_cast<std::ptrdiff_t>(jsonEnd));
}

std::size_t GltfFileWriter::addVectors(std::span<const math::Vec3> vectors) {
    math::Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec3 high{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    const std::size_t offset = data.size();
    for (const math::Vec3 vector : vectors) {
        low = {std::min(low.x, vector.x), std::min(low.y, vector.y), std::min(low.z, vector.z)};
        high = {std::max(high.x, vector.x), std::max(high.y, vector.y), std::max(high.z, vector.z)};
        for (const float value : {vector.x, vector.y, vector.z}) {
            appendWord(data, std::bit_cast<std::uint32_t>(value));
        }
    }

    const std::size_t view = json["bufferViews"].size();
    json["bufferViews"].push_back({{"buffer", json.value("buffers", core::Json::array()).size()}, {"byteOffset", offset}, {"byteLength", vectors.size() * 12}});
    const std::size_t accessor = json["accessors"].size();
    json["accessors"].push_back({{"bufferView", view}, {"componentType", 5126}, {"count", vectors.size()}, {"type", "VEC3"}, {"min", {low.x, low.y, low.z}}, {"max", {high.x, high.y, high.z}}});
    return accessor;
}

void GltfFileWriter::write(const std::filesystem::path& app, std::string_view output) {
    json["buffers"].push_back({{"byteLength", data.size()}, {"uri", "data:application/octet-stream;base64," + core::Base64::encode(data)}});
    replace(app, output, pack());
}

void GltfFileWriter::replace(const std::filesystem::path& app, std::string_view output, std::span<const std::uint8_t> bytes) {
    const std::filesystem::path target = app / "content" / std::filesystem::path(output);
    const std::filesystem::path temporary = target.parent_path() / (target.filename().string() + ".writing");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!file) {
            throw std::runtime_error(std::format("The glTF file \"{}\" could not be written.", output));
        }
    }

    std::filesystem::rename(temporary, target);
}

// A GLB file keeps its binary chunk after the new JSON chunk, which spaces pad to four bytes, and a `.gltf` file is the JSON alone.
std::vector<std::uint8_t> GltfFileWriter::pack() const {
    std::string text = glb ? json.dump() : json.dump(2) + "\n";
    if (!glb) {
        return {text.begin(), text.end()};
    }

    text.append((4 - text.size() % 4) % 4, ' ');
    const std::size_t jsonEnd = gltf::GlbContainer::kHeaderSize + gltf::GlbContainer::kChunkHeaderSize + getJsonLength();
    const std::vector<std::uint8_t> rest(original.begin() + static_cast<std::ptrdiff_t>(jsonEnd), original.end());
    std::vector<std::uint8_t> bytes;
    appendWord(bytes, gltf::GlbContainer::kMagic);
    appendWord(bytes, gltf::GlbContainer::kVersion);
    appendWord(bytes, static_cast<std::uint32_t>(gltf::GlbContainer::kHeaderSize + gltf::GlbContainer::kChunkHeaderSize + text.size() + rest.size()));
    appendWord(bytes, static_cast<std::uint32_t>(text.size()));
    appendWord(bytes, gltf::GlbContainer::kJsonChunk);
    bytes.insert(bytes.end(), text.begin(), text.end());
    bytes.insert(bytes.end(), rest.begin(), rest.end());
    return bytes;
}

// The reader checked the container of the file, so its JSON chunk is where the header of the chunk says.
std::size_t GltfFileWriter::getJsonLength() const {
    const std::size_t at = gltf::GlbContainer::kHeaderSize;
    return static_cast<std::size_t>(original[at]) | (static_cast<std::size_t>(original[at + 1]) << 8U) | (static_cast<std::size_t>(original[at + 2]) << 16U) | (static_cast<std::size_t>(original[at + 3]) << 24U);
}

void GltfFileWriter::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace haylen::tools::model
