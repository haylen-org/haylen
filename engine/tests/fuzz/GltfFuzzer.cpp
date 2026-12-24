#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/gltf/DracoMeshEncoder3D.hpp"
#include "3d/gltf/MeshoptEncoder3D.hpp"
#include "3d/graphics/GltfSplats3D.hpp"
#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/MorphTargets3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/3d/physics/GltfPhysics3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"

namespace haylen::gltf {

// Feeds the glTF reader the inputs libFuzzer generates. An input that starts like a GLB file or a JSON object is a whole file, which covers the container, the JSON and the rules of the document. Any other input gives its first byte to pick a document whose shape is fixed and its other bytes to the data of that document: the binary chunk of a GLB file with accessors of every use, so the rules of the data and the reading of accessors run on hostile bytes, the text of the `data:` URIs of a buffer and an image, or the bits that differ from the Draco data of a small mesh or from its streams of meshoptimizer, so damaged data reaches the depths of both decoders and never makes them hold more than the file may. A document that reads has every accessor read, every image decoded within 64 pixels, every light profile read from its text and sampled, every animation made into a clip that samples at times across it and past both ends, every skin made into a skeleton and a skin whose palette bends the vertices of each primitive it bends with 4 and 8 influences, the morph targets of every primitive blended at half their weights, the gaussian splats of every mesh read into a cloud, and the physics of its extensions added to a world of a few bodies and taken out again. Only the failures of reading a file, of physics that the world refuses or cannot hold, of decoding an image, of reading the text of a light profile, of sampling a rotation that a spline passes through zero and of the dual quaternion of a joint whose inverse bind matrix scales an axis to zero may leave, so any other exception, such as a clip or a skin that a valid document does not make, is a bug that the fuzzer reports.
class GltfFuzzer final {
  public:
    static void run(std::span<const std::uint8_t> input) {
        if (input.empty()) {
            return;
        }

        const bool whole = input.size() >= 4 && (std::string_view(reinterpret_cast<const char*>(input.data()), 4) == "glTF" || input[0] == '{');
        if (whole) {
            read(std::vector<std::uint8_t>(input.begin(), input.end()));
            return;
        }

        const std::span<const std::uint8_t> data = input.subspan(1);
        switch (input[0] % 4) {
        case 0:
            read(binaryDocument(data));
            break;
        case 1:
            read(dataUriDocument(data));
            break;
        case 2:
            read(dracoDocument(data));
            break;
        default:
            read(meshoptDocument(data));
            break;
        }
    }

  private:
    // The world that the physics of every input joins and leaves, which lives until the process ends, with the collision systems that the test files name.
    struct Scene {
        Scene() {
            const haylen::core::Json section = haylen::core::Json::parse(R"({"categories": ["props", "ghosts"]})");
            categories.readSection(haylen::core::JsonReader::fromSection(section, "haylen.json", "physics3d"));
        }

        haylen::physics3d::jolt::Backend3D backend{};
        std::unique_ptr<haylen::physics3d::PhysicsWorld3D> world = std::make_unique<haylen::physics3d::PhysicsWorld3D>(haylen::physics3d::WorldSettings3D{.maxBodies = 64}, backend);
        haylen::physics3d::CollisionCategories3D categories;
    };

    // A sheet of four by four vertices with normals, whose JSON holds what every form of the mesh shares, with its data in one buffer: positions, normals and unsigned short indices.
    struct Sheet {
        static constexpr std::size_t kSide = 4;
        static constexpr std::size_t kVertices = kSide * kSide;
        static constexpr std::size_t kIndices = (kSide - 1) * (kSide - 1) * 6;

        Sheet() {
            std::vector<float> floats;
            for (std::size_t vertex = 0; vertex < kVertices; ++vertex) {
                floats.insert(floats.end(), {static_cast<float>(vertex % kSide), static_cast<float>(vertex / kSide), 0.0F});
            }

            for (std::size_t vertex = 0; vertex < kVertices; ++vertex) {
                floats.insert(floats.end(), {0.0F, 0.0F, 1.0F});
            }

            std::vector<std::uint16_t> indices;
            for (std::size_t square = 0; square < (kSide - 1) * (kSide - 1); ++square) {
                const auto corner = static_cast<std::uint16_t>(square / (kSide - 1) * kSide + square % (kSide - 1));
                const auto above = static_cast<std::uint16_t>(corner + kSide);
                const auto right = static_cast<std::uint16_t>(corner + 1);
                indices.insert(indices.end(), {corner, right, above, right, static_cast<std::uint16_t>(above + 1), above});
            }

            const std::span<const std::byte> vertexBytes = std::as_bytes(std::span(floats));
            const std::span<const std::byte> indexBytes = std::as_bytes(std::span(indices));
            for (const std::span<const std::byte> bytes : {vertexBytes, indexBytes}) {
                for (const std::byte byte : bytes) {
                    data.push_back(std::to_integer<std::uint8_t>(byte));
                }
            }

            document = haylen::core::Json::parse(R"({"asset":{"version":"2.0"},"meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"indices":2}]}],"nodes":[{"mesh":0}],"scenes":[{"nodes":[0]}]})");
            document["accessors"] = {{{"componentType", 5126}, {"count", kVertices}, {"type", "VEC3"}, {"min", {0, 0, 0}}, {"max", {kSide - 1, kSide - 1, 0}}}, {{"componentType", 5126}, {"count", kVertices}, {"type", "VEC3"}}, {{"componentType", 5123}, {"count", kIndices}, {"type", "SCALAR"}}};
        }

        haylen::core::Json document;
        std::vector<std::uint8_t> data;
    };

    // A document with the binary chunk that the inputs damage.
    struct Compressed {
        std::string json;
        std::vector<std::uint8_t> binary;
    };

    // Limits that keep each input fast, which the limits of the reader enforce like any other.
    static constexpr haylen::gltf::GltfLimits3D kLimits{.maxJsonBytes = 1U << 16U, .maxBufferBytes = 1U << 20U, .maxDataUriBytes = 1U << 16U, .maxImageBytes = 1U << 16U, .maxLightProfileBytes = 1U << 16U, .maxObjects = 4096};

    // The bytes of the positions or the normals of the sheet, and of its indices.
    static constexpr std::size_t kAttributeBytes = Sheet::kVertices * 3 * sizeof(float);
    static constexpr std::size_t kIndexBytes = Sheet::kIndices * sizeof(std::uint16_t);

    static void read(const std::vector<std::uint8_t>& bytes) {
        try {
            const haylen::gltf::GltfDocument3D document = haylen::gltf::GltfReader3D::read(bytes, "fuzz.glb", kLimits);
            for (std::size_t accessor = 0; accessor < document.accessors.size(); ++accessor) {
                static_cast<void>(haylen::gltf::AccessorReader3D::readFloats(document, accessor));
            }

            for (std::size_t image = 0; image < document.images.size(); ++image) {
                decode(document, image);
            }

            for (std::size_t profile = 0; profile < document.lightProfiles.size(); ++profile) {
                shine(document, profile);
            }

            for (std::size_t animation = 0; animation < document.animations.size(); ++animation) {
                sample(haylen::animation3d::Clip3D::fromGltf(document, animation));
            }

            for (const haylen::gltf::GltfNode3D& node : document.nodes) {
                if (node.mesh && node.skin) {
                    skin(document, *node.mesh, *node.skin);
                }
            }

            for (std::size_t mesh = 0; mesh < document.meshes.size(); ++mesh) {
                morph(document, mesh);
                static_cast<void>(haylen::graphics3d::GltfSplats3D::read(document, mesh));
            }

            physics(document);
        } catch (const haylen::gltf::GltfReadError3D&) {}
    }

    // The physics of a document refuses what the world cannot hold with a sentence, and a world full of bodies refuses one more.
    static void physics(const haylen::gltf::GltfDocument3D& document) {
        static Scene& scene = *new Scene;
        try {
            haylen::physics3d::GltfPhysics3D added(*scene.world, document, {.categories = &scene.categories});
        } catch (const std::invalid_argument&) {
        } catch (const std::length_error&) {}
    }

    static void skin(const haylen::gltf::GltfDocument3D& document, std::size_t mesh, std::size_t skin) {
        auto skeleton = std::make_shared<const haylen::animation3d::Skeleton3D>(haylen::animation3d::Skeleton3D::fromGltf(document, skin));
        const haylen::animation3d::Skin3D joints = haylen::animation3d::Skin3D::fromGltf(document, skin, skeleton);
        const haylen::animation3d::Pose3D pose(skeleton);
        std::vector<haylen::math::Mat4> palette(joints.getJointCount());
        std::vector<haylen::math::DualQuat> dualQuats(joints.getJointCount());
        joints.computePalette(pose, palette);
        try {
            joints.computeDualQuatPalette(pose, dualQuats);
        } catch (const std::domain_error&) {}

        for (std::size_t primitive = 0; primitive < document.meshes[mesh].primitives.size(); ++primitive) {
            const std::optional<std::size_t> accessor = document.meshes[mesh].primitives[primitive].findAttribute("POSITION");
            if (!accessor) {
                continue;
            }

            const std::vector<float> floats = haylen::gltf::AccessorReader3D::readFloats(document, *accessor);
            std::vector<haylen::math::Vec3> positions(floats.size() / 3);
            for (std::size_t vertex = 0; vertex < positions.size(); ++vertex) {
                positions[vertex] = {floats[vertex * 3], floats[vertex * 3 + 1], floats[vertex * 3 + 2]};
            }

            std::vector<haylen::math::Vec3> skinned(positions.size());
            for (const std::size_t influences : {std::size_t{4}, std::size_t{8}}) {
                const haylen::animation3d::SkinWeights3D weights = haylen::animation3d::SkinWeights3D::fromGltf(document, mesh, primitive, joints.getJointCount(), influences);
                haylen::animation3d::Skinning3D::applyLinear(weights, palette, {.positions = positions, .skinnedPositions = skinned});
            }
        }
    }

    static void morph(const haylen::gltf::GltfDocument3D& document, std::size_t mesh) {
        for (std::size_t primitive = 0; primitive < document.meshes[mesh].primitives.size(); ++primitive) {
            if (document.meshes[mesh].primitives[primitive].targets.empty()) {
                continue;
            }

            const haylen::animation3d::MorphTargets3D targets = haylen::animation3d::MorphTargets3D::fromGltf(document, mesh, primitive);
            const std::vector<haylen::math::Vec3> base(targets.getVertexCount());
            std::vector<haylen::math::Vec3> morphed(targets.getVertexCount());
            const std::vector<float> weights(targets.getTargetCount(), 0.5F);
            targets.apply(weights, {.positions = base, .morphedPositions = morphed});
        }
    }

    static void sample(const haylen::animation3d::Clip3D& clip) {
        std::vector<float> values(clip.getValueCount());
        std::vector<std::size_t> cursors(clip.getTracks().size());
        for (int step = -1; step <= 9; ++step) {
            try {
                clip.sample(clip.getDuration() * static_cast<float>(step) / 8.0F, values, cursors);
            } catch (const std::domain_error&) {}
        }
    }

    // The text of a light profile may fail only as no IES file that the engine reads, and a profile that reads samples every side of its light.
    static void shine(const haylen::gltf::GltfDocument3D& document, std::size_t profile) {
        const std::span<const std::uint8_t> bytes = document.getLightProfileBytes(profile);
        const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        try {
            const haylen::lighting3d::LightProfile3D read = haylen::lighting3d::LightProfile3D::fromIes(text, "fuzz.ies");
            for (int step = 0; step <= 8; ++step) {
                const float angle = 0.4F * static_cast<float>(step);
                static_cast<void>(read.sample(angle, angle * 2.0F));
            }
        } catch (const std::invalid_argument&) {}
    }

    static void decode(const haylen::gltf::GltfDocument3D& document, std::size_t image) {
        try {
            const haylen::graphics::ImageDecoders decoders;
            static_cast<void>(document.decodeImage(image, 64, decoders));
        } catch (const std::runtime_error&) {}
    }

    // A skinned, animated and morphed triangle whose accessors of every use read from the fuzzed binary chunk, padded with zeros to the bytes the views take.
    [[nodiscard]] static std::vector<std::uint8_t> binaryDocument(std::span<const std::uint8_t> data) {
        constexpr std::size_t kLength = 256;
        const std::string json = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":256}],)"
                                 R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":36},{"buffer":0,"byteOffset":72,"byteLength":8},)"
                                 R"({"buffer":0,"byteOffset":80,"byteLength":12},{"buffer":0,"byteOffset":92,"byteLength":48},{"buffer":0,"byteOffset":140,"byteLength":64},)"
                                 R"({"buffer":0,"byteOffset":204,"byteLength":8},{"buffer":0,"byteOffset":212,"byteLength":32},{"buffer":0,"byteOffset":244,"byteLength":12}],)"
                                 R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},)"
                                 R"({"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"},)"
                                 R"({"bufferView":3,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":4,"componentType":5126,"count":3,"type":"VEC4"},)"
                                 R"({"bufferView":5,"componentType":5126,"count":1,"type":"MAT4"},{"bufferView":6,"componentType":5126,"count":2,"type":"SCALAR","min":[0],"max":[1]},)"
                                 R"({"bufferView":7,"componentType":5126,"count":2,"type":"VEC4"},)"
                                 R"({"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[0,0,0],"sparse":{"count":1,"indices":{"bufferView":8,"componentType":5121},"values":{"bufferView":8,"byteOffset":0}}}],)"
                                 R"("meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1,"JOINTS_0":3,"WEIGHTS_0":4},"indices":2,"targets":[{"POSITION":8}]}]}],)"
                                 R"("skins":[{"joints":[1],"inverseBindMatrices":5}],)"
                                 R"("nodes":[{"mesh":0,"skin":0,"children":[1]},{}],"scenes":[{"nodes":[0]}],)"
                                 R"("animations":[{"samplers":[{"input":6,"output":7}],"channels":[{"sampler":0,"target":{"node":1,"path":"rotation"}}]}]})";
        std::vector<std::uint8_t> binary(data.begin(), data.end());
        binary.resize(kLength, 0);
        return glb(json, binary);
    }

    [[nodiscard]] static std::vector<std::uint8_t> dracoDocument(std::span<const std::uint8_t> data) {
        static const Compressed& whole = *new Compressed(compressWithDraco());
        return damage(whole, data);
    }

    [[nodiscard]] static std::vector<std::uint8_t> meshoptDocument(std::span<const std::uint8_t> data) {
        static const Compressed& whole = *new Compressed(compressWithMeshopt());
        return damage(whole, data);
    }

    [[nodiscard]] static Compressed compressWithDraco() {
        const Sheet sheet;
        haylen::core::Json plain = sheet.document;
        plain["buffers"] = {{{"byteLength", sheet.data.size()}}};
        plain["bufferViews"] = {{{"buffer", 0}, {"byteLength", kAttributeBytes}}, {{"buffer", 0}, {"byteOffset", kAttributeBytes}, {"byteLength", kAttributeBytes}}, {{"buffer", 0}, {"byteOffset", kAttributeBytes * 2}, {"byteLength", kIndexBytes}}};
        for (std::size_t accessor = 0; accessor < 3; ++accessor) {
            plain["accessors"][accessor]["bufferView"] = accessor;
        }

        const haylen::gltf::GltfDocument3D document = haylen::gltf::GltfReader3D::read(glb(plain.dump(), sheet.data), "sheet.glb");
        const haylen::gltf::DracoEncoder3D::Encoded encoded = haylen::gltf::DracoMeshEncoder3D().encode(document, document.meshes[0].primitives[0]);
        haylen::core::Json compressed = sheet.document;
        compressed["extensionsUsed"] = {"KHR_draco_mesh_compression"};
        compressed["extensionsRequired"] = {"KHR_draco_mesh_compression"};
        compressed["buffers"] = {{{"byteLength", encoded.bytes.size()}}};
        compressed["bufferViews"] = {{{"buffer", 0}, {"byteLength", encoded.bytes.size()}}};
        compressed["accessors"][0]["count"] = encoded.vertexCount;
        compressed["accessors"][1]["count"] = encoded.vertexCount;
        compressed["accessors"][2]["count"] = encoded.indexCount;
        compressed["meshes"][0]["primitives"][0]["extensions"]["KHR_draco_mesh_compression"] = {{"bufferView", 0}, {"attributes", {{"POSITION", 0}, {"NORMAL", 1}}}};
        std::vector<std::uint8_t> binary = encoded.bytes;
        binary.resize((binary.size() + 3) / 4 * 4);
        return {.json = compressed.dump(), .binary = std::move(binary)};
    }

    // The positions and the indices keep their values, while the normals take the exponential filter, which decodes any bits.
    [[nodiscard]] static Compressed compressWithMeshopt() {
        using Mode = haylen::gltf::MeshoptEncoder3D::Mode;
        const Sheet sheet;
        const std::span<const std::uint8_t> data(sheet.data);
        const std::array<std::vector<std::uint8_t>, 3> streams{haylen::gltf::MeshoptEncoder3D::encode(Mode::Attributes, data.first(kAttributeBytes), 12), haylen::gltf::MeshoptEncoder3D::encode(Mode::Attributes, data.subspan(kAttributeBytes, kAttributeBytes), 12), haylen::gltf::MeshoptEncoder3D::encode(Mode::Triangles, data.subspan(kAttributeBytes * 2, kIndexBytes), 2)};
        haylen::core::Json document = sheet.document;
        document["extensionsUsed"] = {"KHR_meshopt_compression"};
        document["extensionsRequired"] = {"KHR_meshopt_compression"};
        Compressed compressed;
        for (std::size_t view = 0; view < streams.size(); ++view) {
            const bool indices = view == 2;
            haylen::core::Json stream{{"buffer", 0}, {"byteOffset", compressed.binary.size()}, {"byteLength", streams[view].size()}, {"byteStride", indices ? 2 : 12}, {"count", indices ? Sheet::kIndices : Sheet::kVertices}, {"mode", indices ? "TRIANGLES" : "ATTRIBUTES"}};
            if (view == 1) {
                stream["filter"] = "EXPONENTIAL";
            }

            document["bufferViews"].push_back({{"buffer", 1}, {"byteOffset", view * kAttributeBytes}, {"byteLength", indices ? kIndexBytes : kAttributeBytes}, {"extensions", {{"KHR_meshopt_compression", stream}}}});
            document["accessors"][view]["bufferView"] = view;
            compressed.binary.insert(compressed.binary.end(), streams[view].begin(), streams[view].end());
            compressed.binary.resize((compressed.binary.size() + 3) / 4 * 4);
        }

        document["buffers"] = {{{"byteLength", compressed.binary.size()}}, {{"byteLength", sheet.data.size()}, {"extensions", {{"KHR_meshopt_compression", {{"fallback", true}}}}}}};
        compressed.json = document.dump();
        return compressed;
    }

    // The first two bytes of an input pick where its other bytes flip the bits of the binary chunk.
    [[nodiscard]] static std::vector<std::uint8_t> damage(const Compressed& whole, std::span<const std::uint8_t> data) {
        std::vector<std::uint8_t> binary = whole.binary;
        if (data.size() > 2) {
            const std::size_t start = data[0] + (std::size_t{data[1]} << 8U);
            for (std::size_t index = 2; index < std::min(data.size(), binary.size() + 2); ++index) {
                binary[(start + index) % binary.size()] ^= data[index];
            }
        }

        return glb(whole.json, binary);
    }

    // A text document whose buffer and image are `data:` URIs of the fuzzed text, the first half for the buffer and the second for the image.
    [[nodiscard]] static std::vector<std::uint8_t> dataUriDocument(std::span<const std::uint8_t> data) {
        std::string text;
        for (const std::uint8_t byte : data) {
            // The characters that would end the string of the JSON become a character of Base64, so the text stays inside its URI.
            text.push_back(byte == '"' || byte == '\\' || byte < 0x20 ? 'A' : static_cast<char>(byte));
        }

        const std::string buffer = text.substr(0, text.size() / 2);
        const std::string image = text.substr(text.size() / 2);
        const std::string json = R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":12,"uri":"data:application/octet-stream;base64,)" + buffer +
                                 R"("}],)"
                                 R"("bufferViews":[{"buffer":0,"byteLength":12}],"accessors":[{"bufferView":0,"componentType":5126,"count":1,"type":"VEC3"}],)"
                                 R"("images":[{"uri":"data:image/png;base64,)" +
                                 image + R"("}],"textures":[{"source":0}]})";
        return std::vector<std::uint8_t>(json.begin(), json.end());
    }

    static void appendWord(std::vector<std::uint8_t>& file, std::size_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8) {
            file.push_back(static_cast<std::uint8_t>(value >> shift));
        }
    }

    [[nodiscard]] static std::vector<std::uint8_t> glb(const std::string& json, const std::vector<std::uint8_t>& binary) {
        std::string padded = json;
        while (padded.size() % 4 != 0) {
            padded.push_back(' ');
        }

        std::vector<std::uint8_t> file;
        appendWord(file, 0x46546C67U);
        appendWord(file, 2);
        appendWord(file, 12 + 8 + padded.size() + 8 + binary.size());
        appendWord(file, padded.size());
        appendWord(file, 0x4E4F534AU);
        file.insert(file.end(), padded.begin(), padded.end());
        appendWord(file, binary.size());
        appendWord(file, 0x004E4942U);
        file.insert(file.end(), binary.begin(), binary.end());
        return file;
    }
};

} // namespace haylen::gltf

// The entry point libFuzzer calls with each input it generates.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    haylen::gltf::GltfFuzzer::run(std::span(data, size));
    return 0;
}
