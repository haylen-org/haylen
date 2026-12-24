#include "model/GltfFileWriter.hpp"

#include <algorithm>
#include <bit>
#include <limits>
#include <string>

#include "3d/gltf/GlbContainer3D.hpp"
#include "haylen/3d/gltf/GltfWriter3D.hpp"
#include "haylen/core/Base64.hpp"
#include "model/OutputFile.hpp"

namespace haylen::tools::model {

GltfFileWriter::GltfFileWriter(const io::Package& package, std::string_view model) : original(package.readAsset(model)), glb(gltf::GlbContainer3D::isGlb(original)) {
    const std::span<const std::uint8_t> bytes(original);
    std::span<const std::uint8_t> text = bytes;
    if (glb) {
        // clang-format off
        const gltf::GlbContainer3D::ReadAt read = [bytes](std::uint64_t offset, std::span<std::uint8_t> target) {
            std::ranges::copy(bytes.subspan(static_cast<std::size_t>(offset), target.size()), target.begin());
        };
        // clang-format on
        const gltf::GlbContainer3D::Layout layout = gltf::GlbContainer3D::parse(bytes.size(), read, bytes.size(), gltf::Diagnostics3D(std::string(model)));
        text = bytes.subspan(static_cast<std::size_t>(layout.json.offset), static_cast<std::size_t>(layout.json.length));
        if (layout.binary) {
            binary = bytes.subspan(static_cast<std::size_t>(layout.binary->offset), static_cast<std::size_t>(layout.binary->length));
        }
    }

    json = core::Json::parse(text.begin(), text.end());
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
    OutputFile::write(app / "content" / std::filesystem::path(output), pack());
}

// A GLB file keeps its binary chunk after the new JSON, and a `.gltf` file is the JSON alone.
std::vector<std::uint8_t> GltfFileWriter::pack() const {
    if (glb) {
        return gltf::GltfWriter3D::pack(json, binary);
    }

    const std::string text = json.dump(2) + "\n";
    return {text.begin(), text.end()};
}

void GltfFileWriter::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace haylen::tools::model
