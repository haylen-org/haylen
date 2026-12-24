#include "support/GltfFiles.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <string_view>

#include "3d/gltf/Diagnostics3D.hpp"
#include "3d/gltf/GlbContainer3D.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

std::filesystem::path GltfFiles::getFolder() {
    return TestPaths::getData() / "gltf";
}

std::map<std::string, std::string> GltfFiles::getPackageFiles() {
    std::map<std::string, std::string> package;
    const std::filesystem::path folder = getFolder();
    for (const std::filesystem::directory_entry& entry : std::filesystem::recursive_directory_iterator(folder / "content")) {
        if (entry.is_regular_file()) {
            package[std::filesystem::relative(entry.path(), folder).generic_string()] = TestFiles::toText(TestFiles::read(entry.path()));
        }
    }

    return package;
}

void GltfFiles::appendWord(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void GltfFiles::pad(std::vector<std::uint8_t>& bytes, std::uint8_t fill) {
    while (bytes.size() % 4 != 0) {
        bytes.push_back(fill);
    }
}

std::uint32_t GltfFiles::append(std::vector<std::uint8_t>& binary, std::span<const float> values) {
    pad(binary, 0);
    const auto offset = static_cast<std::uint32_t>(binary.size());
    binary.resize(binary.size() + values.size_bytes());
    std::memcpy(binary.data() + offset, values.data(), values.size_bytes());
    return offset;
}

std::uint32_t GltfFiles::append(std::vector<std::uint8_t>& binary, std::span<const std::uint16_t> values) {
    pad(binary, 0);
    const auto offset = static_cast<std::uint32_t>(binary.size());
    binary.resize(binary.size() + values.size_bytes());
    std::memcpy(binary.data() + offset, values.data(), values.size_bytes());
    return offset;
}

GltfFiles::File GltfFiles::triangle() {
    File file;
    constexpr std::array<float, 9> kPositions{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};
    constexpr std::array<float, 9> kNormals{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    constexpr std::array<std::uint16_t, 3> kIndices{0, 1, 2};
    const std::uint32_t positions = append(file.binary, kPositions);
    const std::uint32_t normals = append(file.binary, kNormals);
    const std::uint32_t indices = append(file.binary, kIndices);
    // clang-format off
    file.document = core::Json::parse(R"({
        "asset": {"version": "2.0"},
        "buffers": [{"byteLength": 0}],
        "bufferViews": [
            {"buffer": 0, "byteOffset": 0, "byteLength": 36, "target": 34962},
            {"buffer": 0, "byteOffset": 36, "byteLength": 36, "target": 34962},
            {"buffer": 0, "byteOffset": 72, "byteLength": 6, "target": 34963}
        ],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 0]},
            {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC3"},
            {"bufferView": 2, "componentType": 5123, "count": 3, "type": "SCALAR"}
        ],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2}]}],
        "nodes": [{"mesh": 0}],
        "scenes": [{"nodes": [0]}],
        "scene": 0
    })");
    // clang-format on
    file.document["buffers"][0]["byteLength"] = file.binary.size();
    file.document["bufferViews"][0]["byteOffset"] = positions;
    file.document["bufferViews"][1]["byteOffset"] = normals;
    file.document["bufferViews"][2]["byteOffset"] = indices;
    return file;
}

GltfFiles::File GltfFiles::splats() {
    File file = triangle();
    constexpr std::array<float, 12> kRotations{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    constexpr std::array<float, 9> kScales{0.1F, 0.1F, 0.1F, 0.2F, 0.2F, 0.2F, 0.3F, 0.3F, 0.3F};
    constexpr std::array<float, 3> kOpacities{1.0F, 0.5F, 0.25F};
    constexpr std::array<float, 9> kColors{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    core::Json attributes = {{"POSITION", 0}};
    attributes["KHR_gaussian_splatting:ROTATION"] = addAccessor(file, kRotations, "VEC4", 3);
    attributes["KHR_gaussian_splatting:SCALE"] = addAccessor(file, kScales, "VEC3", 3);
    attributes["KHR_gaussian_splatting:OPACITY"] = addAccessor(file, kOpacities, "SCALAR", 3);
    attributes["KHR_gaussian_splatting:SH_DEGREE_0_COEF_0"] = addAccessor(file, kColors, "VEC3", 3);
    const core::Json splatting = {{"kernel", "ellipse"}, {"colorSpace", "srgb_rec709_display"}};
    const core::Json primitive = {{"attributes", attributes}, {"mode", 0}, {"extensions", {{"KHR_gaussian_splatting", splatting}}}};
    file.document["meshes"][0]["primitives"] = core::Json::array({primitive});
    file.document["extensionsUsed"] = {"KHR_gaussian_splatting"};
    return file;
}

GltfFiles::File GltfFiles::compressedSplats(std::span<const std::uint8_t> spz, std::size_t count) {
    File file = triangle();
    const std::size_t offset = file.binary.size();
    file.binary.insert(file.binary.end(), spz.begin(), spz.end());
    pad(file.binary, 0);
    file.document["buffers"][0]["byteLength"] = file.binary.size();
    const core::Json view = {{"buffer", 0}, {"byteOffset", offset}, {"byteLength", spz.size()}};
    file.document["bufferViews"].push_back(view);
    const core::Json accessor = {{"componentType", 5126}, {"count", count}, {"type", "VEC3"}, {"min", {-8, -8, -8}}, {"max", {8, 8, 8}}};
    file.document["accessors"].push_back(accessor);
    const core::Json splatting = {{"extensions", {{"KHR_gaussian_splatting_compression_spz_2", {{"bufferView", 3}}}}}};
    const core::Json primitive = {{"attributes", {{"POSITION", 3}}}, {"mode", 0}, {"extensions", {{"KHR_gaussian_splatting", splatting}}}};
    file.document["meshes"][0]["primitives"] = core::Json::array({primitive});
    file.document["extensionsUsed"] = {"KHR_gaussian_splatting", "KHR_gaussian_splatting_compression_spz_2"};
    return file;
}

GltfFiles::File GltfFiles::packedPoints() {
    constexpr std::array<std::uint8_t, 9> kPoints{0, 0, 0, 2, 0, 0, 0, 2, 0};
    File file = triangle();
    const std::size_t offset = file.binary.size();
    file.binary.insert(file.binary.end(), kPoints.begin(), kPoints.end());
    file.document["buffers"][0]["byteLength"] = file.binary.size();
    const core::Json view = {{"buffer", 0}, {"byteOffset", offset}, {"byteLength", kPoints.size()}};
    file.document["bufferViews"].push_back(view);
    file.document["accessors"][0].erase("bufferView");
    const core::Json points = {{"bufferView", file.document["bufferViews"].size() - 1}, {"scale", 0.5}};
    file.document["meshes"][0]["primitives"][0]["extensions"] = {{"TEST_packed_points", points}};
    file.document["extensionsUsed"] = {"TEST_packed_points"};
    file.document["extensionsRequired"] = {"TEST_packed_points"};
    return file;
}

GltfFiles::File GltfFiles::pointOctree() {
    File file = triangle();
    constexpr std::array<std::uint8_t, 4> kTable{0, 1, 3, 0};
    const std::size_t offset = file.binary.size();
    file.binary.insert(file.binary.end(), kTable.begin(), kTable.end());
    file.document["buffers"][0]["byteLength"] = file.binary.size();
    const core::Json view = {{"buffer", 0}, {"byteOffset", offset}, {"byteLength", kTable.size()}};
    file.document["bufferViews"].push_back(view);
    const core::Json octree = {{"bufferView", 3}, {"corner", {0, 0, 0}}, {"size", 1}};
    const core::Json primitive = {{"attributes", {{"POSITION", 0}, {"NORMAL", 1}}}, {"mode", 0}, {"extensions", {{"HAYLEN_point_octree", octree}}}};
    file.document["meshes"][0]["primitives"] = core::Json::array({primitive});
    file.document["extensionsUsed"] = {"HAYLEN_point_octree"};
    return file;
}

std::size_t GltfFiles::addAccessor(File& file, std::span<const float> values, std::string_view type, std::size_t count) {
    const std::uint32_t offset = append(file.binary, values);
    const core::Json view = {{"buffer", 0}, {"byteOffset", offset}, {"byteLength", values.size_bytes()}};
    file.document["bufferViews"].push_back(view);
    const core::Json accessor = {{"bufferView", file.document["bufferViews"].size() - 1}, {"componentType", 5126}, {"count", count}, {"type", type}};
    file.document["accessors"].push_back(accessor);
    file.document["buffers"][0]["byteLength"] = file.binary.size();
    return file.document["accessors"].size() - 1;
}

std::vector<std::uint8_t> GltfFiles::glb(const core::Json& document, std::span<const std::uint8_t> binary) {
    std::string json = document.dump();
    while (json.size() % 4 != 0) {
        json.push_back(' ');
    }

    std::vector<std::uint8_t> chunks;
    appendWord(chunks, static_cast<std::uint32_t>(json.size()));
    appendWord(chunks, gltf::GlbContainer3D::kJsonChunk);
    chunks.insert(chunks.end(), json.begin(), json.end());
    if (!binary.empty()) {
        std::vector<std::uint8_t> padded(binary.begin(), binary.end());
        pad(padded, 0);
        appendWord(chunks, static_cast<std::uint32_t>(padded.size()));
        appendWord(chunks, gltf::GlbContainer3D::kBinaryChunk);
        chunks.insert(chunks.end(), padded.begin(), padded.end());
    }

    std::vector<std::uint8_t> file;
    appendWord(file, gltf::GlbContainer3D::kMagic);
    appendWord(file, gltf::GlbContainer3D::kVersion);
    appendWord(file, static_cast<std::uint32_t>(12 + chunks.size()));
    file.insert(file.end(), chunks.begin(), chunks.end());
    return file;
}

std::vector<std::uint8_t> GltfFiles::glb(const File& file) {
    return glb(file.document, file.binary);
}

GltfFiles::File GltfFiles::unpack(std::span<const std::uint8_t> glb) {
    // clang-format off
    const gltf::GlbContainer3D::ReadAt read = [glb](std::uint64_t offset, std::span<std::uint8_t> target) {
        std::memcpy(target.data(), glb.data() + offset, target.size());
    };
    // clang-format on
    const gltf::GlbContainer3D::Layout layout = gltf::GlbContainer3D::parse(glb.size(), read, glb.size(), gltf::Diagnostics3D("test.glb"));
    const std::span<const std::uint8_t> json = glb.subspan(static_cast<std::size_t>(layout.json.offset), static_cast<std::size_t>(layout.json.length));

    File file;
    file.document = core::Json::parse(json.begin(), json.end());
    if (layout.binary) {
        const std::span<const std::uint8_t> binary = glb.subspan(static_cast<std::size_t>(layout.binary->offset), static_cast<std::size_t>(layout.binary->length));
        file.binary.assign(binary.begin(), binary.end());
    }

    return file;
}

} // namespace haylen::test
