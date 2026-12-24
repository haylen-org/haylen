#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/gltf/GltfWriter3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "support/BehaviorGraphBuilder.hpp"
#include "support/BehaviorModel.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

class GltfWriter3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static const io::Package& package() {
        static const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        return *files;
    }

    [[nodiscard]] static GltfDocument3D read(std::string_view path) {
        return GltfReader3D::read(package(), path);
    }

    [[nodiscard]] static GltfDocument3D read(const test::GltfFiles::File& file) {
        return GltfReader3D::read(test::GltfFiles::glb(file), "models/file.glb");
    }

    [[nodiscard]] static core::Json write(const GltfDocument3D& document) {
        return test::GltfFiles::unpack(GltfWriter3D::write(document)).document;
    }

    // Every test file that the reader takes, by its path in the content folder.
    [[nodiscard]] static std::vector<std::string> listFiles() {
        std::vector<std::string> files;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(test::GltfFiles::getFolder() / "content")) {
            if (entry.path().extension() == ".glb" || entry.path().extension() == ".gltf") {
                files.push_back(entry.path().filename().string());
            }
        }

        std::ranges::sort(files);
        return files;
    }

    // The JSON of a file as a reader takes it: every number of a fraction as a float, and no key that holds the default that its absence gives. The extras stay as they are, since the file gives them no meaning.
    [[nodiscard]] static core::Json normalize(const core::Json& value) {
        if (value.is_number_float()) {
            return static_cast<double>(value.get<float>());
        }

        if (!value.is_structured()) {
            return value;
        }

        core::Json normal = value.is_array() ? core::Json::array() : core::Json::object();
        for (const auto& [key, held] : value.items()) {
            if (value.is_array()) {
                normal.push_back(normalize(held));
            } else if (key == "extras") {
                normal[key] = held;
            } else if (!isDefault(key, held)) {
                normal[key] = normalize(held);
            }
        }

        return normal;
    }

    // The defaults that the test files write out.
    [[nodiscard]] static bool isDefault(const std::string& key, const core::Json& value) {
        // clang-format off
        static const core::Json kDefaults = core::Json::parse(R"({
            "alphaMode": ["OPAQUE"],
            "byteOffset": [0],
            "colorSpace": ["srgb_rec709_display"],
            "interpolation": ["LINEAR"],
            "kernel": ["ellipse"],
            "metallicFactor": [1.0],
            "mode": [4],
            "offset": [[0, 0]],
            "roughnessFactor": [1.0],
            "scale": [1.0, [1, 1, 1]],
            "translation": [[0, 0, 0]],
            "wrapS": [10497],
            "wrapT": [10497]
        })");
        // clang-format on
        const auto found = kDefaults.find(key);
        return found != kDefaults.end() && std::ranges::find(*found, value) != found->end();
    }

    // Whether every image, video, sound and light profile of the document lies in a buffer view.
    [[nodiscard]] static bool liesInOneBuffer(const GltfDocument3D& document) {
        const auto inBuffer = [](const auto& part) { return part.storage == GltfBuffer3D::Storage::BufferView; };
        return std::ranges::all_of(document.images, inBuffer) && std::ranges::all_of(document.videos, inBuffer) && std::ranges::all_of(document.audioClips, inBuffer) && std::ranges::all_of(document.lightProfiles, inBuffer);
    }

    // Writing a file that lies in one buffer gives the JSON that it was read from.
    static void expectSame(const test::GltfFiles::File& file) {
        EXPECT_EQ(normalize(write(read(file))), normalize(file.document));
    }
};

// A document that is written and read again holds everything it held: the JSON of a file in one buffer comes back whole, compressed streams, Draco data and extensions included, every accessor gives the same values, and writing what was read gives the same bytes.
TEST_F(GltfWriter3DTest, WritesEveryFileAsItWasRead) {
    const std::vector<std::string> files = listFiles();
    ASSERT_FALSE(files.empty());
    for (const std::string& path : files) {
        SCOPED_TRACE(path);
        const GltfDocument3D document = read(path);
        const std::vector<std::uint8_t> bytes = GltfWriter3D::write(document);
        const GltfDocument3D again = GltfReader3D::read(bytes, path);
        EXPECT_EQ(GltfWriter3D::write(again), bytes);

        ASSERT_EQ(again.accessors.size(), document.accessors.size());
        for (std::size_t accessor = 0; accessor < document.accessors.size(); ++accessor) {
            EXPECT_EQ(AccessorReader3D::readDoubles(again, accessor), AccessorReader3D::readDoubles(document, accessor));
        }

        ASSERT_EQ(again.images.size(), document.images.size());
        for (std::size_t image = 0; image < document.images.size(); ++image) {
            EXPECT_TRUE(std::ranges::equal(again.getImageBytes(image), document.getImageBytes(image)));
        }

        ASSERT_EQ(again.lightProfiles.size(), document.lightProfiles.size());
        for (std::size_t profile = 0; profile < document.lightProfiles.size(); ++profile) {
            EXPECT_TRUE(std::ranges::equal(again.getLightProfileBytes(profile), document.getLightProfileBytes(profile)));
        }

        if (path.ends_with(".glb") && liesInOneBuffer(document)) {
            EXPECT_EQ(normalize(test::GltfFiles::unpack(bytes).document), normalize(test::GltfFiles::unpack(package().readAsset(path)).document));
        }
    }
}

// The buffer and the image of a model that lie in files beside it or in `data:` URIs move into the one binary chunk, and nothing else of the model changes.
TEST_F(GltfWriter3DTest, JoinsTheFilesBesideAModelIntoOneFile) {
    core::Json expected = normalize(test::GltfFiles::unpack(package().readAsset("cube.glb")).document);
    for (const char* path : {"cube/cube.gltf", "cube-embedded.gltf"}) {
        SCOPED_TRACE(path);
        const GltfDocument3D document = GltfReader3D::read(GltfWriter3D::write(read(path)), "cube.glb");
        ASSERT_EQ(document.buffers.size(), 1U);
        EXPECT_EQ(document.buffers[0].storage, GltfBuffer3D::Storage::Glb);
        ASSERT_EQ(document.images.size(), 1U);
        EXPECT_EQ(document.images[0].storage, GltfBuffer3D::Storage::BufferView);
        EXPECT_TRUE(std::ranges::equal(document.getImageBytes(0), read("cube.glb").getImageBytes(0)));

        core::Json written = normalize(write(document));
        for (const char* list : {"asset", "buffers", "bufferViews", "images"}) {
            written.erase(list);
            expected.erase(list);
        }

        EXPECT_EQ(written, expected);
    }
}

// The layers of a material keep every value and texture, with the transforms of the textures.
TEST_F(GltfWriter3DTest, KeepsEveryLayerOfAMaterial) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    // clang-format off
    file.document["materials"] = core::Json::parse(R"([
        {
            "name": "Coated",
            "alphaMode": "MASK",
            "alphaCutoff": 0.25,
            "doubleSided": true,
            "emissiveFactor": [0.1, 0.2, 0.3],
            "occlusionTexture": {"index": 0, "strength": 0.7, "texCoord": 1},
            "extensions": {
                "KHR_materials_anisotropy": {"anisotropyStrength": 0.3, "anisotropyRotation": 0.6, "anisotropyTexture": {"index": 0}},
                "KHR_materials_clearcoat": {
                    "clearcoatFactor": 0.9,
                    "clearcoatTexture": {"index": 0},
                    "clearcoatRoughnessFactor": 0.2,
                    "clearcoatRoughnessTexture": {"index": 0},
                    "clearcoatNormalTexture": {"index": 0, "scale": 0.5, "extensions": {"KHR_texture_transform": {"offset": [0.5, 0.25], "rotation": 1.5, "scale": [2, 3], "texCoord": 1}}}
                },
                "KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": 0.6, "diffuseTransmissionTexture": {"index": 0}, "diffuseTransmissionColorFactor": [0.5, 0.6, 0.7], "diffuseTransmissionColorTexture": {"index": 0}},
                "KHR_materials_dispersion": {"dispersion": 0.4},
                "KHR_materials_emissive_strength": {"emissiveStrength": 5.5},
                "KHR_materials_ior": {"ior": 1.45},
                "KHR_materials_iridescence": {"iridescenceFactor": 0.8, "iridescenceTexture": {"index": 0}, "iridescenceIor": 1.6, "iridescenceThicknessMinimum": 150, "iridescenceThicknessMaximum": 550, "iridescenceThicknessTexture": {"index": 0}},
                "KHR_materials_retroreflection": {"retroreflectionFactor": 0.35, "retroreflectionTexture": {"index": 0}},
                "KHR_materials_sheen": {"sheenColorFactor": [1, 0.5, 0], "sheenColorTexture": {"index": 0}, "sheenRoughnessFactor": 0.45, "sheenRoughnessTexture": {"index": 0}},
                "KHR_materials_specular": {"specularFactor": 0.55, "specularTexture": {"index": 0}, "specularColorFactor": [0.2, 1.5, 2], "specularColorTexture": {"index": 0}},
                "KHR_materials_transmission": {"transmissionFactor": 0.65, "transmissionTexture": {"index": 0}},
                "KHR_materials_volume": {"thicknessFactor": 0.75, "thicknessTexture": {"index": 0}, "attenuationDistance": 2.5, "attenuationColor": [0.9, 0.8, 0.7]}
            }
        },
        {"extensions": {"KHR_materials_unlit": {}}},
        {"extensions": {"KHR_materials_scatter": {"scatterStrengthFactor": 0.75, "scatterStrengthTexture": {"index": 0}, "multiscatterColorFactor": [0.1, 0.4, 0.9], "multiscatterColorTexture": {"index": 0}, "scatterAnisotropy": -0.5}}},
        {"extensions": {"HAYLEN_impostor": {"views": 12, "hemisphere": true, "center": [0.5, 1, -2], "radius": 2.5, "normalDepthTexture": {"index": 0}}}},
        {"extensions": {"HAYLEN_lightmap": {"lightMapTexture": {"index": 0, "texCoord": 1}, "range": 4.5, "directionTexture": {"index": 0, "texCoord": 1}, "shadowMaskTexture": {"index": 0, "texCoord": 1}, "bicubic": true}}}
    ])");
    // clang-format on
    file.document["textures"] = core::Json::array({core::Json::object()});
    std::vector<std::string> used{"KHR_texture_transform"};
    for (const core::Json& material : file.document["materials"]) {
        for (const auto& [name, layer] : material["extensions"].items()) {
            used.push_back(name);
        }
    }

    file.document["extensionsUsed"] = used;
    expectSame(file);
}

// The probes that a bake leaves in the nodes of a file keep their boxes, their light and the images of their faces.
TEST_F(GltfWriter3DTest, KeepsBakedProbes) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    core::Json& document = file.document;
    const std::vector<float> harmonics(std::size_t{2} * 2 * 3 * 9 * 3, 0.25F);
    const std::vector<float> weights(std::size_t{2} * 2 * 3, 1.0F);
    const std::size_t light = test::GltfFiles::addAccessor(file, harmonics, "VEC3", harmonics.size() / 3);
    const std::size_t weight = test::GltfFiles::addAccessor(file, weights, "SCALAR", weights.size());
    const std::uint32_t offset = test::GltfFiles::append(file.binary, std::vector<float>{0.0F});
    document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", 4}});
    document["buffers"][0]["byteLength"] = file.binary.size();
    document["images"] = {{{"bufferView", document["bufferViews"].size() - 1}, {"mimeType", "image/png"}}};
    document["extensionsUsed"] = {"HAYLEN_light_probes", "HAYLEN_reflection_probe"};
    core::Json& extensions = document["nodes"][0]["extensions"];
    extensions["HAYLEN_light_probes"] = {{"size", {4.0, 3.0, 5.0}}, {"counts", {2, 2, 3}}, {"blendDistance", 0.25}, {"harmonics", light}, {"weights", weight}};
    extensions["HAYLEN_reflection_probe"] = {{"size", {4.0, 3.0, 5.0}}, {"captureOffset", {0.5, 0.0, -1.0}}, {"blendDistance", 0.25}, {"resolution", 64}, {"faces", {0, 0, 0, 0, 0, 0}}, {"intensity", 1.5}};
    expectSame(file);
}

// The splats of a primitive keep their color space, and those that lie compressed in a buffer view keep the view.
TEST_F(GltfWriter3DTest, KeepsGaussianSplats) {
    test::GltfFiles::File splats = test::GltfFiles::splats();
    splats.document["meshes"][0]["primitives"][0]["extensions"]["KHR_gaussian_splatting"]["colorSpace"] = "lin_rec709_display";
    expectSame(splats);
    constexpr std::array<std::uint8_t, 4> kSpz{1, 2, 3, 4};
    expectSame(test::GltfFiles::compressedSplats(kSpz, 3));
}

// The octree of a cloud of points keeps its cube and its table.
TEST_F(GltfWriter3DTest, KeepsTheOctreesOfPoints) {
    expectSame(test::GltfFiles::pointOctree());
}

// The data of an extension that the reader does not know stays wherever an object carries it, with the extensions inside it, and so do the keys that an extension that it knows holds beside the known ones.
TEST_F(GltfWriter3DTest, KeepsTheDataThatTheReaderDoesNotKnow) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    const core::Json wind = {{"strength", 0.5}, {"texture", {{"index", 0}, {"extensions", {{"VENDOR_noise", {{"seed", 7}}}}}}}};
    file.document["extensionsUsed"] = {"VENDOR_wind", "VENDOR_noise", "KHR_materials_ior", "KHR_mesh_quantization"};
    file.document["extensionsRequired"] = {"KHR_mesh_quantization"};
    file.document["extensions"] = {{"VENDOR_wind", wind}};
    file.document["extras"] = {{"mode", 4}, {"list", {1, 2}}};
    file.document["nodes"][0]["extensions"] = {{"VENDOR_wind", wind}};
    file.document["nodes"][0]["extras"] = "A note.";
    file.document["materials"] = {{{"extensions", {{"KHR_materials_ior", {{"ior", 1.2}, {"note", "Glass."}}}}}}};
    file.document["buffers"][0]["extras"] = {{"source", "scan"}};
    file.document["bufferViews"][0]["name"] = "Positions";
    file.document["accessors"][0]["extras"] = 5;
    expectSame(file);
}

// The fields of a document win over the raw data of the extensions that they came from, and the lists of the extensions keep only what an object still carries.
TEST_F(GltfWriter3DTest, WritesWhatTheAppChanged) {
    GltfDocument3D document = read("camera-light.gltf");
    document.lights.at(0).intensity = 12.5F;
    document.nodes.at(0).name = "Renamed";
    document.nodes.at(0).visible = false;
    document.nodes.at(0).shadowMask = 2;
    const GltfDocument3D again = GltfReader3D::read(GltfWriter3D::write(document), "changed.glb");
    EXPECT_EQ(again.lights.at(0).intensity, 12.5F);
    EXPECT_EQ(again.nodes.at(0).name, "Renamed");
    EXPECT_FALSE(again.nodes.at(0).visible);
    EXPECT_EQ(again.nodes.at(0).shadowMask, 2U);
    EXPECT_EQ(again.extensionsUsed, (std::vector<std::string>{"KHR_lights_punctual", "HAYLEN_lightmap", "KHR_node_visibility"}));

    document.lights.clear();
    document.nodes.at(0).visible = true;
    document.nodes.at(0).shadowMask.reset();
    for (GltfNode3D& node : document.nodes) {
        node.light.reset();
    }

    const core::Json dark = write(document);
    EXPECT_FALSE(dark.contains("extensions"));
    EXPECT_FALSE(dark.contains("extensionsUsed"));
}

// The graphs of a file keep every part, a graph that breaks a rule and the values of a custom type included, and a graph that an app changed or built reads back as the app left it.
TEST_F(GltfWriter3DTest, KeepsBehaviorGraphs) {
    test::GltfFiles::File file = test::BehaviorModel::file();
    // clang-format off
    file.document["extensions"]["KHR_interactivity"]["graphs"].push_back(core::Json::parse(R"({
        "name": "vendor",
        "types": [{"signature": "custom", "extensions": {"VENDOR_test": {"kind": "a"}}}, {"signature": "custom", "extensions": {"VENDOR_test": {"kind": "b"}}}],
        "variables": [{"type": 1, "value": [{"text": "kept"}], "extras": {"note": 1}}]
    })"));
    // clang-format on
    file.document["extensions"]["KHR_interactivity"]["graphs"].push_back(core::Json::parse(R"({"name": "damaged", "types": [{"signature": "text"}]})"));
    const GltfDocument3D document = read(file);
    const core::Json written = write(document);
    EXPECT_EQ(written["extensions"]["KHR_interactivity"], file.document["extensions"]["KHR_interactivity"]);

    GltfDocument3D changed = document;
    changed.behavior = 1;
    changed.behaviors[0].variables[1].value.value = nodes3d::BehaviorValue3D::fromFloat(4.25);
    changed.behaviors[0].variables.push_back({.name = "place", .value = {.value = nodes3d::BehaviorValue3D::fromVec4({1.0F, 2.0F, 3.0F, 4.0F})}});
    test::BehaviorGraphBuilder builder;
    const std::size_t start = builder.add("event/onStart");
    const std::size_t log = builder.add("debug/log");
    builder.configure(log, "message", "Hello {name}");
    builder.refer(log, "name", "/nodes/1");
    builder.set(log, "count", nodes3d::BehaviorValue3D::fromInt(-7));
    builder.set(log, "open", nodes3d::BehaviorValue3D::fromBool(true));
    builder.flow(start, "out", log, "in");
    changed.behaviors.push_back(builder.getData());

    const GltfDocument3D again = GltfReader3D::read(GltfWriter3D::write(changed), "changed.glb");
    EXPECT_EQ(again.behavior, 1U);
    ASSERT_EQ(again.behaviors.size(), 6U);
    EXPECT_EQ(again.behaviors[0].variables.at(1).value.value.getFloat(), 4.25);
    EXPECT_EQ(again.behaviors[0].variables.at(2).value.value.getVec4(), (math::Vec4{1.0F, 2.0F, 3.0F, 4.0F}));
    EXPECT_EQ(again.behaviors[0].nodes.size(), document.behaviors[0].nodes.size());
    EXPECT_NE(again.behaviors[4].problem, "");
    EXPECT_EQ(again.behaviors[4].name, "damaged");

    const nodes3d::BehaviorGraphData3D& built = again.behaviors[5];
    EXPECT_EQ(built.problem, "");
    ASSERT_EQ(built.nodes.size(), 2U);
    EXPECT_EQ(built.nodes[0].flows.at(0).node, 1U);
    ASSERT_EQ(built.nodes[1].inputs.size(), 3U);
    EXPECT_EQ(built.nodes[1].inputs[0].value.value.getInt(), -7);
    EXPECT_EQ(built.nodes[1].inputs[1].value.pointer, "/nodes/1");
    EXPECT_TRUE(built.nodes[1].inputs[2].value.value.getBool());

    changed.behaviors[5].variables.push_back({.name = "far", .value = {.value = nodes3d::BehaviorValue3D::fromFloat(std::numeric_limits<double>::infinity())}});
    EXPECT_THROW(static_cast<void>(GltfWriter3D::write(changed)), std::invalid_argument);
    changed.behaviors.clear();
    EXPECT_FALSE(write(changed)["extensions"].contains("KHR_interactivity"));
}

// A primitive that no longer names its Draco data, and a buffer view that no longer names its stream, write the elements that the reader decoded, and the file no longer needs the extension.
TEST_F(GltfWriter3DTest, WritesDecodedDataWithoutItsCompression) {
    GltfDocument3D draco = read("mesh-draco.glb");
    for (GltfMesh3D& mesh : draco.meshes) {
        for (GltfMesh3D::Primitive& primitive : mesh.primitives) {
            primitive.draco.reset();
        }
    }

    GltfDocument3D meshopt = read("mesh-meshopt-khr.glb");
    for (GltfBufferView3D& view : meshopt.bufferViews) {
        view.compression.reset();
        view.extensions.erase("KHR_meshopt_compression");
    }

    for (const GltfDocument3D& document : {std::cref(draco), std::cref(meshopt)}) {
        SCOPED_TRACE(document.file);
        const GltfDocument3D plain = GltfReader3D::read(GltfWriter3D::write(document), "plain.glb");
        EXPECT_TRUE(plain.extensionsUsed.empty());
        EXPECT_TRUE(plain.extensionsRequired.empty());
        EXPECT_EQ(plain.buffers.size(), 1U);
        ASSERT_EQ(plain.accessors.size(), document.accessors.size());
        for (std::size_t accessor = 0; accessor < document.accessors.size(); ++accessor) {
            EXPECT_EQ(AccessorReader3D::readFloats(plain, accessor), AccessorReader3D::readFloats(document, accessor));
        }
    }
}

// The build of an app encodes the image beside a model into a KTX2 texture, which the written file names through the extension of KTX2 images and requires, since its texture has no other image.
TEST_F(GltfWriter3DTest, NamesAnEncodedImageThroughItsExtension) {
    const GltfDocument3D basis = read("texture-basisu.glb");
    const std::span<const std::uint8_t> encoded = basis.getImageBytes(1);
    std::map<std::string, std::vector<std::uint8_t>> files;
    for (const char* path : {"cube/cube.gltf", "cube/cube.bin"}) {
        files.emplace(std::string("content/") + path, package().readAsset(path));
    }
    files.emplace("content/textures/checker-board.png", std::vector<std::uint8_t>(encoded.begin(), encoded.end()));

    const GltfDocument3D document = GltfReader3D::read(io::MemoryPackage("app", std::move(files)), "cube/cube.gltf");
    const GltfDocument3D again = GltfReader3D::read(GltfWriter3D::write(document), "cube.glb");
    EXPECT_FALSE(again.textures.at(0).source.has_value());
    EXPECT_EQ(again.textures.at(0).extensions.at("KHR_texture_basisu").at("source"), 0);
    EXPECT_EQ(again.extensionsRequired, (std::vector<std::string>{"KHR_texture_basisu"}));
    EXPECT_TRUE(std::ranges::equal(again.getImageBytes(0), encoded));
}

// The type of each image that lies beside a model decides which key of its texture names it, whichever files the build of the app encoded into KTX2, and the texture shows the same image before and after it is written.
TEST_F(GltfWriter3DTest, NamesEachImageOfATextureByItsType) {
    const GltfDocument3D webp = read("texture-webp.glb");
    const GltfDocument3D basis = read("texture-basisu.glb");
    const std::span<const std::uint8_t> png = webp.getImageBytes(0);
    const std::span<const std::uint8_t> picture = webp.getImageBytes(1);
    const std::span<const std::uint8_t> encoded = basis.getImageBytes(1);

    struct Case {
        std::string_view name;
        std::array<std::span<const std::uint8_t>, 3> files;
        core::Json texture;
        core::Json written;
        std::vector<std::string> required;
    };
    const core::Json webpImage{{"EXT_texture_webp", {{"source", 1}}}};
    const core::Json ktxImage{{"KHR_texture_basisu", {{"source", 2}}}};
    const core::Json movedWebp{{"KHR_texture_basisu", {{"source", 1}}}};
    const core::Json both{{"EXT_texture_webp", {{"source", 1}}}, {"KHR_texture_basisu", {{"source", 2}}}};
    const std::vector<Case> cases{
        {"an encoded WebP image alone", {png, encoded, encoded}, {{"extensions", webpImage}}, {{"extensions", movedWebp}}, {"KHR_texture_basisu"}}, {"an encoded WebP image with a PNG fallback", {png, encoded, encoded}, {{"source", 0}, {"extensions", webpImage}}, {{"source", 0}, {"extensions", movedWebp}}, {}}, {"an encoded WebP image with an encoded fallback", {encoded, encoded, encoded}, {{"source", 0}, {"extensions", webpImage}}, {{"extensions", movedWebp}}, {"KHR_texture_basisu"}}, {"a WebP image with an encoded fallback", {encoded, picture, encoded}, {{"source", 0}, {"extensions", webpImage}}, {{"extensions", webpImage}}, {"EXT_texture_webp"}}, {"a KTX2 image beside an encoded WebP image", {png, encoded, encoded}, {{"source", 0}, {"extensions", both}}, {{"source", 0}, {"extensions", ktxImage}}, {}}, {"a KTX2 image beside a WebP image", {png, picture, encoded}, {{"source", 0}, {"extensions", both}}, {{"source", 0}, {"extensions", both}}, {}},
    };

    for (const Case& tested : cases) {
        SCOPED_TRACE(tested.name);
        const core::Json json{{"asset", {{"version", "2.0"}}}, {"extensionsUsed", {"EXT_texture_webp", "KHR_texture_basisu"}}, {"images", {{{"uri", "fallback.png"}}, {{"uri", "picture.webp"}}, {{"uri", "picture.ktx2"}}}}, {"textures", core::Json::array({tested.texture})}};
        const std::string text = json.dump();
        std::map<std::string, std::vector<std::uint8_t>> files{{"content/model.gltf", {text.begin(), text.end()}}};
        constexpr std::array<const char*, 3> kPaths{"content/fallback.png", "content/picture.webp", "content/picture.ktx2"};
        for (std::size_t index = 0; index < kPaths.size(); ++index) {
            files.emplace(kPaths[index], std::vector<std::uint8_t>(tested.files[index].begin(), tested.files[index].end()));
        }

        const GltfDocument3D document = GltfReader3D::read(io::MemoryPackage("app", std::move(files)), "model.gltf");
        const std::vector<std::uint8_t> bytes = GltfWriter3D::write(document);
        EXPECT_EQ(test::GltfFiles::unpack(bytes).document.at("textures").at(0), tested.written);
        const GltfDocument3D again = GltfReader3D::read(bytes, "model.glb");
        EXPECT_EQ(again.extensionsRequired, tested.required);
        ASSERT_TRUE(document.textures.at(0).getImage().has_value());
        ASSERT_EQ(again.textures.at(0).getImage(), document.textures.at(0).getImage());
        EXPECT_TRUE(std::ranges::equal(again.getImageBytes(*again.textures.at(0).getImage()), document.getImageBytes(*document.textures.at(0).getImage())));
    }
}

// An image of a format that glTF does not hold has no place in the file.
TEST_F(GltfWriter3DTest, RefusesAnImageOfAnUnknownFormat) {
    GltfDocument3D document = read("texture-webp.glb");
    document.images.at(1).mimeType.clear();
    EXPECT_THROW(static_cast<void>(GltfWriter3D::write(document)), std::invalid_argument);
}

// A document that an app builds from its own data is a file that the reader takes.
TEST_F(GltfWriter3DTest, WritesADocumentThatAnAppBuilt) {
    constexpr std::array<std::uint8_t, 36> kPositions{};
    GltfDocument3D document;
    document.asset.version = "2.0";
    document.buffers.push_back({.name = "", .storage = GltfBuffer3D::Storage::Glb, .uri = "", .path = "", .byteLength = kPositions.size(), .data = {kPositions.begin(), kPositions.end()}, .extras = {}, .extensions = {}});
    GltfBufferView3D view;
    view.byteLength = kPositions.size();
    document.bufferViews.push_back(view);
    GltfAccessor3D accessor;
    accessor.bufferView = 0;
    accessor.count = 3;
    accessor.type = GltfAccessor3D::Type::Vec3;
    accessor.min = {0.0, 0.0, 0.0};
    accessor.max = {0.0, 0.0, 0.0};
    document.accessors.push_back(accessor);
    GltfMesh3D mesh;
    mesh.primitives.emplace_back();
    mesh.primitives[0].attributes.push_back({.name = "POSITION", .accessor = 0});
    document.meshes.push_back(mesh);
    GltfNode3D node;
    node.mesh = 0;
    node.translation = {1.0F, 0.1F, 3.0F};
    document.nodes.push_back(node);
    GltfScene3D scene;
    scene.nodes = {0};
    document.scenes.push_back(scene);
    document.scene = 0;

    const GltfDocument3D again = GltfReader3D::read(GltfWriter3D::write(document), "built.glb");
    EXPECT_EQ(again.nodes.at(0).translation, (math::Vec3{1.0F, 0.1F, 3.0F}));
    EXPECT_EQ(again.accessors.at(0).count, 3U);
    EXPECT_EQ(again.scene, 0U);

    // A file without data holds the JSON alone.
    const GltfDocument3D empty = GltfReader3D::read(GltfWriter3D::write(GltfDocument3D{}), "empty.glb");
    EXPECT_EQ(empty.asset.version, "2.0");
    EXPECT_TRUE(empty.buffers.empty());
}

// JSON holds neither a name that is not valid UTF-8 nor a number that is not finite, so the export of a scene with one fails instead of leaving a file that no reader takes.
TEST_F(GltfWriter3DTest, RefusesNamesAndNumbersThatJsonCannotHold) {
    GltfDocument3D document;
    document.nodes.emplace_back().name = "ship\xFF";
    EXPECT_THROW(static_cast<void>(GltfWriter3D::write(document)), std::invalid_argument);

    document.nodes[0].name = "ship";
    document.nodes[0].translation.x = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(static_cast<void>(GltfWriter3D::write(document)), std::invalid_argument);
}

TEST_F(GltfWriter3DTest, RefusesABufferViewPastItsBuffer) {
    GltfDocument3D document = read("cube.glb");
    document.bufferViews.at(1).byteLength = document.buffers.at(0).byteLength;
    try {
        static_cast<void>(GltfWriter3D::write(document));
        FAIL() << "The writer took a buffer view past its buffer.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The buffer view 1 of the model \"cube.glb\" reaches past the bytes of its buffer.");
    }
}

} // namespace haylen::gltf
