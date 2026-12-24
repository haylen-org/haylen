#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/io/Package.hpp"
#include "support/AllocationTracker.hpp"
#include "support/GltfFiles.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::gltf {

class GltfReaderRules3DTest : public ::testing::Test {
  protected:
    using Problem = GltfReadError3D::Problem;
    using Change = std::function<void(test::GltfFiles::File&)>;

    // The problem and the message of the failure of reading bytes, or nothing when they read.
    struct Failure {
        Problem problem = Problem::NotGltf;
        std::string message;
    };

    [[nodiscard]] static std::optional<Failure> failure(const std::vector<std::uint8_t>& bytes, std::string_view name, GltfLimits3D limits = {}) {
        try {
            static_cast<void>(GltfReader3D::read(bytes, name, limits));
        } catch (const GltfReadError3D& error) {
            return Failure{error.getProblem(), error.what()};
        }

        return std::nullopt;
    }

    // The problem of the triangle after a change, which a test expects to break one rule.
    [[nodiscard]] static std::optional<Problem> problemOf(const Change& change) {
        test::GltfFiles::File file = test::GltfFiles::triangle();
        change(file);
        const std::optional<Failure> found = failure(test::GltfFiles::glb(file), "models/triangle.glb");
        return found ? std::optional(found->problem) : std::nullopt;
    }

    [[nodiscard]] static std::string messageOf(const Change& change) {
        test::GltfFiles::File file = test::GltfFiles::triangle();
        change(file);
        const std::optional<Failure> found = failure(test::GltfFiles::glb(file), "models/triangle.glb");
        return found ? found->message : std::string();
    }

    [[nodiscard]] static std::optional<Failure> readPackaged(std::string_view path, GltfLimits3D limits = {}) {
        static const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        return readPackaged(*files, path, limits);
    }

    [[nodiscard]] static std::optional<Failure> readPackaged(const io::Package& package, std::string_view path, GltfLimits3D limits) {
        try {
            static_cast<void>(GltfReader3D::read(package, path, limits));
        } catch (const GltfReadError3D& error) {
            return Failure{error.getProblem(), error.what()};
        }

        return std::nullopt;
    }

    // The problem of a test file of the package after a change, which a test expects to break one rule.
    [[nodiscard]] static std::optional<Problem> problemOfFile(std::string_view path, const Change& change) {
        const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        test::GltfFiles::File file = test::GltfFiles::unpack(files->readAsset(path));
        change(file);
        const std::optional<Failure> found = failure(test::GltfFiles::glb(file), path);
        return found ? std::optional(found->problem) : std::nullopt;
    }

    // Writes a float of the binary chunk at a byte offset.
    static void setFloat(test::GltfFiles::File& file, std::size_t offset, float value) {
        std::memcpy(file.binary.data() + offset, &value, sizeof(value));
    }
};

// The broken files of the tests each fail with the problem of their one mistake.
TEST_F(GltfReaderRules3DTest, RefusesEveryBrokenFile) {
    EXPECT_EQ(readPackaged("invalid/truncated.glb")->problem, Problem::GlbLength);
    EXPECT_EQ(readPackaged("invalid/wrong-magic.glb")->problem, Problem::NotGltf);
    EXPECT_EQ(readPackaged("invalid/wrong-length.glb")->problem, Problem::GlbLength);
    EXPECT_EQ(readPackaged("invalid/corrupt-json.gltf")->problem, Problem::InvalidJson);
    EXPECT_EQ(readPackaged("invalid/accessor-outside-buffer.gltf")->problem, Problem::AccessorOutOfRange);
    EXPECT_EQ(readPackaged("invalid/duplicate-sparse-index.gltf")->problem, Problem::InvalidSparseIndices);
    EXPECT_EQ(readPackaged("invalid/uri-parent.gltf")->problem, Problem::FileOutsidePackage);
    EXPECT_EQ(readPackaged("invalid/uri-absolute.gltf")->problem, Problem::FileOutsidePackage);
    EXPECT_EQ(readPackaged("invalid/uri-network.gltf")->problem, Problem::UriScheme);
    EXPECT_EQ(readPackaged("invalid/invalid-base64.gltf")->problem, Problem::InvalidUri);
    EXPECT_EQ(readPackaged("invalid/data-uri-too-large.gltf", {.maxDataUriBytes = 64})->problem, Problem::LimitExceeded);
    EXPECT_EQ(readPackaged("invalid/data-uri-too-large.gltf"), std::nullopt);
    EXPECT_EQ(readPackaged("missing.glb")->problem, Problem::MissingFile);
}

// The sentences of the failures name the file, the object in words and the rule, and say what to do.
TEST_F(GltfReaderRules3DTest, NamesTheFileTheObjectAndTheRule) {
    EXPECT_EQ(readPackaged("invalid/uri-parent.gltf")->message, "The glTF file \"invalid/uri-parent.gltf\" names the URI \"../../outside.bin\" of buffer 0, which leaves the content folder of the package. A glTF file reads only files inside its package, which it names by paths relative to itself, such as \"textures/wood.png\".");
    EXPECT_EQ(readPackaged("invalid/accessor-outside-buffer.gltf")->message, "The glTF file \"invalid/accessor-outside-buffer.gltf\" is not valid, since accessor 0 reads past the end of buffer view 1. Export the model again from the tool that made it, so it follows glTF 2.0.");
    EXPECT_EQ(messageOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["indices"] = 9; }), "The glTF file \"models/triangle.glb\" is not valid, since the key \"indices\" of primitive 0 of mesh 0 names accessor 9, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.");
    EXPECT_EQ(readPackaged("invalid/corrupt-json.gltf")->message.rfind("The file \"invalid/corrupt-json.gltf\" is not valid JSON. Check line ", 0), 0U);
}

// A GLB file has the magic, the version 2 and a length that matches, then the JSON chunk first and at most one binary chunk second, every chunk a multiple of four bytes.
TEST_F(GltfReaderRules3DTest, RefusesABrokenContainer) {
    const std::vector<std::uint8_t> valid = test::GltfFiles::glb(test::GltfFiles::triangle());
    // clang-format off
    const auto changed = [&valid](std::size_t offset, std::uint32_t value) {
        std::vector<std::uint8_t> bytes = valid;
        std::memcpy(bytes.data() + offset, &value, sizeof(value));
        return failure(bytes, "models/triangle.glb")->problem;
    };
    // clang-format on
    EXPECT_EQ(changed(4, 1), Problem::GlbHeader);
    EXPECT_EQ(changed(8, 16), Problem::GlbLength);
    EXPECT_EQ(changed(12, 6), Problem::GlbChunk);
    EXPECT_EQ(changed(16, 0x004E4942U), Problem::GlbChunk);
    EXPECT_EQ(failure(std::vector<std::uint8_t>(valid.begin(), valid.begin() + 10), "models/triangle.glb")->problem, Problem::GlbHeader);

    // A file may hold bytes past the length its header declares, which belong to no chunk.
    std::vector<std::uint8_t> longer = valid;
    longer.resize(longer.size() + 8, 0xAA);
    EXPECT_EQ(failure(longer, "models/triangle.glb"), std::nullopt);

    // Without a binary chunk, the first buffer has no bytes to take.
    test::GltfFiles::File file = test::GltfFiles::triangle();
    EXPECT_EQ(failure(test::GltfFiles::glb(file.document, {}), "models/triangle.glb")->problem, Problem::GlbMissingBinary);
    file.document["buffers"][0]["byteLength"] = file.binary.size() + 8;
    EXPECT_EQ(failure(test::GltfFiles::glb(file), "models/triangle.glb")->problem, Problem::ResourceTooShort);
}

// The text of a document is a JSON object of a known version, within the bounds of size and nesting.
TEST_F(GltfReaderRules3DTest, RefusesTextThatIsNotADocumentOfGltf2) {
    EXPECT_EQ(failure(test::TestFiles::bytes("PK\x03\x04"), "models/archive.gltf")->problem, Problem::NotGltf);
    EXPECT_EQ(failure(test::TestFiles::bytes("[1, 2]"), "models/list.gltf")->problem, Problem::NotGltf);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.0\"}"), "models/cut.gltf")->problem, Problem::InvalidJson);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.0\"}, \"extras\": " + std::string(200, '[') + std::string(200, ']') + "}"), "models/deep.gltf")->problem, Problem::InvalidJson);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.0\"}}"), "models/big.gltf", {.maxJsonBytes = 8})->problem, Problem::LimitExceeded);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.0\"}}"), "models/empty.gltf"), std::nullopt);
    EXPECT_EQ(failure(test::TestFiles::bytes("{}"), "models/empty.gltf")->problem, Problem::MissingProperty);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"1.0\"}}"), "models/old.gltf")->problem, Problem::UnsupportedVersion);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.0\", \"minVersion\": \"2.1\"}}"), "models/newer.gltf")->problem, Problem::InvalidValue);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.1\", \"minVersion\": \"2.1\"}}"), "models/newer.gltf")->problem, Problem::UnsupportedVersion);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"2.1\"}}"), "models/minor.gltf"), std::nullopt);
    EXPECT_EQ(failure(test::TestFiles::bytes("{\"asset\": {\"version\": \"two\"}}"), "models/words.gltf")->problem, Problem::InvalidValue);
}

// An extension that a file requires and the reader lacks fails with its name, AVIF images fail by their format, and an extension that the file only uses must be declared.
TEST_F(GltfReaderRules3DTest, RefusesExtensionsItCannotRead) {
    // clang-format off
    const auto requiring = [](std::string_view extension) {
        return [extension](test::GltfFiles::File& file) {
            file.document["extensionsUsed"] = {extension};
            file.document["extensionsRequired"] = {extension};
        };
    };
    // clang-format on
    EXPECT_EQ(messageOf(requiring("KHR_materials_pbrSpecularGlossiness")), "The glTF file \"models/triangle.glb\" requires the extension \"KHR_materials_pbrSpecularGlossiness\", which Haylen does not support. Export the model again without that extension.");
    EXPECT_EQ(problemOf(requiring("EXT_texture_avif")), Problem::UnsupportedImageFormat);
    EXPECT_EQ(problemOf(requiring("EXT_texture_webp")), std::nullopt);
    EXPECT_EQ(problemOf(requiring("KHR_texture_basisu")), std::nullopt);
    EXPECT_EQ(problemOf(requiring("KHR_mesh_quantization")), std::nullopt);
    EXPECT_EQ(problemOf(requiring("KHR_physics_rigid_bodies")), std::nullopt);
    EXPECT_EQ(problemOf(requiring("KHR_implicit_shapes")), std::nullopt);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["extensionsRequired"] = {"EXT_texture_webp"}; }), Problem::UndeclaredExtension);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["extensions"] = {{"VENDOR_thing", {}}}; }), Problem::UndeclaredExtension);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["extensionsUsed"] = {"VENDOR_thing", "VENDOR_thing"}; }), Problem::DuplicateElement);

    // An extension that the file only uses and the reader does not know stays as its JSON.
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"VENDOR_thing"};
    file.document["nodes"][0]["extensions"] = {{"VENDOR_thing", {{"speed", 3}}}};
    const GltfDocument3D document = GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb");
    EXPECT_EQ(document.nodes[0].extensions.at("VENDOR_thing").at("speed"), 3);
}

// Every value has the type, the range and the value of an enum that the specification gives it, whole numbers may carry a fraction of zero, and an index names an object the file has.
TEST_F(GltfReaderRules3DTest, RefusesValuesOfTheWrongTypeOrRange) {
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["count"] = "3"; }), Problem::WrongType);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["count"] = 2.5; }), Problem::WrongType);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][2]["count"] = 3.0; }), std::nullopt);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["count"] = 0; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["count"] = -3; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["componentType"] = 5124; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["type"] = "VEC5"; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][2]["normalized"] = true; }), Problem::AccessorFormat);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["normalized"] = true; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0].erase("type"); }), Problem::MissingProperty);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["mesh"] = 1; }), Problem::InvalidIndex);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["scene"] = 3; }), Problem::InvalidIndex);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"] = core::Json::array(); }), Problem::EmptyElement);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"] = {7}; }), Problem::WrongType);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["translation"] = {1, 2}; }), Problem::WrongType);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["translation"] = {1, 2, 1e39}; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["materials"] = {{{"alphaMode", "CLEAR"}}}; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["materials"] = {{{"pbrMetallicRoughness", {{"metallicFactor", 1.5}}}}}; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["materials"] = {{{"emissiveFactor", {1, 1}}}}; }), Problem::WrongType);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["samplers"] = {{{"magFilter", 9987}}}; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["samplers"] = {{{"wrapS", 1}}}; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["mode"] = 7; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["scenes"][0]["nodes"] = {0, 0}; }), Problem::DuplicateElement);
}

// Every object of the file counts against the limit of objects, the buffers against the limit of bytes and the tree of nodes against that of its depth, which keeps the code that walks a model within its stack.
TEST_F(GltfReaderRules3DTest, RefusesFilesBeyondItsLimits) {
    const std::vector<std::uint8_t> bytes = test::GltfFiles::glb(test::GltfFiles::triangle());
    EXPECT_EQ(failure(bytes, "models/triangle.glb", {.maxObjects = 8})->problem, Problem::LimitExceeded);
    EXPECT_EQ(failure(bytes, "models/triangle.glb", {.maxBufferBytes = 16})->problem, Problem::LimitExceeded);
    EXPECT_EQ(failure(bytes, "models/triangle.glb", {.maxJsonBytes = 64})->problem, Problem::LimitExceeded);

    test::GltfFiles::File nested = test::GltfFiles::triangle();
    nested.document["nodes"] = {{{"children", {1}}}, {{"children", {2}}}, {{"mesh", 0}}};
    EXPECT_FALSE(failure(test::GltfFiles::glb(nested), "models/nested.glb", {.maxNodeDepth = 3}));
    EXPECT_EQ(failure(test::GltfFiles::glb(nested), "models/nested.glb", {.maxNodeDepth = 2})->problem, Problem::LimitExceeded);

    // An accessor without a buffer view holds zeros, which still count against the bytes of a buffer when it is read.
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"].push_back({{"componentType", 5126}, {"count", 4000000000ULL}, {"type", "MAT4"}}); }), Problem::LimitExceeded);
}

// A few hundred bytes can ask for far more than the file holds, by accessors that hold zeros or lie over one another, by compressed data that several buffer views unpack, by triangles to pair up, by sets of joints and by a file named many times, so each of them counts against a limit that the sentence names with how to raise it.
TEST_F(GltfReaderRules3DTest, RefusesFilesThatMultiplyWhatTheyHold) {
    struct Case {
        std::string_view name;
        std::string_view limit;
        GltfLimits3D limits;
        Change change;
    };

    // clang-format off
    const auto repeat = [](core::Json& list, core::Json entry) {
        list.insert(list.end(), 100, entry);
    };
    const std::array cases{
        Case{"cube.glb", "maxValueBytes", {.maxValueBytes = 8192}, [repeat](test::GltfFiles::File& file) {
            repeat(file.document["accessors"], file.document["accessors"][0]);
        }},
        Case{"cube.glb", "maxValueBytes", {.maxValueBytes = 8192}, [repeat](test::GltfFiles::File& file) {
            repeat(file.document["accessors"], {{"componentType", 5126}, {"count", 24}, {"type", "VEC3"}});
        }},
        Case{"mesh-meshopt.glb", "maxValueBytes", {.maxValueBytes = 8192}, [repeat](test::GltfFiles::File& file) {
            repeat(file.document["bufferViews"], file.document["bufferViews"][0]);
        }},
        Case{"mesh-draco.glb", "maxValueBytes", {.maxValueBytes = 8192}, [](test::GltfFiles::File& file) {
            const core::Json view = file.document["bufferViews"][0];
            for (std::size_t copy = 1; copy <= 20; ++copy) {
                core::Json primitive = file.document["meshes"][0]["primitives"][0];
                primitive["extensions"]["KHR_draco_mesh_compression"]["bufferView"] = copy;
                file.document["bufferViews"].push_back(view);
                file.document["meshes"][0]["primitives"].push_back(primitive);
            }
        }},
        Case{"manifold.glb", "maxBufferBytes", {.maxBufferBytes = 8192}, [](test::GltfFiles::File& file) {
            const core::Json corners{{"componentType", 5123}, {"count", 3000}, {"type", "SCALAR"}};
            file.document["accessors"][6] = corners;
        }},
        Case{"character.glb", "maxJointSets", {}, [](test::GltfFiles::File& file) {
            core::Json& attributes = file.document["meshes"][0]["primitives"][0]["attributes"];
            for (std::size_t set = 1; set <= 32; ++set) {
                attributes["JOINTS_" + std::to_string(set)] = attributes["JOINTS_0"];
                attributes["WEIGHTS_" + std::to_string(set)] = attributes["WEIGHTS_0"];
            }
        }},
        Case{"wood.glb", "maxFileBytes", {.maxFileBytes = 1000}, [repeat](test::GltfFiles::File& file) {
            file.document["images"] = core::Json::array();
            repeat(file.document["images"], {{"uri", "wood.png"}});
        }},
    };
    // clang-format on

    const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
    const test::TemporaryDirectory folder;
    const std::vector<std::uint8_t> wood = test::TestFiles::pngImage(4, 4, 0x8B5A2BFF);
    ASSERT_LT(wood.size(), 500U);
    std::filesystem::create_directories(folder.getPath() / "content");
    test::TestFiles::write(folder.getPath() / "content" / "wood.png", wood);
    const std::unique_ptr<io::Package> package = io::Package::openDirectory(folder.getPath());
    for (const Case& found : cases) {
        test::GltfFiles::File file = found.limit == "maxFileBytes" ? test::GltfFiles::triangle() : test::GltfFiles::unpack(files->readAsset(found.name));
        EXPECT_EQ(failure(test::GltfFiles::glb(file), found.name, found.limits), std::nullopt) << found.name;
        found.change(file);
        test::TestFiles::write(folder.getPath() / "content" / found.name, test::GltfFiles::glb(file));
        const std::optional<Failure> refused = readPackaged(*package, found.name, found.limits);
        ASSERT_TRUE(refused) << found.name;
        EXPECT_EQ(refused->problem, Problem::LimitExceeded) << refused->message;
        EXPECT_NE(refused->message.find("or raise \"" + std::string(found.limit) + "\" in the limits that it reads with."), std::string::npos) << refused->message;
    }
}

// The primitives of a mesh that share the vertices of one set of accessors, as many exporters write them, count those values once.
TEST_F(GltfReaderRules3DTest, CountsTheValuesThatPrimitivesShareOnce) {
    const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
    test::GltfFiles::File file = test::GltfFiles::unpack(files->readAsset("character.glb"));
    GltfLimits3D limits;
    while (failure(test::GltfFiles::glb(file), "character.glb", {.maxValueBytes = limits.maxValueBytes / 2}) == std::nullopt) {
        limits.maxValueBytes /= 2;
    }

    core::Json& primitives = file.document["meshes"][0]["primitives"];
    primitives.insert(primitives.end(), 100, core::Json(primitives[0]));
    EXPECT_EQ(failure(test::GltfFiles::glb(file), "character.glb", limits), std::nullopt);
}

// Resources lie inside the package: bytes in memory name no file beside them, and URIs hold no scheme, no absolute path and no way out of the content folder.
TEST_F(GltfReaderRules3DTest, RefusesResourcesOutsideThePackage) {
    // clang-format off
    const auto withUri = [](std::string uri) {
        return [uri](test::GltfFiles::File& file) {
            file.document["images"] = {{{"uri", uri}}};
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(withUri("textures/wood.png")), Problem::FileOutsideDocument);
    EXPECT_EQ(problemOf(withUri("http://example.com/wood.png")), Problem::UriScheme);
    EXPECT_EQ(problemOf(withUri("file:///wood.png")), Problem::UriScheme);
    EXPECT_EQ(problemOf(withUri("data:image/png;base64")), Problem::InvalidUri);
    EXPECT_EQ(problemOf(withUri("data:image/png;base64,====")), Problem::InvalidUri);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["buffers"].push_back({{"byteLength", 4}, {"uri", "data:text/plain;base64,AAAAAA=="}}); }), Problem::InvalidUri);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["buffers"].push_back({{"byteLength", 8}, {"uri", "data:application/octet-stream;base64,AAAAAA=="}}); }), Problem::ResourceTooShort);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["buffers"].push_back({{"byteLength", 4}, {"uri", "data:application/gltf-buffer,%00%01%02%03"}}); }), std::nullopt);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["buffers"].push_back({{"byteLength", 4}}); }), Problem::MissingProperty);
}

// Images name their format when they lie in a buffer view, that format matches their bytes, and a texture of the core takes only PNG and JPEG images.
TEST_F(GltfReaderRules3DTest, RefusesImagesOfTheWrongFormat) {
    // clang-format off
    const auto withImage = [](core::Json image) {
        return [image](test::GltfFiles::File& file) {
            const std::uint32_t offset = test::GltfFiles::append(file.binary, std::array<float, 2>{0.0F, 0.0F});
            std::memcpy(file.binary.data() + offset, "\x89PNG\r\n\x1A\n", 8);
            file.document["buffers"][0]["byteLength"] = file.binary.size();
            file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", 8}});
            core::Json entry = image;
            entry["bufferView"] = 3;
            file.document["images"] = core::Json::array({entry});
            file.document["textures"] = {{{"source", 0}}};
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(withImage({{"mimeType", "image/png"}})), std::nullopt);
    EXPECT_EQ(problemOf(withImage(core::Json::object())), Problem::MissingProperty);
    EXPECT_EQ(problemOf(withImage({{"mimeType", "image/jpeg"}})), Problem::InvalidImage);
    EXPECT_EQ(problemOf(withImage({{"mimeType", "image/webp"}})), Problem::InvalidImage);
    EXPECT_EQ(problemOf(withImage({{"mimeType", "image/ktx2"}})), Problem::InvalidImage);
    EXPECT_EQ(problemOf(withImage({{"mimeType", "image/png"}, {"uri", "data:image/png;base64,AAAA"}})), Problem::InvalidValue);

    // A buffer view that an image takes as a whole holds no vertices.
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0].erase("target"); file.document["images"] = core::Json::array({{{"bufferView", 0}, {"mimeType", "image/png"}}}); }),
              // clang-format on
              Problem::UsageConflict);
}

// Buffer views lie inside their buffers with a stride that is a multiple of four from 4 to 252, accessors lie inside their buffer views on the boundaries of their components, and a buffer view holds one kind of data.
TEST_F(GltfReaderRules3DTest, RefusesBrokenLinksBetweenBuffersViewsAndAccessors) {
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0]["byteLength"] = 400; }), Problem::BufferViewOutOfRange);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0]["byteOffset"] = 1ULL << 62U; }), Problem::BufferViewOutOfRange);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0]["byteStride"] = 6; }), Problem::InvalidByteStride);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0]["byteStride"] = 256; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0]["byteStride"] = 8; }), Problem::InvalidByteStride);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["byteOffset"] = 2; }), Problem::Misaligned);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["count"] = 4; }), Problem::AccessorOutOfRange);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["count"] = 1ULL << 40U; }), Problem::LimitExceeded);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][1].erase("bufferView"); file.document["accessors"][1]["byteOffset"] = 0; }),
              Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][2]["byteStride"] = 4; file.document["accessors"][2]["count"] = 2; file.document["meshes"][0]["primitives"][0]["mode"] = 0; }),
              Problem::InvalidByteStride);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][2]["target"] = 34962; }), Problem::UsageConflict);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["bufferViews"][0]["target"] = 34963; }), Problem::UsageConflict);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][1]["bufferView"] = 0; }), Problem::InvalidByteStride);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][2]["bufferView"] = 0; }), Problem::UsageConflict);
    // clang-format on
}

// Attributes take the formats of their semantics, follow the names of glTF or start with an underscore, number their sets without a gap, pair joints with weights and hold one count of vertices, and indices are unsigned scalars.
TEST_F(GltfReaderRules3DTest, RefusesAttributesThatBreakTheirRules) {
    // clang-format off
    const auto attribute = [](std::string name, std::size_t accessor) {
        return [name, accessor](test::GltfFiles::File& file) {
            file.document["meshes"][0]["primitives"][0]["attributes"][name] = accessor;
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(attribute("TEXCOORD_0", 1)), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(attribute("TEXCOORD_01", 1)), Problem::InvalidAttribute);
    EXPECT_EQ(problemOf(attribute("COLOUR_0", 1)), Problem::InvalidAttribute);
    EXPECT_EQ(problemOf(attribute("COLOR_1", 1)), Problem::InvalidAttribute);
    EXPECT_EQ(problemOf(attribute("COLOR_0", 1)), std::nullopt);
    EXPECT_EQ(problemOf(attribute("_DATA", 1)), std::nullopt);
    EXPECT_EQ(problemOf(attribute("_DATA", 2)), Problem::Misaligned);
    EXPECT_EQ(problemOf(attribute("NORMAL", 2)), Problem::AccessorFormat);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0].erase("min"); }), Problem::MissingProperty);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][1]["count"] = 2; }), Problem::AttributeCount);
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][2]["type"] = "VEC2"; file.document["accessors"][2]["count"] = 1; }),
              // clang-format on
              Problem::AccessorFormat);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["attributes"] = core::Json::object(); }), Problem::EmptyElement);
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["materials"] = {{{"normalTexture", {{"index", 0}, {"texCoord", 1}}}}}; file.document["textures"] = core::Json::array({core::Json::object()}); file.document["meshes"][0]["primitives"][0]["material"] = 0; }),
              // clang-format on
              Problem::InvalidAttribute);
}

// The set of coordinates of `KHR_texture_transform` takes the place of the set of its texture, so a primitive holds the set of the transform and may lack the other.
TEST_F(GltfReaderRules3DTest, NeedsTheCoordinatesThatTheTransformOfATextureNames) {
    // clang-format off
    const auto read = [](int set, int transformed) {
        return problemOfFile("textured-materials.glb", [set, transformed](test::GltfFiles::File& file) {
            file.document["extensionsUsed"] = {"KHR_texture_transform"};
            file.document["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"] = {{"index", 0}, {"texCoord", set}, {"extensions", {{"KHR_texture_transform", {{"texCoord", transformed}}}}}};
        });
    };
    // clang-format on
    EXPECT_EQ(read(1, 0), std::nullopt);
    EXPECT_EQ(read(0, 1), Problem::InvalidAttribute);
}

// The textures of the extensions of a material read at sets of texture coordinates as those of its core do, so a mesh without the set is refused.
TEST_F(GltfReaderRules3DTest, NeedsTheCoordinatesOfTheTexturesOfMaterialExtensions) {
    // clang-format off
    const std::vector<std::pair<std::string, std::string>> textures{
        {"KHR_materials_anisotropy", "anisotropyTexture"},
        {"KHR_materials_clearcoat", "clearcoatTexture"},
        {"KHR_materials_clearcoat", "clearcoatRoughnessTexture"},
        {"KHR_materials_clearcoat", "clearcoatNormalTexture"},
        {"KHR_materials_diffuse_transmission", "diffuseTransmissionTexture"},
        {"KHR_materials_diffuse_transmission", "diffuseTransmissionColorTexture"},
        {"KHR_materials_iridescence", "iridescenceTexture"},
        {"KHR_materials_iridescence", "iridescenceThicknessTexture"},
        {"KHR_materials_retroreflection", "retroreflectionTexture"},
        {"KHR_materials_scatter", "scatterStrengthTexture"},
        {"KHR_materials_scatter", "multiscatterColorTexture"},
        {"KHR_materials_sheen", "sheenColorTexture"},
        {"KHR_materials_sheen", "sheenRoughnessTexture"},
        {"KHR_materials_specular", "specularTexture"},
        {"KHR_materials_specular", "specularColorTexture"},
        {"KHR_materials_transmission", "transmissionTexture"},
        {"KHR_materials_volume", "thicknessTexture"},
    };
    const auto read = [](const std::string& extension, const std::string& texture, int set) {
        return problemOfFile("textured-materials.glb", [&](test::GltfFiles::File& file) {
            file.document["extensionsUsed"] = {extension};
            file.document["materials"][0]["extensions"] = {{extension, {{texture, {{"index", 0}, {"texCoord", set}}}}}};
        });
    };
    // clang-format on
    for (const auto& [extension, texture] : textures) {
        EXPECT_EQ(read(extension, texture, 0), std::nullopt) << texture;
        EXPECT_EQ(read(extension, texture, 1), Problem::InvalidAttribute) << texture;
    }
}

// The compressed streams of meshoptimizer obey the rules of their extensions, the fallback buffer holds only what streams decode into, and the attributes take the formats of `KHR_mesh_quantization` only in a file that uses it.
TEST_F(GltfReaderRules3DTest, RefusesStreamsOfMeshoptimizerThatBreakTheirRules) {
    // clang-format off
    const auto stream = [](std::size_t view, std::string key, core::Json value) {
        return [view, key, value](test::GltfFiles::File& file) {
            file.document["bufferViews"][view]["extensions"]["EXT_meshopt_compression"][key] = value;
        };
    };
    // clang-format on
    const auto meshopt = [](const Change& change) { return problemOfFile("mesh-meshopt.glb", change); };
    EXPECT_EQ(meshopt([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(meshopt(stream(0, "byteStride", 16)), Problem::InvalidByteStride);
    EXPECT_EQ(meshopt(stream(0, "count", 23)), Problem::CompressedData);
    EXPECT_EQ(meshopt(stream(0, "byteLength", 8)), Problem::CompressedData);
    EXPECT_EQ(meshopt(stream(0, "buffer", 1)), Problem::UsageConflict);
    EXPECT_EQ(meshopt(stream(0, "mode", "STRIP")), Problem::InvalidValue);
    EXPECT_EQ(meshopt(stream(1, "filter", "QUATERNION")), Problem::InvalidValue);
    EXPECT_EQ(meshopt(stream(1, "filter", "COLOR")), Problem::InvalidValue);
    EXPECT_EQ(meshopt(stream(3, "mode", "ATTRIBUTES")), Problem::InvalidByteStride);
    EXPECT_EQ(meshopt([](test::GltfFiles::File& file) { file.document["bufferViews"][2].erase("extensions"); }), Problem::UsageConflict);
    EXPECT_EQ(meshopt([](test::GltfFiles::File& file) { file.binary[file.document["bufferViews"][0]["extensions"]["EXT_meshopt_compression"]["byteOffset"].get<std::size_t>()] = 0xA1; }), Problem::CompressedData);
    // clang-format off
    const auto withoutQuantization = [](test::GltfFiles::File& file) {
        file.document["extensionsUsed"] = {"EXT_meshopt_compression"};
        file.document["extensionsRequired"] = {"EXT_meshopt_compression"};
    };
    // clang-format on
    EXPECT_EQ(meshopt(withoutQuantization), Problem::AccessorFormat);
}

// The copies of `EXT_mesh_gpu_instancing` belong to a node with a mesh, take the formats of the transforms of nodes and the names that the extension or the app gives, give one element for each copy in every attribute and turn by unit quaternions.
TEST_F(GltfReaderRules3DTest, RefusesCopiesThatBreakTheirRules) {
    const auto copies = [](const Change& change) { return problemOfFile("instancing.glb", change); };
    // clang-format off
    const auto attributes = [](test::GltfFiles::File& file) -> core::Json& {
        return file.document["nodes"][0]["extensions"]["EXT_mesh_gpu_instancing"]["attributes"];
    };
    const auto turnFirstCopy = [attributes](test::GltfFiles::File& file) {
        const core::Json& accessor = file.document["accessors"][attributes(file)["ROTATION"].get<std::size_t>()];
        const std::size_t offset = file.document["bufferViews"][accessor["bufferView"].get<std::size_t>()]["byteOffset"].get<std::size_t>();
        const std::int16_t half = 16000;
        std::memcpy(file.binary.data() + offset + 6, &half, sizeof(half));
    };
    // clang-format on
    EXPECT_EQ(copies([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(copies([](test::GltfFiles::File& file) { file.document["nodes"][0].erase("mesh"); }), Problem::InvalidValue);
    EXPECT_EQ(copies([attributes](test::GltfFiles::File& file) { attributes(file) = core::Json::object(); }), Problem::EmptyElement);
    EXPECT_EQ(copies([attributes](test::GltfFiles::File& file) { attributes(file)["COLOR"] = attributes(file)["_ID"]; }), Problem::InvalidAttribute);
    EXPECT_EQ(copies([attributes](test::GltfFiles::File& file) { attributes(file)["TRANSLATION"] = attributes(file)["ROTATION"]; }), Problem::AccessorFormat);
    EXPECT_EQ(copies([attributes](test::GltfFiles::File& file) { file.document["accessors"][attributes(file)["SCALE"].get<std::size_t>()]["count"] = 2; }), Problem::AttributeCount);
    EXPECT_EQ(copies(turnFirstCopy), Problem::NotUnit);
}

// A grid of light probes holds nine colors for each probe, and the faces of a reflection probe are six images.
TEST_F(GltfReaderRules3DTest, RefusesProbesThatBreakTheirRules) {
    // clang-format off
    const auto grid = [](std::size_t colors) {
        return [colors](test::GltfFiles::File& file) {
            const std::vector<float> light(colors * 3);
            const std::size_t accessor = test::GltfFiles::addAccessor(file, light, "VEC3", colors);
            file.document["extensionsUsed"] = {"HAYLEN_light_probes"};
            file.document["nodes"][0]["extensions"]["HAYLEN_light_probes"] = {{"size", {1.0, 1.0, 1.0}}, {"counts", {2, 2, 2}}, {"harmonics", accessor}};
        };
    };
    const auto withoutImages = [](test::GltfFiles::File& file) {
        file.document["extensionsUsed"] = {"HAYLEN_reflection_probe"};
        file.document["nodes"][0]["extensions"]["HAYLEN_reflection_probe"] = {{"size", {1.0, 1.0, 1.0}}, {"resolution", 16}, {"faces", {0, 1, 2, 3, 4, 5}}};
    };
    // clang-format on
    EXPECT_EQ(problemOf(grid(72)), std::nullopt);
    EXPECT_EQ(problemOf(grid(71)), Problem::AttributeCount);
    EXPECT_EQ(problemOf(withoutImages), Problem::InvalidIndex);
}

// Doubles come only from a file that requires `KHR_accessor_float64`, are never normalized and go only where floats go.
TEST_F(GltfReaderRules3DTest, RefusesDoublesThatBreakTheirRules) {
    const auto doubles = [](const Change& change) { return problemOfFile("float64.glb", change); };
    EXPECT_EQ(doubles([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(doubles([](test::GltfFiles::File& file) { file.document.erase("extensionsRequired"); }), Problem::UndeclaredExtension);
    EXPECT_EQ(doubles([](test::GltfFiles::File& file) { file.document["accessors"][0]["normalized"] = true; }), Problem::InvalidValue);
    EXPECT_EQ(doubles([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["indices"] = 3; }), Problem::AccessorFormat);
    EXPECT_EQ(doubles([](test::GltfFiles::File& file) { file.document["accessors"][0]["max"][0] = 6378138.0; }), Problem::BoundsMismatch);
}

// The levels of `MSFT_lod` name other objects of the same list.
TEST_F(GltfReaderRules3DTest, RefusesLevelsOfDetailThatBreakTheirRules) {
    const auto levels = [](const Change& change) { return problemOfFile("lod.glb", change); };
    EXPECT_EQ(levels([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(levels([](test::GltfFiles::File& file) { file.document["nodes"][0]["extensions"]["MSFT_lod"]["ids"] = core::Json::array({0, 2}); }), Problem::InvalidValue);
    EXPECT_EQ(levels([](test::GltfFiles::File& file) { file.document["nodes"][0]["extensions"]["MSFT_lod"].erase("ids"); }), Problem::MissingProperty);
    EXPECT_EQ(levels([](test::GltfFiles::File& file) { file.document["materials"][0]["extensions"]["MSFT_lod"]["ids"] = core::Json::array({3}); }), Problem::InvalidIndex);
}

// A manifold draws closed triangles over the positions of its mesh alone, and its merges come in pairs that join vertices at one position into its indices.
TEST_F(GltfReaderRules3DTest, RefusesManifoldsThatBreakTheirRules) {
    const auto solids = [](const Change& change) { return problemOfFile("manifold.glb", change); };
    // clang-format off
    const auto manifold = [](test::GltfFiles::File& file) -> core::Json& {
        return file.document["meshes"][0]["extensions"]["EXT_mesh_manifold"];
    };
    const auto unmerged = [manifold](test::GltfFiles::File& file) {
        file.document["accessors"][manifold(file)["manifoldPrimitive"]["indices"].get<std::size_t>()].erase("sparse");
        manifold(file).erase("mergeIndices");
        manifold(file).erase("mergeValues");
    };
    const auto withoutPositions = [manifold](test::GltfFiles::File& file) {
        const core::Json normals{{"NORMAL", 1}};
        file.document["meshes"][0]["primitives"][0]["attributes"] = normals;
        file.document["meshes"][0]["primitives"][1]["attributes"] = normals;
        manifold(file)["manifoldPrimitive"]["attributes"] = normals;
    };
    // clang-format on
    EXPECT_EQ(solids([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(solids([manifold](test::GltfFiles::File& file) { manifold(file)["manifoldPrimitive"]["attributes"]["NORMAL"] = 1; }), Problem::InvalidAttribute);
    EXPECT_EQ(solids([manifold](test::GltfFiles::File& file) { manifold(file)["manifoldPrimitive"]["material"] = 0; }), Problem::InvalidValue);
    EXPECT_EQ(solids([manifold](test::GltfFiles::File& file) { manifold(file).erase("mergeValues"); }), Problem::MissingProperty);
    EXPECT_EQ(solids([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][1]["attributes"]["NORMAL"] = 0; }), Problem::InvalidAttribute);
    EXPECT_EQ(solids([manifold](test::GltfFiles::File& file) { manifold(file)["mergeIndices"] = manifold(file)["mergeValues"]; }), Problem::InvalidValue);
    EXPECT_EQ(solids([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][1]["attributes"].erase("POSITION"); }), Problem::InvalidAttribute);
    EXPECT_EQ(solids(withoutPositions), Problem::InvalidAttribute);
    EXPECT_EQ(solids(unmerged), Problem::NotManifold);
}

// An image-based light gives a unit rotation, nine colors of harmonics, a side of a power of two and levels of six PNG or JPEG faces, and a scene names a light of the document.
TEST_F(GltfReaderRules3DTest, RefusesImageLightsThatBreakTheirRules) {
    const auto lights = [](const Change& change) { return problemOfFile("image-light.glb", change); };
    // clang-format off
    const auto light = [](test::GltfFiles::File& file) -> core::Json& {
        return file.document["extensions"]["EXT_lights_image_based"]["lights"][0];
    };
    // clang-format on
    EXPECT_EQ(lights([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(lights([light](test::GltfFiles::File& file) { light(file)["specularImageSize"] = 12; }), Problem::InvalidValue);
    EXPECT_EQ(lights([light](test::GltfFiles::File& file) { light(file)["irradianceCoefficients"].erase(0); }), Problem::WrongType);
    EXPECT_EQ(lights([light](test::GltfFiles::File& file) { light(file)["specularImages"][1].erase(0); }), Problem::WrongType);
    EXPECT_EQ(lights([light](test::GltfFiles::File& file) { light(file)["specularImages"][0][0] = 40; }), Problem::InvalidIndex);
    EXPECT_EQ(lights([light](test::GltfFiles::File& file) { light(file)["rotation"] = core::Json::array({0.0, 0.5, 0.0, 0.5}); }), Problem::NotUnit);
    EXPECT_EQ(lights([light](test::GltfFiles::File& file) { light(file).erase("specularImages"); }), Problem::MissingProperty);
    EXPECT_EQ(lights([](test::GltfFiles::File& file) { file.document["scenes"][0]["extensions"]["EXT_lights_image_based"]["light"] = 1; }), Problem::InvalidIndex);
}

// A light profile lies in exactly one of a buffer view and a URI with the media type of an IES file, a buffer view names that type, and a node names a profile of the document with a multiplier of 0 or more and a color within 0 and 1.
TEST_F(GltfReaderRules3DTest, RefusesLightProfilesThatBreakTheirRules) {
    const auto profiles = [](const Change& change) { return problemOfFile("light-profile.glb", change); };
    // clang-format off
    const auto profile = [](test::GltfFiles::File& file, std::size_t index) -> core::Json& {
        return file.document["extensions"]["EXT_lights_ies"]["lights"][index];
    };
    const auto lamp = [](test::GltfFiles::File& file) -> core::Json& {
        return file.document["nodes"][0]["extensions"]["EXT_lights_ies"];
    };
    // clang-format on
    EXPECT_EQ(profiles([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(profiles([profile](test::GltfFiles::File& file) { profile(file, 0)["mimeType"] = "text/plain"; }), Problem::InvalidValue);
    EXPECT_EQ(profiles([profile](test::GltfFiles::File& file) { profile(file, 0).erase("mimeType"); }), Problem::MissingProperty);
    EXPECT_EQ(profiles([profile](test::GltfFiles::File& file) { profile(file, 1)["bufferView"] = 0; }), Problem::InvalidValue);
    EXPECT_EQ(profiles([profile](test::GltfFiles::File& file) { profile(file, 1)["mimeType"] = "image/png"; }), Problem::InvalidValue);
    EXPECT_EQ(profiles([lamp](test::GltfFiles::File& file) { lamp(file)["light"] = 2; }), Problem::InvalidIndex);
    EXPECT_EQ(profiles([lamp](test::GltfFiles::File& file) { lamp(file).erase("light"); }), Problem::MissingProperty);
    EXPECT_EQ(profiles([lamp](test::GltfFiles::File& file) { lamp(file)["multiplier"] = -1; }), Problem::InvalidValue);
    EXPECT_EQ(profiles([lamp](test::GltfFiles::File& file) { lamp(file)["color"] = core::Json::array({1.0, 2.0, 0.0}); }), Problem::InvalidValue);
}

// A video lies in exactly one of a buffer view and a URI with the media type of a video, and a texture names a video of the document with a playhead of 0 or more, which a pointer of an animation reaches only in a texture that has one.
TEST_F(GltfReaderRules3DTest, RefusesVideosThatBreakTheirRules) {
    const auto videos = [](const Change& change) { return problemOfFile("texture-video.glb", change); };
    // clang-format off
    const auto video = [](test::GltfFiles::File& file) -> core::Json& {
        return file.document["extensions"]["KHR_texture_video"]["videos"][1];
    };
    const auto panel = [](test::GltfFiles::File& file) -> core::Json& {
        return file.document["textures"][1]["extensions"]["KHR_texture_video"];
    };
    // clang-format on
    EXPECT_EQ(videos([](test::GltfFiles::File&) {}), std::nullopt);
    EXPECT_EQ(videos([video](test::GltfFiles::File& file) { video(file)["mimeType"] = "image/png"; }), Problem::InvalidValue);
    EXPECT_EQ(videos([video](test::GltfFiles::File& file) { video(file).erase("mimeType"); }), Problem::MissingProperty);
    EXPECT_EQ(videos([video](test::GltfFiles::File& file) { video(file)["uri"] = "data:video/mp4;base64,AAAA"; }), Problem::InvalidValue);
    EXPECT_EQ(videos([panel](test::GltfFiles::File& file) { panel(file)["source"] = 2; }), Problem::InvalidIndex);
    EXPECT_EQ(videos([panel](test::GltfFiles::File& file) { panel(file)["playhead"] = -1; }), Problem::InvalidValue);
    EXPECT_EQ(videos([](test::GltfFiles::File& file) { file.document["textures"][1].erase("extensions"); }), Problem::AnimationTarget);
}

// The Draco data of a primitive gives every attribute it names with the count of vertices and indices of the accessors, and a primitive that it compresses draws triangles.
TEST_F(GltfReaderRules3DTest, RefusesMeshesOfDracoThatBreakTheirRules) {
    // clang-format off
    const auto primitive = [](std::function<void(core::Json&)> change) {
        return [change](test::GltfFiles::File& file) {
            change(file.document["meshes"][0]["primitives"][0]);
        };
    };
    // clang-format on
    const auto draco = [](const Change& change) { return problemOfFile("mesh-draco.glb", change); };
    EXPECT_EQ(draco(primitive([](core::Json& found) { found["extensions"]["KHR_draco_mesh_compression"]["attributes"]["NORMAL"] = 7; })), Problem::CompressedData);
    EXPECT_EQ(draco(primitive([](core::Json& found) { found["extensions"]["KHR_draco_mesh_compression"]["attributes"]["COLOR_0"] = 1; })), Problem::InvalidAttribute);
    EXPECT_EQ(draco(primitive([](core::Json& found) { found["mode"] = 0; })), Problem::InvalidValue);
    EXPECT_EQ(draco(primitive([](core::Json& found) { found.erase("indices"); })), Problem::MissingProperty);
    EXPECT_EQ(draco([](test::GltfFiles::File& file) { file.document["accessors"][3]["count"] = 33; }), Problem::CompressedData);
    EXPECT_EQ(draco([](test::GltfFiles::File& file) { std::ranges::fill(file.binary, std::uint8_t{0}); }), Problem::CompressedData);
}

// A few bytes of Draco data can name billions of vertices or triangles, or attributes that no accessor takes, so the reader refuses them before it makes room for what they name.
TEST_F(GltfReaderRules3DTest, RefusesDracoDataThatAsksForMoreThanItsFileHolds) {
    // The data starts with its name, version 2.2, the kind of a mesh, the method and two bytes of flags. The sequential method then counts triangles and vertices, and the edgebreaker method vertices and triangles after a byte of its traversal.
    const std::vector<std::uint8_t> vertices{'D', 'R', 'A', 'C', 'O', 2, 2, 1, 0, 0, 0, 12, 0xFF, 0xFF, 0xFF, 0xFF, 0x0F};
    const std::vector<std::uint8_t> triangles{'D', 'R', 'A', 'C', 'O', 2, 2, 1, 1, 0, 0, 0, 0x80, 0x80, 0x80, 0x80, 0x01, 0x80, 0x80, 0x80, 0x80, 0x01};

    // The triangles all name the first vertex, and each attribute has 255 components of eight bytes for each of the 24 vertices of the cube.
    constexpr std::uint8_t kAttributes = 100;
    std::vector<std::uint8_t> attributes{'D', 'R', 'A', 'C', 'O', 2, 2, 1, 0, 0, 0, 12, 24, 1};
    attributes.insert(attributes.end(), 36, 0);
    attributes.insert(attributes.end(), {1, kAttributes});
    for (std::uint8_t id = 0; id < kAttributes; ++id) {
        attributes.insert(attributes.end(), {4, 10, 255, 0, id});
    }

    attributes.insert(attributes.end(), 1024, 0);
    // clang-format off
    const auto read = [](const std::vector<std::uint8_t>& data) {
        const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        test::GltfFiles::File file = test::GltfFiles::unpack(files->readAsset("mesh-draco.glb"));
        const std::size_t view = file.document["bufferViews"].size();
        file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", file.binary.size()}, {"byteLength", data.size()}});
        file.document["meshes"][0]["primitives"][0]["extensions"]["KHR_draco_mesh_compression"]["bufferView"] = view;
        file.binary.insert(file.binary.end(), data.begin(), data.end());
        file.document["buffers"][0]["byteLength"] = file.binary.size();
        const std::vector<std::uint8_t> bytes = test::GltfFiles::glb(file);
        const test::AllocationTracker allocations;
        const std::optional<Failure> found = failure(bytes, "cube.glb", {.maxBufferBytes = std::uint64_t{1} << 20U});
        EXPECT_LT(allocations.getLargest(), std::size_t{1} << 20U);
        return found ? found->message : std::string();
    };
    // clang-format on
    EXPECT_NE(read(vertices).find("gives more triangles or vertices than the accessors of its primitives hold"), std::string::npos) << read(vertices);
    EXPECT_NE(read(triangles).find("gives more triangles or vertices than the accessors of its primitives hold"), std::string::npos) << read(triangles);
    EXPECT_NE(read(attributes).find("whose attributes decode into too many bytes, past the limit \"maxBufferBytes\" of 1048576"), std::string::npos) << read(attributes);
}

// The bounds of compressed data tell of the values that the file was made from, which the compression rounds.
TEST_F(GltfReaderRules3DTest, TakesTheBoundsOfCompressedMeshesThatDifferFromTheirDecodedData) {
    for (const std::string_view path : {"mesh-draco.glb", "mesh-meshopt.glb"}) {
        EXPECT_EQ(problemOfFile(path, [](test::GltfFiles::File& file) { file.document["accessors"][0]["max"][0] = 0.51; }), std::nullopt) << path;
    }
}

// The count of vertices fits the mode that joins them.
TEST_F(GltfReaderRules3DTest, RefusesVertexCountsThatTheModeCannotJoin) {
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["mode"] = 1; }), Problem::VertexCount);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["mode"] = 6; }), std::nullopt);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["mode"] = 0; }), std::nullopt);
}

// Morph targets move attributes the primitive has, every primitive of a mesh holds as many, and default and node weights give one weight for each.
TEST_F(GltfReaderRules3DTest, RefusesMorphTargetsAndWeightsThatDoNotMatch) {
    // clang-format off
    const auto target = [](core::Json targets) {
        return [targets](test::GltfFiles::File& file) {
            file.document["meshes"][0]["primitives"][0]["targets"] = targets;
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(target({{{"NORMAL", 1}}})), std::nullopt);
    EXPECT_EQ(problemOf(target({{{"POSITION", 1}}})), Problem::MissingProperty);
    EXPECT_EQ(problemOf(target({{{"TANGENT", 1}}})), Problem::MorphTargets);
    EXPECT_EQ(problemOf(target({{{"POSITION", 2}}})), Problem::AccessorFormat);
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["targets"] = {{{"NORMAL", 1}}}; file.document["meshes"][0]["weights"] = {0.5, 0.5}; }),
              // clang-format on
              Problem::WeightsCount);
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"][0]["targets"] = {{{"NORMAL", 1}}}; file.document["nodes"][0]["weights"] = {0.5, 0.5}; }),
              // clang-format on
              Problem::WeightsCount);
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["meshes"][0]["primitives"].push_back(file.document["meshes"][0]["primitives"][0]); file.document["meshes"][0]["primitives"][0]["targets"] = {{{"NORMAL", 1}}, {{"NORMAL", 1}}}; file.document["meshes"][0]["primitives"][1]["targets"] = {{{"NORMAL", 1}}}; }),
              // clang-format on
              Problem::MorphTargets);
}

// Nodes form trees: a node has one parent at most, is never its own ancestor and roots a scene only when it has no parent, and a node gives a matrix or translation, rotation and scale, never both, with a rotation of unit length and a matrix that splits into them.
TEST_F(GltfReaderRules3DTest, RefusesNodesThatBreakTheHierarchy) {
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"] = {{{"children", {1}}}, {{"mesh", 0}}}; file.document["scenes"] = {{{"nodes", {1}}}}; }),
              Problem::SceneRoot);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"] = {{{"children", {1}}}, {{"children", {0}}}}; file.document.erase("scenes"); file.document.erase("scene"); }),
              Problem::NodeCycle);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"] = {{{"children", {0}}}}; file.document.erase("scenes"); file.document.erase("scene"); }),
              Problem::NodeCycle);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"] = {{{"children", {2}}}, {{"children", {2}}}, core::Json::object()}; file.document["scenes"] = {{{"nodes", {0, 1}}}}; }),
              Problem::NodeParent);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["matrix"] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; file.document["nodes"][0]["scale"] = {1, 1, 1}; }),
              Problem::NodeTransform);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["matrix"] = {1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }), Problem::NodeTransform);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["matrix"] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0.5, 0, 0, 0, 1}; }), Problem::NodeTransform);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["matrix"] = {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}; }), Problem::NodeTransform);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["matrix"] = {2, 0, 0, 0, 0, 2, 0, 0, 0, 0, -2, 0, 5, 6, 7, 1}; }), std::nullopt);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["rotation"] = {0, 0, 0, 0.9}; }), Problem::NotUnit);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["rotation"] = {0, 0, 0, 1.5}; }), Problem::InvalidValue);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["nodes"][0]["skin"] = 0; file.document["nodes"][0].erase("mesh"); file.document["skins"] = {{{"joints", {0}}}}; }),
              Problem::SkinMesh);
    // clang-format on
}

// A skin names unique joints of one hierarchy, a skeleton that is their ancestor, inverse bind matrices of four by four floats for every joint, and bends only meshes with joints and weights.
TEST_F(GltfReaderRules3DTest, RefusesSkinsThatBreakTheirRules) {
    // clang-format off
    const auto skinned = [](core::Json skin, core::Json nodes) {
        return [skin, nodes](test::GltfFiles::File& file) {
            file.document["nodes"] = nodes;
            file.document["skins"] = core::Json::array({skin});
            file.document["scenes"] = {{{"nodes", {0}}}};
        };
    };
    // clang-format on
    const core::Json pair = {{{"children", {1, 2}}}, core::Json::object(), core::Json::object()};
    EXPECT_EQ(problemOf(skinned({{"joints", {1, 1}}}, pair)), Problem::DuplicateElement);
    EXPECT_EQ(problemOf(skinned({{"joints", core::Json::array()}}, pair)), Problem::EmptyElement);
    EXPECT_EQ(problemOf(skinned({{"joints", {1, 2}}, {"skeleton", 1}}, pair)), Problem::SkinHierarchy);
    EXPECT_EQ(problemOf(skinned({{"joints", {1, 2}}, {"skeleton", 0}}, pair)), std::nullopt);
    EXPECT_EQ(problemOf(skinned({{"joints", {0, 3}}}, {{{"children", {1, 2}}}, core::Json::object(), core::Json::object(), core::Json::object()})), Problem::SkinHierarchy);
    EXPECT_EQ(problemOf(skinned({{"joints", {1, 2}}, {"inverseBindMatrices", 0}}, pair)), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(skinned({{"joints", {1}}}, {{{"children", {1}}}, {{"mesh", 0}, {"skin", 0}}})), Problem::SkinMesh);
}

// Channels animate a property once in each animation, never the transform of a node with a matrix, with times of floats that have bounds, values of the format of their property and one value for each keyframe.
TEST_F(GltfReaderRules3DTest, RefusesAnimationsThatBreakTheirRules) {
    // clang-format off
    const auto animated = [](core::Json sampler, core::Json channels, core::Json node) {
        return [sampler, channels, node](test::GltfFiles::File& file) {
            const std::uint32_t times = test::GltfFiles::append(file.binary, std::array<float, 2>{0.0F, 1.0F});
            const std::uint32_t values = test::GltfFiles::append(file.binary, std::array<float, 6>{0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F});
            file.document["buffers"][0]["byteLength"] = file.binary.size();
            file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", times}, {"byteLength", 8}});
            file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", values}, {"byteLength", 24}});
            file.document["accessors"].push_back({{"bufferView", 3}, {"componentType", 5126}, {"count", 2}, {"type", "SCALAR"}, {"min", {0.0}}, {"max", {1.0}}});
            file.document["accessors"].push_back({{"bufferView", 4}, {"componentType", 5126}, {"count", 2}, {"type", "VEC3"}});
            file.document["nodes"].push_back(node);
            file.document["extensionsUsed"] = {"KHR_animation_pointer", "KHR_node_visibility"};
            file.document["animations"] = {{{"samplers", {sampler}}, {"channels", channels}}};
        };
    };
    // clang-format on
    const core::Json sampler = {{"input", 3}, {"output", 4}};
    const core::Json translation = {{{"sampler", 0}, {"target", {{"node", 1}, {"path", "translation"}}}}};
    EXPECT_EQ(problemOf(animated(sampler, translation, core::Json::object())), std::nullopt);
    EXPECT_EQ(problemOf(animated(sampler, {translation[0], translation[0]}, core::Json::object())), Problem::AnimationTarget);
    EXPECT_EQ(problemOf(animated(sampler, translation, {{"matrix", {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}})), Problem::AnimationTarget);
    EXPECT_EQ(problemOf(animated(sampler, {{{"sampler", 0}, {"target", {{"node", 1}, {"path", "rotation"}}}}}, core::Json::object())), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(animated(sampler, {{{"sampler", 0}, {"target", {{"node", 1}, {"path", "weights"}}}}}, core::Json::object())), Problem::AnimationTarget);
    EXPECT_EQ(problemOf(animated({{"input", 3}, {"output", 4}, {"interpolation", "CUBICSPLINE"}}, translation, core::Json::object())), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(animated({{"input", 3}, {"output", 4}, {"interpolation", "SMOOTH"}}, translation, core::Json::object())), Problem::InvalidValue);
    EXPECT_EQ(problemOf(animated({{"input", 4}, {"output", 4}}, translation, core::Json::object())), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(animated(sampler, {{{"sampler", 1}, {"target", {{"node", 1}, {"path", "translation"}}}}}, core::Json::object())), Problem::InvalidIndex);

    // A channel of `KHR_animation_pointer` names its property by its pointer alone, which exists in the file, takes values of its type and joins no other channel of the same property or a part of it.
    // clang-format off
    const auto pointed = [](const char* pointer) {
        return core::Json{{"sampler", 0}, {"target", {{"path", "pointer"}, {"extensions", {{"KHR_animation_pointer", {{"pointer", pointer}}}}}}}};
    };
    // clang-format on
    const core::Json visible = {{"extensions", {{"KHR_node_visibility", {{"visible", true}}}}}};
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/nodes/1/translation")}), core::Json::object())), std::nullopt);
    EXPECT_EQ(problemOf(animated(sampler, {translation[0], pointed("/nodes/1/translation")}, core::Json::object())), Problem::AnimationTarget);
    EXPECT_EQ(problemOf(animated(sampler, {pointed("/nodes/1/scale/0"), pointed("/nodes/1/scale")}, core::Json::object())), Problem::AnimationTarget);
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/nodes/9/translation")}), core::Json::object())), Problem::InvalidIndex);
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/nodes/1/rotation")}), core::Json::object())), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/nodes/1/extensions/KHR_node_visibility/visible")}), core::Json::object())), Problem::AnimationTarget);
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/nodes/1/extensions/KHR_node_visibility/visible")}), visible)), Problem::AccessorFormat);
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/materials/0/emissiveFactor")}), core::Json::object())), Problem::InvalidIndex);
    EXPECT_EQ(problemOf(animated(sampler, core::Json::array({pointed("/materials/0/extensions/VENDOR_materials_glow/glowColor")}), core::Json::object())), std::nullopt);
    EXPECT_EQ(problemOf(animated(sampler, {{{"sampler", 0}, {"target", {{"node", 1}, {"path", "pointer"}, {"extensions", {{"KHR_animation_pointer", {{"pointer", "/nodes/1/scale"}}}}}}}}}, core::Json::object())), Problem::InvalidValue);
    EXPECT_EQ(problemOf(animated(sampler, {{{"sampler", 0}, {"target", {{"path", "pointer"}}}}}, core::Json::object())), Problem::MissingProperty);

    // A path that neither glTF 2.0 nor `KHR_animation_pointer` defines belongs to another extension, whose channel stays out of the channels of the file.
    test::GltfFiles::File file = test::GltfFiles::triangle();
    animated(sampler, {{{"sampler", 0}, {"target", {{"path", "VENDOR_path"}}}}}, core::Json::object())(file);
    EXPECT_TRUE(GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb").animations.at(0).channels.empty());
}

// Cameras have the projection of their type with planes and sizes that the specification allows.
TEST_F(GltfReaderRules3DTest, RefusesCamerasThatBreakTheirRules) {
    // clang-format off
    const auto camera = [](core::Json value) {
        return [value](test::GltfFiles::File& file) {
            file.document["cameras"] = core::Json::array({value});
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(camera({{"type", "perspective"}, {"perspective", {{"yfov", 1}, {"znear", 0.1}}}})), std::nullopt);
    EXPECT_EQ(problemOf(camera({{"type", "perspective"}, {"perspective", {{"yfov", 1}, {"znear", 0}}}})), Problem::InvalidCamera);
    EXPECT_EQ(problemOf(camera({{"type", "perspective"}, {"perspective", {{"yfov", 1}, {"znear", 1}, {"zfar", 1}}}})), Problem::InvalidCamera);
    EXPECT_EQ(problemOf(camera({{"type", "perspective"}})), Problem::MissingProperty);
    EXPECT_EQ(problemOf(camera({{"type", "fisheye"}})), Problem::InvalidValue);
    EXPECT_EQ(problemOf(camera({{"type", "orthographic"}, {"orthographic", {{"xmag", 0}, {"ymag", 1}, {"znear", 0}, {"zfar", 1}}}})), Problem::InvalidCamera);
    EXPECT_EQ(problemOf(camera({{"type", "orthographic"}, {"orthographic", {{"xmag", 1}, {"ymag", 1}, {"znear", -1}, {"zfar", 1}}}})), Problem::InvalidCamera);
}

// The lights of `KHR_lights_punctual` have a type of the extension, an intensity of 0 or more, a range above 0 and a spot cone within a right angle, and a node names one of them.
TEST_F(GltfReaderRules3DTest, RefusesLightsThatBreakTheirRules) {
    // clang-format off
    const auto light = [](core::Json value, core::Json node = core::Json::object()) {
        return [value, node](test::GltfFiles::File& file) {
            file.document["extensionsUsed"] = core::Json::array({"KHR_lights_punctual"});
            file.document["extensions"] = {{"KHR_lights_punctual", {{"lights", core::Json::array({value})}}}};
            file.document["nodes"][0]["extensions"] = {{"KHR_lights_punctual", node.empty() ? core::Json({{"light", 0}}) : node}};
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(light({{"type", "spot"}, {"spot", core::Json::object()}})), std::nullopt);
    EXPECT_EQ(problemOf(light({{"type", "area"}})), Problem::InvalidValue);
    EXPECT_EQ(problemOf(light({{"type", "point"}, {"intensity", -1}})), Problem::InvalidValue);
    EXPECT_EQ(problemOf(light({{"type", "point"}, {"range", 0}})), Problem::InvalidLight);
    EXPECT_EQ(problemOf(light({{"type", "spot"}})), Problem::MissingProperty);
    EXPECT_EQ(problemOf(light({{"type", "spot"}, {"spot", {{"innerConeAngle", 0.5}, {"outerConeAngle", 0.5}}}})), Problem::InvalidLight);
    EXPECT_EQ(problemOf(light({{"type", "spot"}, {"spot", {{"outerConeAngle", 2}}}})), Problem::InvalidLight);
    EXPECT_EQ(problemOf(light({{"type", "directional"}}, {{"light", 1}})), Problem::InvalidIndex);
    EXPECT_EQ(problemOf(light({{"type", "directional"}}, {{"lamp", 0}})), Problem::MissingProperty);
}

// The data of accessors obeys the rules of its use: finite floats, bounds that match, unit normals, indices that name a vertex and never restart a strip.
TEST_F(GltfReaderRules3DTest, RefusesDataThatBreaksTheRulesOfItsUse) {
    // clang-format off
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { setFloat(file, 36, std::numeric_limits<float>::quiet_NaN()); }), Problem::NonFinite);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { setFloat(file, 0, std::numeric_limits<float>::infinity()); }), Problem::NonFinite);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["max"] = {1, 1, 0.5}; }), Problem::BoundsMismatch);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.document["accessors"][0]["min"] = {0, -0.1, 0}; }), Problem::BoundsMismatch);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { setFloat(file, 36 + 8, 0.9F); }), Problem::NotUnit);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { setFloat(file, 36 + 8, 0.995F); }), std::nullopt);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.binary[72] = 3; }), Problem::IndexOutOfRange);
    EXPECT_EQ(problemOf([](test::GltfFiles::File& file) { file.binary[72] = 0xFF; file.binary[73] = 0xFF; }),
              Problem::PrimitiveRestart);
    EXPECT_EQ(messageOf([](test::GltfFiles::File& file) { file.binary[74] = 3; }), "The glTF file \"models/triangle.glb\" is not valid, since element 1 of accessor 2, the indices of primitive 0 of mesh 0, names vertex 3 of the 3 vertices of the primitive. Export the model again from the tool that made it, so it follows glTF 2.0.");
    // clang-format on
}

// The normals and tangents that `KHR_mesh_quantization` stores in integers may tell the bounds of what they store, and the rules of unit vectors never measure those integers.
TEST_F(GltfReaderRules3DTest, TakesQuantizedNormalsAndTangentsThatTellTheirBounds) {
    // clang-format off
    const auto bound = [](test::GltfFiles::File& file) {
        file.document["accessors"][1].update({{"min", {-127, -127, -127}}, {"max", {127, 127, 127}}});
        file.document["accessors"][2].update({{"min", {-127, 0, -127, 127}}, {"max", {127, 0, 127, 127}}});
    };
    // clang-format on
    EXPECT_EQ(problemOfFile("mesh-quantized.glb", bound), std::nullopt);
}

// Sparse indices grow from one to the next and stay below the count of their accessor.
TEST_F(GltfReaderRules3DTest, RefusesSparseIndicesThatDoNotGrow) {
    // clang-format off
    const auto sparse = [](std::array<std::uint16_t, 2> indices) {
        return [indices](test::GltfFiles::File& file) {
            const std::uint32_t at = test::GltfFiles::append(file.binary, indices);
            const std::uint32_t values = test::GltfFiles::append(file.binary, std::array<float, 6>{});
            file.document["buffers"][0]["byteLength"] = file.binary.size();
            file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", at}, {"byteLength", 4}});
            file.document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", values}, {"byteLength", 24}});
            file.document["accessors"].push_back({{"componentType", 5126}, {"count", 3}, {"type", "VEC3"}, {"sparse", {{"count", 2}, {"indices", {{"bufferView", 3}, {"componentType", 5123}}}, {"values", {{"bufferView", 4}}}}}});
        };
    };
    // clang-format on
    EXPECT_EQ(problemOf(sparse({0, 2})), std::nullopt);
    EXPECT_EQ(problemOf(sparse({2, 1})), Problem::InvalidSparseIndices);
    EXPECT_EQ(problemOf(sparse({0, 3})), Problem::InvalidSparseIndices);
}

} // namespace haylen::gltf
