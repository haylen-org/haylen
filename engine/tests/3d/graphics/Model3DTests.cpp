#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "math/HalfFloat.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"
#include "support/LogListener.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// Reads the glTF test files as models, makes them on the GPU through the asset type `model3d` and places them in a tree of 3D nodes, whose render world the frames fill.
class Model3DTest : public ::testing::Test {
  protected:
    static inline const graphics::ImageDecoders kDecoders{};

    [[nodiscard]] static ModelData3D read(const std::string& path, const gpu::Device::Capabilities& device = {}) {
        const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        return ModelData3D::fromGltf(gltf::GltfReader3D::read(*files, path), device, kDecoders, {});
    }

    [[nodiscard]] static test::GltfFiles::File unpack(const std::string& path) {
        return test::GltfFiles::unpack(io::Package::openDirectory(test::GltfFiles::getFolder())->read("content/" + path));
    }

    [[nodiscard]] static ModelData3D make(const test::GltfFiles::File& file, const ModelData3D::Options& options = {}) {
        return ModelData3D::fromGltf(gltf::GltfReader3D::read(test::GltfFiles::glb(file), "models/changed.glb"), {}, kDecoders, options);
    }

    // The problem of the read error of a file, or nothing for a file that reads.
    [[nodiscard]] static std::optional<gltf::GltfReadError3D::Problem> problemOf(const test::GltfFiles::File& file, const ModelData3D::Options& options = {}) {
        try {
            static_cast<void>(make(file, options));
        } catch (const gltf::GltfReadError3D& error) {
            return error.getProblem();
        }

        return std::nullopt;
    }

    // Gives the three vertices of a triangle an attribute of four numbers each.
    template <typename Values> static void addAttribute(test::GltfFiles::File& file, const char* name, const Values& values) {
        const std::uint32_t offset = test::GltfFiles::append(file.binary, values);
        const bool words = sizeof(values[0]) == sizeof(std::uint16_t);
        core::Json& document = file.document;
        document["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", offset}, {"byteLength", sizeof(values)}, {"target", 34962}});
        document["accessors"].push_back({{"bufferView", document["bufferViews"].size() - 1}, {"componentType", words ? 5123 : 5126}, {"count", 3}, {"type", "VEC4"}});
        document["meshes"][0]["primitives"][0]["attributes"][name] = document["accessors"].size() - 1;
        document["buffers"][0]["byteLength"] = file.binary.size();
    }

    // Shifts each texture of the values of an extension that has no transform by an eighth of its width for its index and one more, so a map tells which texture it reads.
    static void shiftTextures(core::Json& values) {
        for (core::Json& value : values) {
            if (value.is_object() && !value.contains("extensions")) {
                value["extensions"]["KHR_texture_transform"]["offset"] = {static_cast<float>(value["index"].get<int>() + 1) * 0.125F, 0.0F};
            }
        }
    }

    [[nodiscard]] static std::optional<std::size_t> findNode(const ModelData3D& data, const std::string& name) {
        for (std::size_t node = 0; node < data.nodes.size(); ++node) {
            if (data.nodes[node].name == name) {
                return node;
            }
        }

        return std::nullopt;
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    [[nodiscard]] Model3D load(const std::string& path) {
        return app.engine().getAssets().load<Model3D>("model3d", path);
    }

    test::EngineFixture app{test::GltfFiles::getPackageFiles()};
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    std::shared_ptr<RenderWorld3D> renderWorld = graphics().getRenderWorld(*nodesWorld);
};

// A skinned character keeps one skeleton of its joints and the nodes above them, its skin, its clip and the skinned mesh of its body.
TEST_F(Model3DTest, ReadsTheSkeletonSkinsAndClipsOfACharacter) {
    const ModelData3D data = read("character.glb");
    EXPECT_EQ(data.file, "character.glb");
    ASSERT_NE(data.skeleton, nullptr);
    EXPECT_EQ(data.skeleton->getBoneCount(), 5U);
    EXPECT_EQ(data.skins.size(), 1U);
    ASSERT_EQ(data.clips.size(), 1U);
    EXPECT_EQ(data.clips[0]->getName(), "Wave");
    ASSERT_EQ(data.meshes.size(), 1U);
    EXPECT_EQ(data.meshes[0].materials, std::vector<std::optional<std::size_t>>{std::nullopt});

    const std::optional<std::size_t> character = findNode(data, "Character");
    const std::optional<std::size_t> body = findNode(data, "Body");
    ASSERT_TRUE(character.has_value());
    ASSERT_TRUE(body.has_value());
    EXPECT_EQ(data.scenes[data.scene].roots, std::vector<std::size_t>{*character});
    EXPECT_TRUE(data.nodes[*character].bone);
    EXPECT_FALSE(data.nodes[*body].bone);
    EXPECT_EQ(data.nodes[*body].mesh, std::optional<std::size_t>{0});
    EXPECT_EQ(data.nodes[*body].skin, std::optional<std::size_t>{0});
    EXPECT_EQ(data.nodes[*body].parent, character);
}

// Each texture of a material takes the color space of its slot and the filter and wrap of its sampler.
TEST_F(Model3DTest, ReadsTheTexturesOfMaterialsForTheirSlots) {
    const ModelData3D data = read("textured-materials.glb");
    ASSERT_EQ(data.textures.size(), 3U);
    ASSERT_EQ(data.materials.size(), 1U);
    const ModelData3D::Material& material = data.materials[0];
    ASSERT_TRUE(material.baseColorTexture.has_value());
    ASSERT_TRUE(material.metallicRoughnessTexture.has_value());
    ASSERT_TRUE(material.normalTexture.has_value());
    EXPECT_FALSE(material.emissiveTexture.has_value());

    const graphics::Texture::Options& baseColor = data.textures[*material.baseColorTexture].options;
    EXPECT_EQ(baseColor.colorSpace, graphics::Texture::ColorSpace::Srgb);
    EXPECT_EQ(baseColor.filter, graphics::Texture::Filter::Linear);
    EXPECT_EQ(baseColor.wrapU, graphics::Texture::Wrap::Repeat);
    EXPECT_EQ(baseColor.mipmaps, std::optional<bool>{true});
    EXPECT_EQ(data.textures[*material.normalTexture].options.colorSpace, graphics::Texture::ColorSpace::Linear);
    EXPECT_EQ(data.textures[*material.metallicRoughnessTexture].options.colorSpace, graphics::Texture::ColorSpace::Linear);
}

// A texture of the extension of KTX2 images reads its image of Basis Universal in the best format that the device samples, and the map of a layer that reads it takes its pixels.
TEST_F(Model3DTest, TranscodesTheKtx2ImagesOfTexturesForTheDevice) {
    gpu::Device::Capabilities bc7;
    bc7.getFormat(gpu::Device::PixelFormat::Bc7Srgb).sample = true;
    const ModelData3D compressed = read("texture-basisu.glb", bc7);
    ASSERT_EQ(compressed.textures.size(), 1U);
    EXPECT_EQ(compressed.textures[0].image.getFormat(), gpu::Device::PixelFormat::Bc7Srgb);
    EXPECT_EQ(read("texture-basisu.glb").textures[0].image.getFormat(), gpu::Device::PixelFormat::Rgba8Srgb);

    ASSERT_EQ(compressed.materials.size(), 1U);
    const std::shared_ptr<const MapTexture3D::Layers>& maps = compressed.materials[0].maps;
    ASSERT_NE(maps, nullptr);
    EXPECT_EQ(maps->width, 8);
    EXPECT_NEAR(static_cast<int>(maps->pixels[0]), 220, 8);
    EXPECT_NEAR(static_cast<int>(maps->pixels[7 * 4 + 2]), 220, 8);
}

// A glTF material may cut its surface by its alpha and let light through what stays, so it keeps its mask with its cutoff next to its transmission, and an instance of its model draws.
TEST_F(Model3DTest, KeepsTheMaskOfATransmissiveMaterial) {
    const ModelData3D data = read("transmission-mask.glb");
    ASSERT_EQ(data.materials.size(), 1U);
    const Material3D::Options& glass = data.materials[0].options;
    EXPECT_EQ(glass.alphaMode, Material3D::AlphaMode::Mask);
    EXPECT_FLOAT_EQ(glass.alphaCutoff, 0.4F);
    EXPECT_FLOAT_EQ(glass.transmission, 1.0F);
    EXPECT_TRUE(data.materials[0].baseColorTexture.has_value());

    const Model3D model = load("transmission-mask.glb");
    ASSERT_TRUE(model.isValid());
    EXPECT_TRUE(Material3D::isTransmissive(model.getMaterials()[0].getOptions()));
}

// A cutoff above 1 leaves nothing of a masked surface and means nothing to the others, and an index of refraction of 0 reflects the whole specular color, so files with them load.
TEST_F(Model3DTest, ReadsTheCutoffsAndIndicesPastTheRangeOfAMaterial) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"KHR_materials_ior"};
    file.document["materials"] = {{{"alphaMode", "MASK"}, {"alphaCutoff", 1.5}}, {{"alphaCutoff", 1.5}}, {{"extensions", {{"KHR_materials_ior", {{"ior", 0}}}}}}};
    const ModelData3D data = make(file);
    ASSERT_EQ(data.materials.size(), 3U);
    EXPECT_FLOAT_EQ(data.materials[0].options.alphaCutoff, 1.5F);
    EXPECT_GT(data.materials[2].options.ior, 1000.0F);
    for (const ModelData3D::Material& material : data.materials) {
        EXPECT_NO_THROW(static_cast<void>(Material3D::create(material.options)));
    }
}

// Every layer that an extension of glTF gives a material takes the values and the maps that the file names for it and no others, with its colors, which glTF gives in linear light, in sRGB, and with each map where the transform of its texture places it.
TEST_F(Model3DTest, ReadsTheLayersOfMaterials) {
    using Map = Material3D::Map;
    struct Case {
        const char* name;
        const char* material;
        Material3D::Options options;
        int layers = 0;
    };

    // The colors of sRGB of 0.2, 0.25 and 0.5 in linear light.
    constexpr math::Color kColor{0.484529F, 0.537099F, 0.735357F, 1.0F};
    constexpr Map kFirst{.layer = 0, .transform = {.offset = {0.125F, 0.0F}}, .wrapU = graphics::Texture::Wrap::Clamp, .wrapV = graphics::Texture::Wrap::Mirror};
    constexpr Map kSecond{.layer = 1, .transform = {.offset = {0.25F, 0.0F}}, .wrapU = graphics::Texture::Wrap::Clamp, .wrapV = graphics::Texture::Wrap::Mirror};
    constexpr Map kThird{.layer = 2, .transform = {.offset = {0.375F, 0.0F}}, .wrapU = graphics::Texture::Wrap::Clamp, .wrapV = graphics::Texture::Wrap::Mirror};
    // clang-format off
    const std::vector<Case> cases{
        {
            .name = "The transform of the base color",
            .material = R"({"pbrMetallicRoughness": {"baseColorTexture": {"index": 0, "texCoord": 0, "extensions": {"KHR_texture_transform": {"offset": [0.5, -0.25], "rotation": 0.75, "scale": [2, 3], "texCoord": 1}}}}})",
            .options = {.baseColorTransform = {.texCoord = 1, .offset = {0.5F, -0.25F}, .rotation = 0.75F, .scale = {2.0F, 3.0F}}},
        },
        {
            .name = "The transform of a map",
            .material = R"({"extensions": {"KHR_materials_clearcoat": {"clearcoatFactor": 0.75, "clearcoatTexture": {"index": 0, "texCoord": 0, "extensions": {"KHR_texture_transform": {"offset": [0.5, -0.25], "rotation": 0.75, "scale": [2, 3], "texCoord": 1}}}}}})",
            .options = {.clearcoat = 0.75F, .clearcoatMap = {.layer = 0, .transform = {.texCoord = 1, .offset = {0.5F, -0.25F}, .rotation = 0.75F, .scale = {2.0F, 3.0F}}, .wrapU = kFirst.wrapU, .wrapV = kFirst.wrapV}},
            .layers = 1,
        },
        {
            .name = "The clear coat",
            .material = R"({"extensions": {"KHR_materials_clearcoat": {"clearcoatFactor": 0.75, "clearcoatTexture": {"index": 0}, "clearcoatRoughnessFactor": 0.25, "clearcoatRoughnessTexture": {"index": 1}, "clearcoatNormalTexture": {"index": 2, "scale": 0.5}}}})",
            .options = {.clearcoat = 0.75F, .clearcoatRoughness = 0.25F, .clearcoatNormalScale = 0.5F, .clearcoatMap = kFirst, .clearcoatRoughnessMap = kSecond, .clearcoatNormalMap = kThird},
            .layers = 3,
        },
        {
            .name = "The specular layer",
            .material = R"({"extensions": {"KHR_materials_specular": {"specularFactor": 0.75, "specularTexture": {"index": 0}, "specularColorFactor": [0.2, 0.25, 0.5], "specularColorTexture": {"index": 1}}}})",
            .options = {.specular = 0.75F, .specularColor = kColor, .specularMap = kFirst, .specularColorMap = kSecond},
            .layers = 2,
        },
        {
            .name = "The sheen",
            .material = R"({"extensions": {"KHR_materials_sheen": {"sheenColorFactor": [0.2, 0.25, 0.5], "sheenColorTexture": {"index": 0}, "sheenRoughnessFactor": 0.75, "sheenRoughnessTexture": {"index": 1}}}})",
            .options = {.sheenColor = kColor, .sheenRoughness = 0.75F, .sheenColorMap = kFirst, .sheenRoughnessMap = kSecond},
            .layers = 2,
        },
        {
            .name = "The iridescence",
            .material = R"({"extensions": {"KHR_materials_iridescence": {"iridescenceFactor": 0.75, "iridescenceTexture": {"index": 0}, "iridescenceIor": 1.75, "iridescenceThicknessMinimum": 250, "iridescenceThicknessMaximum": 550, "iridescenceThicknessTexture": {"index": 1}}}})",
            .options = {.iridescence = 0.75F, .iridescenceIor = 1.75F, .iridescenceThicknessMinimum = 250.0F, .iridescenceThicknessMaximum = 550.0F, .iridescenceMap = kFirst, .iridescenceThicknessMap = kSecond},
            .layers = 2,
        },
        {
            .name = "The anisotropy",
            .material = R"({"extensions": {"KHR_materials_anisotropy": {"anisotropyStrength": 0.75, "anisotropyRotation": 0.5, "anisotropyTexture": {"index": 0}}}})",
            .options = {.anisotropy = 0.75F, .anisotropyRotation = 0.5F, .anisotropyMap = kFirst},
            .layers = 1,
        },
        {
            .name = "The diffuse transmission",
            .material = R"({"extensions": {"KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": 0.75, "diffuseTransmissionTexture": {"index": 0}, "diffuseTransmissionColorFactor": [0.2, 0.25, 0.5], "diffuseTransmissionColorTexture": {"index": 1}}}})",
            .options = {.diffuseTransmission = 0.75F, .diffuseTransmissionColor = kColor, .diffuseTransmissionMap = kFirst, .diffuseTransmissionColorMap = kSecond},
            .layers = 2,
        },
        {
            .name = "The scatter of the transmission",
            .material = R"({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 1}, "KHR_materials_scatter": {"scatterStrengthFactor": 0.75, "scatterStrengthTexture": {"index": 0}, "multiscatterColorFactor": [0.2, 0.25, 0.5], "multiscatterColorTexture": {"index": 1}, "scatterAnisotropy": -0.5}}})",
            .options = {.transmission = 1.0F, .transmissionScatter = 0.75F, .transmissionScatterColor = kColor, .transmissionScatterAnisotropy = -0.5F, .transmissionScatterMap = kFirst, .transmissionScatterColorMap = kSecond},
            .layers = 2,
        },
        {
            .name = "The retroreflection",
            .material = R"({"extensions": {"KHR_materials_retroreflection": {"retroreflectionFactor": 0.75, "retroreflectionTexture": {"index": 0}}}})",
            .options = {.retroreflection = 0.75F, .retroreflectionMap = kFirst},
            .layers = 1,
        },
        {
            .name = "The volume of a round body",
            .material = R"({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 0.75, "transmissionTexture": {"index": 0}}, "KHR_materials_volume": {"thicknessFactor": 0.5, "thicknessTexture": {"index": 1}, "attenuationDistance": 2.5, "attenuationColor": [0.2, 0.25, 0.5]}}})",
            .options = {.transmission = 0.75F, .refraction = Material3D::Refraction::Sphere, .thickness = 0.5F, .attenuationColor = kColor, .attenuationDistance = 2.5F, .transmissionMap = kFirst, .thicknessMap = kSecond},
            .layers = 2,
        },
        {
            .name = "The volume of a thin wall",
            .material = R"({"extensions": {"KHR_materials_transmission": {"transmissionFactor": 0.75}, "KHR_materials_volume": {"thicknessFactor": 0}}})",
            .options = {.transmission = 0.75F, .refraction = Material3D::Refraction::Thin},
        },
        {
            .name = "The index of refraction",
            .material = R"({"extensions": {"KHR_materials_ior": {"ior": 1.45}}})",
            .options = {.ior = 1.45F},
        },
        {
            .name = "The dispersion",
            .material = R"({"extensions": {"KHR_materials_dispersion": {"dispersion": 0.75}}})",
            .options = {.dispersion = 0.75F},
        },
        {
            .name = "The strength of the glow",
            .material = R"({"emissiveFactor": [0.2, 0.25, 0.5], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 4}}})",
            .options = {.emissiveColor = kColor, .emissiveStrength = 4.0F},
        },
    };
    // clang-format on

    test::GltfFiles::File file = unpack("textured-materials.glb");
    file.document["samplers"][0]["wrapS"] = 33071;
    file.document["samplers"][0]["wrapT"] = 33648;
    core::Json& attributes = file.document["meshes"][0]["primitives"][0]["attributes"];
    attributes["TEXCOORD_1"] = attributes["TEXCOORD_0"];
    file.document["materials"] = core::Json::array();
    std::set<std::string> extensions{"KHR_texture_transform"};
    for (const Case& layer : cases) {
        core::Json material = core::Json::parse(layer.material);
        core::Json& named = material.emplace("extensions", core::Json::object()).first.value();
        for (auto& [extension, values] : named.items()) {
            extensions.insert(extension);
            shiftTextures(values);
        }
        file.document["materials"].push_back(std::move(material));
    }
    file.document["extensionsUsed"] = extensions;

    const ModelData3D data = make(file);
    ASSERT_EQ(data.materials.size(), cases.size());
    for (std::size_t index = 0; index < cases.size(); ++index) {
        SCOPED_TRACE(cases[index].name);
        const ModelData3D::Material& read = data.materials[index];
        EXPECT_EQ(read.maps != nullptr ? read.maps->count : 0, cases[index].layers);

        // A material of glTF without its factors is a rough metal, whose colors the test compares within the rounding of their conversion.
        Material3D::Options expected = cases[index].options;
        expected.metallic = 1.0F;
        expected.roughness = 1.0F;
        for (const auto color : {&Material3D::Options::specularColor, &Material3D::Options::sheenColor, &Material3D::Options::diffuseTransmissionColor, &Material3D::Options::transmissionScatterColor, &Material3D::Options::attenuationColor, &Material3D::Options::emissiveColor, &Material3D::Options::baseColor}) {
            EXPECT_NEAR((read.options.*color).r, (expected.*color).r, 1e-5F);
            EXPECT_NEAR((read.options.*color).g, (expected.*color).g, 1e-5F);
            EXPECT_NEAR((read.options.*color).b, (expected.*color).b, 1e-5F);
            expected.*color = read.options.*color;
        }
        EXPECT_TRUE(read.options == expected);
    }
}

// The meshes that meshoptimizer and Draco compress and the attributes that quantization packs into integers read as the same cube of 24 vertices and 12 triangles, whose positions span the box of the file.
TEST_F(Model3DTest, ReadsCompressedAndQuantizedMeshes) {
    const std::vector<std::pair<std::string, float>> files{{"mesh-meshopt.glb", 0.5F}, {"mesh-meshopt-khr.glb", 0.5F}, {"mesh-draco.glb", 0.5F}, {"mesh-quantized.glb", 1.0F}};
    for (const auto& [path, half] : files) {
        SCOPED_TRACE(path);
        const ModelData3D data = read(path);
        ASSERT_EQ(data.meshes.size(), 1U);
        const MeshData3D& mesh = data.meshes[0].data;
        EXPECT_EQ(mesh.positions.size(), 24U);
        EXPECT_EQ(mesh.indices.size(), 36U);
        EXPECT_NEAR(mesh.box.min.x, -half, 0.001F);
        EXPECT_NEAR(mesh.box.max.y, half, 0.001F);
        EXPECT_NEAR(mesh.box.max.z, half, 0.001F);
        for (const math::Vec3& normal : mesh.normals) {
            EXPECT_NEAR(normal.getLength(), 1.0F, 0.01F);
        }
    }
}

// The triangles, strips and fans of a mesh become its submeshes, its points and its lines join into one set of each, where a strip and a loop keep their own lines.
TEST_F(Model3DTest, ReadsThePointsAndLinesOfAMesh) {
    const ModelData3D data = read("primitive-modes.gltf");
    EXPECT_EQ(data.skippedPrimitives, 0U);
    ASSERT_EQ(data.meshes.size(), 1U);
    const ModelData3D::Mesh& mesh = data.meshes[0];
    EXPECT_EQ(mesh.materials.size(), 3U);
    ASSERT_TRUE(mesh.points && mesh.lines);
    EXPECT_EQ(mesh.points->points.size(), 3U);

    // The two pairs of points become a line each, the loop repeats its first point at its end, and the strip stays as it is.
    EXPECT_FALSE(mesh.lines->segments);
    EXPECT_FALSE(mesh.lines->closed);
    EXPECT_EQ(mesh.lines->starts, (std::vector<std::uint32_t>{0, 2, 4, 8}));
    ASSERT_EQ(mesh.lines->points.size(), 11U);
    EXPECT_EQ(mesh.lines->points[7], mesh.lines->points[4]);
}

// A model keeps every scene of its file and shows the one that the file names, a scene without a name of its own takes its place in the file, a file without scenes gives one scene of its nodes, and an animation without a name takes its place too.
TEST_F(Model3DTest, FindsTheRootsOfTheScenesAndNamesClips) {
    const ModelData3D family = read("hierarchy.glb");
    ASSERT_EQ(family.scenes.size(), 2U);
    EXPECT_EQ(family.scene, 1U);
    EXPECT_EQ(family.scenes[0].name, "Solo");
    EXPECT_EQ(family.scenes[0].roots, std::vector<std::size_t>{5});
    EXPECT_EQ(family.scenes[1].roots, (std::vector<std::size_t>{0, 5}));
    EXPECT_EQ(family.nodes[3].children, std::vector<std::size_t>{4});
    EXPECT_EQ(family.nodes[4].parent, std::optional<std::size_t>{3});

    const ModelData3D morph = read("morph.glb");
    ASSERT_EQ(morph.clips.size(), 1U);
    EXPECT_EQ(morph.clips[0]->getName(), "animation 0");
}

// The option `mergeStatic` draws the meshes that share a material and never move in one mesh, also one with levels that a build added, whose triangles lie where their nodes placed them and keep their front, while a door that a clip moves and panes that blend stay with their nodes.
TEST_F(Model3DTest, JoinsTheMeshesThatNeverMove) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    const std::array<float, 2> times{0.0F, 1.0F};
    const std::array<float, 6> places{0.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F};
    const std::size_t input = test::GltfFiles::addAccessor(file, times, "SCALAR", 2);
    const std::size_t output = test::GltfFiles::addAccessor(file, places, "VEC3", 2);
    core::Json& document = file.document;
    document["accessors"][input]["min"] = {0.0F};
    document["accessors"][input]["max"] = {1.0F};
    document["materials"] = {{{"name", "Wood"}}, {{"name", "Glass"}, {"alphaMode", "BLEND"}}};
    const core::Json mesh = document["meshes"][0];
    document["meshes"] = core::Json::array();
    for (const int material : {0, 0, 0, 1, 1, 0}) {
        document["meshes"].push_back(mesh);
        document["meshes"].back()["primitives"][0]["material"] = material;
    }

    // clang-format off
    document["nodes"] = core::Json::parse(R"([
        {"name": "House", "translation": [10, 0, 0], "children": [1, 2, 3, 4, 5]},
        {"name": "Left", "mesh": 0, "translation": [-2, 0, 0], "extras": {"MSFT_screencoverage": [0.01]}, "extensions": {"MSFT_lod": {"ids": [6]}, "HAYLEN_lod_errors": {"errors": [0.01]}}},
        {"name": "Right", "mesh": 1, "translation": [2, 0, 0], "scale": [-1, 1, 1]},
        {"name": "Door", "mesh": 2},
        {"name": "Pane", "mesh": 3},
        {"name": "Skylight", "mesh": 4},
        {"name": "Left LOD 1", "mesh": 5}
    ])");
    // clang-format on
    document["extensionsUsed"] = {"MSFT_lod", "HAYLEN_lod_errors"};
    document["animations"] = {{{"name", "Open"}, {"samplers", {{{"input", input}, {"output", output}}}}, {"channels", {{{"sampler", 0}, {"target", {{"node", 3}, {"path", "translation"}}}}}}}};

    EXPECT_EQ(make(file).meshes.size(), 5U);
    const ModelData3D data = make(file, {.mergeStatic = true});
    ASSERT_EQ(data.meshes.size(), 4U);
    for (const char* name : {"Left", "Right"}) {
        EXPECT_FALSE(data.nodes[findNode(data, name).value()].mesh.has_value()) << name;
    }
    for (const char* name : {"Door", "Pane", "Skylight"}) {
        EXPECT_TRUE(data.nodes[findNode(data, name).value()].mesh.has_value()) << name;
    }

    const std::size_t merged = findNode(data, "merged 0").value();
    EXPECT_EQ(data.scenes[0].roots, (std::vector<std::size_t>{0, merged}));
    const ModelData3D::Mesh& joined = data.meshes[data.nodes[merged].mesh.value()];
    EXPECT_EQ(joined.materials, std::vector<std::optional<std::size_t>>{0});
    EXPECT_FLOAT_EQ(joined.data.box.min.x, 8.0F);
    EXPECT_FLOAT_EQ(joined.data.box.max.x, 12.0F);
    ASSERT_EQ(joined.data.indices.size(), 6U);
    for (std::size_t corner = 0; corner < 6; corner += 3) {
        const math::Vec3 first = joined.data.positions[joined.data.indices[corner]];
        const math::Vec3 face = math::Vec3::cross(joined.data.positions[joined.data.indices[corner + 1]] - first, joined.data.positions[joined.data.indices[corner + 2]] - first);
        EXPECT_GT(face.z, 0.0F) << "A mirrored mesh still faces the front.";
    }
}

// Two nodes that share a baked mesh light it from their own parts of the lightmap, which the second texture coordinates of one joined mesh hold once the nodes merge, and a node that the bake left out stays apart.
TEST_F(Model3DTest, GivesEachNodeItsPartOfTheLightMap) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    const std::array<float, 6> corners{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    core::Json& document = file.document;
    const std::size_t coordinates = test::GltfFiles::addAccessor(file, corners, "VEC2", 3);
    for (const char* name : {"TEXCOORD_0", "TEXCOORD_1"}) {
        document["meshes"][0]["primitives"][0]["attributes"][name] = coordinates;
    }

    const core::Json mesh = document["meshes"][0];
    document["meshes"] = {mesh, mesh, mesh};
    document["extensionsUsed"] = {"HAYLEN_lightmap"};
    // clang-format off
    document["nodes"] = core::Json::parse(R"([
        {"name": "Left", "mesh": 0, "extensions": {"HAYLEN_lightmap": {"place": [0, 0, 0.25, 0.5]}}},
        {"name": "Right", "mesh": 1, "translation": [2, 0, 0], "extensions": {"HAYLEN_lightmap": {"place": [0.5, 0.25, 0.5, 0.75]}}},
        {"name": "Dark", "mesh": 2, "extensions": {"HAYLEN_lightmap": {"place": [0, 0, 0, 0]}}}
    ])");
    // clang-format on
    document["scenes"][0]["nodes"] = {0, 1, 2};
    app.package().setFile("content/lit.glb", test::GltfFiles::glb(file));
    static_cast<void>(graphics().instantiate(load("lit.glb"), *tree, {}, {}));
    app.frames(1);
    const std::span<const math::Vec4> places = renderWorld->getInstances().lightMapPlaces;
    for (const math::Vec4& place : {math::Vec4{0.0F, 0.0F, 0.25F, 0.5F}, math::Vec4{0.5F, 0.25F, 0.5F, 0.75F}, math::Vec4{}}) {
        EXPECT_EQ(std::ranges::count(places, place), 1) << place.x;
    }

    const ModelData3D data = make(file, {.mergeStatic = true});
    ASSERT_EQ(data.meshes.size(), 2U);
    EXPECT_TRUE(data.nodes[findNode(data, "Dark").value()].mesh.has_value());
    const ModelData3D::Node& merged = data.nodes[findNode(data, "merged 0").value()];
    EXPECT_TRUE(merged.lightMapPlaces.empty());
    const std::vector<math::Vec2>& baked = data.meshes[merged.mesh.value()].data.uv1;
    ASSERT_EQ(baked.size(), 6U);
    for (const math::Vec2& corner : {math::Vec2{0.25F, 0.0F}, math::Vec2{0.0F, 0.5F}, math::Vec2{1.0F, 0.25F}, math::Vec2{0.5F, 1.0F}}) {
        EXPECT_EQ(std::ranges::count(baked, corner), 1) << corner.x;
    }
}

// Every filter of a sampler of glTF keeps the filter of a texture drawn larger, the one of a texture drawn smaller, the blend between its mipmaps and whether it has any.
TEST_F(Model3DTest, ReadsEveryFilterOfASampler) {
    using Filter = graphics::Texture::Filter;
    struct Case {
        int minFilter;
        Filter expectedMin;
        Filter expectedMip;
        bool mipmaps;
    };
    constexpr std::array<Case, 6> kCases{{
        {9728, Filter::Nearest, Filter::Nearest, false},
        {9729, Filter::Linear, Filter::Nearest, false},
        {9984, Filter::Nearest, Filter::Nearest, true},
        {9985, Filter::Linear, Filter::Nearest, true},
        {9986, Filter::Nearest, Filter::Linear, true},
        {9987, Filter::Linear, Filter::Linear, true},
    }};
    test::GltfFiles::File file = unpack("textured-materials.glb");
    for (const Case& sampled : kCases) {
        SCOPED_TRACE(sampled.minFilter);
        file.document["samplers"][0]["magFilter"] = 9728;
        file.document["samplers"][0]["minFilter"] = sampled.minFilter;
        const ModelData3D data = make(file);
        const graphics::Texture::Options& options = data.textures[*data.materials[0].baseColorTexture].options;
        EXPECT_EQ(options.filter, Filter::Nearest);
        EXPECT_EQ(options.getMinFilter(), sampled.expectedMin);
        EXPECT_EQ(options.getMipFilter(), sampled.expectedMip);
        EXPECT_EQ(options.hasMipmaps(), sampled.mipmaps);
    }
}

// A material may read any two of the sets of texture coordinates of its meshes, which the two sets of a mesh hold for it, while a material that reads three has no place for the third.
TEST_F(Model3DTest, ReadsAnyTwoSetsOfTextureCoordinates) {
    const ModelData3D plain = read("textured-materials.glb");
    test::GltfFiles::File file = unpack("textured-materials.glb");
    core::Json& attributes = file.document["meshes"][0]["primitives"][0]["attributes"];
    attributes = core::Json{{"POSITION", 0}, {"NORMAL", 1}, {"TEXCOORD_0", 3}, {"TEXCOORD_1", 3}, {"TEXCOORD_2", 3}, {"TEXCOORD_3", 3}};
    core::Json& material = file.document["materials"][0];
    material["pbrMetallicRoughness"]["baseColorTexture"]["texCoord"] = 3;
    material["pbrMetallicRoughness"]["metallicRoughnessTexture"]["texCoord"] = 3;
    material["normalTexture"]["texCoord"] = 0;

    const ModelData3D data = make(file);
    EXPECT_EQ(data.materials[0].coordinateSets, (std::array<std::uint32_t, 2>{0, 3}));
    EXPECT_EQ(data.materials[0].options.baseColorTransform.texCoord, 1);
    EXPECT_EQ(data.materials[0].options.normalTransform.texCoord, 0);
    EXPECT_EQ(data.meshes[0].data.uv1.size(), plain.meshes[0].data.uv0.size());

    material["pbrMetallicRoughness"]["metallicRoughnessTexture"]["texCoord"] = 2;
    EXPECT_EQ(problemOf(file), gltf::GltfReadError3D::Problem::TextureCoordinates);
}

// A mesh whose vertices name eight joints keeps eight influences for each one, also where its faces are flat and every corner takes a vertex of its own.
TEST_F(Model3DTest, KeepsEightInfluencesOfASkin) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    constexpr std::array<std::uint16_t, 12> kFirstJoints{0, 1, 2, 3, 0, 1, 2, 3, 0, 1, 2, 3};
    constexpr std::array<std::uint16_t, 12> kSecondJoints{4, 5, 0, 0, 4, 5, 0, 0, 4, 5, 0, 0};
    constexpr std::array<float, 12> kFirstWeights{0.375F, 0.25F, 0.125F, 0.0625F, 0.375F, 0.25F, 0.125F, 0.0625F, 0.375F, 0.25F, 0.125F, 0.0625F};
    constexpr std::array<float, 12> kSecondWeights{0.125F, 0.0625F, 0.0F, 0.0F, 0.125F, 0.0625F, 0.0F, 0.0F, 0.125F, 0.0625F, 0.0F, 0.0F};
    core::Json& document = file.document;
    addAttribute(file, "JOINTS_0", kFirstJoints);
    addAttribute(file, "WEIGHTS_0", kFirstWeights);
    addAttribute(file, "JOINTS_1", kSecondJoints);
    addAttribute(file, "WEIGHTS_1", kSecondWeights);
    document["nodes"] = core::Json::parse(R"([{"mesh": 0, "skin": 0, "children": [1, 2, 3, 4, 5, 6]}, {"name": "J0"}, {"name": "J1"}, {"name": "J2"}, {"name": "J3"}, {"name": "J4"}, {"name": "J5"}])");
    document["skins"] = core::Json::parse(R"([{"joints": [1, 2, 3, 4, 5, 6]}])");
    for (const bool flat : {false, true}) {
        SCOPED_TRACE(flat);
        if (flat) {
            document["meshes"][0]["primitives"][0]["attributes"].erase("NORMAL");
        }

        const ModelData3D data = make(file);
        const ModelData3D::Mesh& mesh = data.meshes[0];
        ASSERT_TRUE(mesh.skinWeights.has_value());
        EXPECT_EQ(mesh.skinWeights->getInfluenceCount(), 8U);
        EXPECT_EQ(mesh.skinWeights->getVertexCount(), mesh.data.positions.size());
        EXPECT_TRUE(mesh.data.joints.empty());
        EXPECT_NEAR(std::accumulate(mesh.skinWeights->getWeights().begin(), mesh.skinWeights->getWeights().begin() + 8, 0.0F), 1.0F, 1.0e-5F);
        const std::string name = flat ? "flat-fan.glb" : "fan.glb";
        app.package().setFile("content/" + name, test::GltfFiles::glb(file));
        EXPECT_TRUE(load(name).getMeshes()[0].isSkinned());
    }
}

// The parts of a model that share the data of a small file each hold vertices and keyframes of their own, which the limits of the load count, so a hostile file never fills the memory.
TEST_F(Model3DTest, RefusesAFileWhosePartsShareTheirDataPastTheLimits) {
    const ModelData3D::Options options{.limits = {.maxValueBytes = 16384}};
    test::GltfFiles::File primitives = test::GltfFiles::triangle();
    EXPECT_FALSE(problemOf(primitives, options).has_value());
    core::Json& parts = primitives.document["meshes"][0]["primitives"];
    parts = core::Json(500, parts[0]);
    EXPECT_FALSE(problemOf(primitives).has_value());
    EXPECT_EQ(problemOf(primitives, options), gltf::GltfReadError3D::Problem::LimitExceeded);

    test::GltfFiles::File animations = test::GltfFiles::triangle();
    const std::size_t times = test::GltfFiles::addAccessor(animations, std::vector<float>{0.0F, 1.0F}, "SCALAR", 2);
    const std::size_t places = test::GltfFiles::addAccessor(animations, std::vector<float>(6), "VEC3", 2);
    animations.document["accessors"][times].update({{"min", {0.0}}, {"max", {1.0}}});
    const core::Json animation = {{"samplers", {{{"input", times}, {"output", places}}}}, {"channels", {{{"sampler", 0}, {"target", {{"node", 0}, {"path", "translation"}}}}}}};
    animations.document["animations"] = core::Json(1, animation);
    EXPECT_FALSE(problemOf(animations, options).has_value());
    animations.document["animations"] = core::Json(1000, animation);
    EXPECT_FALSE(problemOf(animations).has_value());
    EXPECT_EQ(problemOf(animations, options), gltf::GltfReadError3D::Problem::LimitExceeded);
}

// The primitives of a mesh that share one set of vertices, as the tools that write glTF let them, each keep only the vertices that their triangles draw, and every corner keeps its position, its normal, its influences and its morph targets.
TEST_F(Model3DTest, KeepsOnlyTheVerticesThatEachPrimitiveDraws) {
    for (const bool smooth : {true, false}) {
        test::GltfFiles::File file = unpack("character-morph.glb");
        core::Json& primitives = file.document["meshes"][0]["primitives"];
        if (smooth) {
            std::vector<float> normals;
            for (std::size_t vertex = 0; vertex < 16; ++vertex) {
                const float angle = static_cast<float>(vertex) * 0.1F;
                normals.insert(normals.end(), {std::cos(angle), 0.0F, std::sin(angle)});
            }

            primitives[0]["attributes"]["NORMAL"] = test::GltfFiles::addAccessor(file, normals, "VEC3", 16);
        }

        const ModelData3D whole = make(file);
        const MeshData3D& expected = whole.meshes[0].data;
        const core::Json shared = primitives[0];
        const core::Json indices = file.document["accessors"][shared["indices"].get<std::size_t>()];
        const std::size_t size = indices["componentType"] == 5125 ? 4 : 2;
        primitives = core::Json::array();
        for (std::size_t part = 0; part < 3; ++part) {
            core::Json own = indices;
            own.erase("min");
            own.erase("max");
            own["count"] = 24;
            own["byteOffset"] = indices.value("byteOffset", std::size_t{0}) + part * 24 * size;
            file.document["accessors"].push_back(own);
            core::Json primitive = shared;
            primitive["indices"] = file.document["accessors"].size() - 1;
            primitives.push_back(primitive);
        }

        const ModelData3D split = make(file);
        const MeshData3D& mesh = split.meshes[0].data;
        ASSERT_EQ(mesh.submeshes.size(), 3U);
        ASSERT_EQ(mesh.getIndexCount(), expected.getIndexCount());
        std::size_t drawn = 0;
        for (std::size_t part = 0; part < 3; ++part) {
            const std::set<std::uint32_t> corners(expected.indices.begin() + static_cast<std::ptrdiff_t>(part * 24), expected.indices.begin() + static_cast<std::ptrdiff_t>((part + 1) * 24));
            drawn += corners.size();
        }

        EXPECT_EQ(mesh.getVertexCount(), drawn);
        ASSERT_TRUE(whole.meshes[0].skinWeights && split.meshes[0].skinWeights);
        const animation3d::SkinWeights3D& expectedSkin = *whole.meshes[0].skinWeights;
        const animation3d::SkinWeights3D& skin = *split.meshes[0].skinWeights;
        ASSERT_EQ(skin.getVertexCount(), mesh.getVertexCount());
        for (std::uint32_t corner = 0; corner < mesh.getIndexCount(); ++corner) {
            const std::uint32_t vertex = mesh.getCorner(corner);
            const std::uint32_t source = expected.getCorner(corner);
            EXPECT_EQ(mesh.positions[vertex], expected.positions[source]) << corner;
            EXPECT_EQ(mesh.normals[vertex], expected.normals[source]) << corner;
            EXPECT_EQ(mesh.morphTargets[0].positions[vertex], expected.morphTargets[0].positions[source]) << corner;
            EXPECT_TRUE(std::ranges::equal(skin.getJoints().subspan(vertex * 8U, 8), expectedSkin.getJoints().subspan(source * 8U, 8))) << corner;
            EXPECT_TRUE(std::ranges::equal(skin.getWeights().subspan(vertex * 8U, 8), expectedSkin.getWeights().subspan(source * 8U, 8))) << corner;
        }
    }
}

// The coordinates of a wireframe split the vertices of a mesh where an odd number of triangles meets, as at the corners of an icosahedron, whose skin weights and contour normals beside its data follow the vertices they came from.
TEST_F(Model3DTest, MovesTheWeightsAndTheContourNormalsWithTheVerticesThatTheCoordinatesSplit) {
    ModelData3D data;
    ModelData3D::Mesh& mesh = data.meshes.emplace_back();
    MeshData3D faces = Primitives3D::icosphere({.subdivisions = 0, .tangents = false});
    faces.normals.clear();
    faces.uv0.clear();
    mesh.data = MeshTools3D::weld(faces, {});
    mesh.contourNormals = mesh.data.makeContourNormals();
    const std::size_t vertices = mesh.data.getVertexCount();
    std::vector<std::uint16_t> joints(vertices * 8, 0);
    std::vector<float> weights(vertices * 8, 0.0F);
    for (std::size_t vertex = 0; vertex < vertices; ++vertex) {
        joints[vertex * 8] = static_cast<std::uint16_t>(vertex);
        weights[vertex * 8] = 1.0F;
    }

    mesh.skinWeights = animation3d::SkinWeights3D(8, joints, weights, vertices);
    const std::vector<math::Vec3> before = mesh.data.positions;
    data.addBarycentrics({});
    ASSERT_GT(mesh.data.getVertexCount(), vertices);
    ASSERT_EQ(mesh.skinWeights->getVertexCount(), mesh.data.getVertexCount());
    ASSERT_EQ(mesh.contourNormals->size(), mesh.data.getVertexCount());
    for (std::size_t vertex = 0; vertex < mesh.data.getVertexCount(); ++vertex) {
        const math::Vec3 position = mesh.data.positions[vertex];
        EXPECT_EQ(position, before[mesh.skinWeights->getJoints()[vertex * 8]]);
        EXPECT_NEAR(math::Vec3::dot((*mesh.contourNormals)[vertex], position.getNormalized()), 1.0F, 1.0e-5F);
    }
}

// The asset `model3d` makes the meshes and materials of the file once, and every load of the file shares them. A file whose morph targets share a name loads as well.
TEST_F(Model3DTest, LoadsAModelAsAnAsset) {
    const Model3D model = load("textured-materials.glb");
    ASSERT_TRUE(model.isValid());
    EXPECT_EQ(model.getTextures().size(), 3U);
    EXPECT_EQ(model.getMaterials().size(), 1U);
    ASSERT_EQ(model.getMeshes().size(), 1U);
    EXPECT_EQ(model.getMeshMaterials(0).size(), 1U);
    EXPECT_TRUE(model.getMeshMaterials(0)[0] == model.getMaterials()[0]);
    EXPECT_TRUE(load("textured-materials.glb") == model);
    EXPECT_TRUE(load("morph-duplicate-names.glb").isValid());
    EXPECT_THROW(static_cast<void>(Model3D().getMeshes()), std::logic_error);
}

// An asynchronous load makes the textures, the material and the mesh of a model one at a time within the upload budget of each frame, so a budget of nothing spreads them over a frame each, and the load finishes with the last of them.
TEST_F(Model3DTest, SpreadsTheUploadsOfAModelOverFrames) {
    assets::Manager& assets = app.engine().getAssets();
    assets.setUploadBudget(0.0);
    const assets::Handle<Model3D> loading = assets.loadAsync<Model3D>("model3d", "textured-materials.glb");
    ASSERT_TRUE(app.frameUntil([&assets] { return assets.getUploadCount() == 1; }));

    int frames = 0;
    while (loading.getState() == assets::LoadState::Loading && frames < 10) {
        app.frames(1);
        ++frames;
    }

    ASSERT_EQ(loading.getState(), assets::LoadState::Ready);
    EXPECT_GE(frames, 4);
    EXPECT_EQ(loading.get().getTextures().size(), 3U);
    ASSERT_EQ(loading.get().getMeshes().size(), 1U);
    EXPECT_TRUE(loading.get().getMeshMaterials(0)[0] == loading.get().getMaterials()[0]);
}

// Each step lets go of what it made, so the pixels of a model with many textures leave the memory of the processor one by one as the GPU takes them.
TEST_F(Model3DTest, LetsGoOfEachPartOnceItsStepRan) {
    graphics::Device& device = app.engine().getGraphics();
    Model3D::Upload upload(read("textured-materials.glb"), device.getGpu().getCapabilities());
    const ModelData3D& data = upload.getData();
    ASSERT_EQ(data.textures.size(), 3U);
    ASSERT_FALSE(data.meshes[0].data.positions.empty());
    for (std::size_t made = 0; made < data.textures.size(); ++made) {
        ASSERT_GT(data.textures[made].image.getWidth(), 0);
        ASSERT_FALSE(upload.step(device, graphics().getShaders()));
        EXPECT_EQ(data.textures[made].image.getWidth(), 0);
    }

    while (!upload.step(device, graphics().getShaders())) {}

    EXPECT_TRUE(data.meshes[0].data.positions.empty());
    const Model3D model = upload.finish();
    EXPECT_EQ(model.getTextures().size(), 3U);
    EXPECT_EQ(model.getMaterials().size(), 1U);
    EXPECT_FALSE(model.getNodes().empty());
}

// The first textures of a model that is still uploading go with a lost GPU device and only its file brings them back, so the upload starts again.
TEST_F(Model3DTest, UploadsAHalfMadeModelAgainAfterTheGpuIsLost) {
    assets::Manager& assets = app.engine().getAssets();
    assets.setUploadBudget(0.0);
    const assets::Handle<Model3D> loading = assets.loadAsync<Model3D>("model3d", "textured-materials.glb");
    ASSERT_TRUE(app.frameUntil([&assets] { return assets.getUploadCount() == 1; }));
    app.frames(1);
    ASSERT_EQ(loading.getState(), assets::LoadState::Loading);

    dynamic_cast<gpu::NullDevice&>(app.engine().getGraphics().getGpu()).lose();
    ASSERT_TRUE(app.frameUntil([&loading] { return loading.getState() != assets::LoadState::Loading; }));
    ASSERT_EQ(loading.getState(), assets::LoadState::Ready);
    for (const graphics::Texture& texture : loading.get().getTextures()) {
        EXPECT_FALSE(texture.getResource()->isEmptied());
    }
}

// A file that hot reload reads again changes the model in place, so every handle of it and the meshes of every copy of it take the new file, while a material that the app gave a mesh stays.
TEST_F(Model3DTest, ChangesInPlaceWhenItsFileReloads) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    app.package().setFile("content/shape.glb", test::GltfFiles::glb(file));
    const Model3D model = load("shape.glb");
    const Mesh3D before = model.getMeshes()[0];
    static_cast<void>(graphics().instantiate(model, *tree, {}, {}));
    const nodes3d::Node3D painted = graphics().instantiate(model, *tree, {}, {});
    const Material3D own = Material3D::create();
    graphics().setMesh(painted.getChildren()[0].findComponent(graphics().getMeshType()), before, {own});
    app.frames(1);

    file.document["materials"] = core::Json::array({core::Json{{"pbrMetallicRoughness", {{"baseColorFactor", {1.0, 0.0, 0.0, 1.0}}}}}});
    file.document["meshes"][0]["primitives"][0]["material"] = 0;
    app.package().setFile("content/shape.glb", test::GltfFiles::glb(file));
    EXPECT_EQ(app.engine().getAssets().reload("shape.glb"), (assets::Manager::Reload{.inPlace = 1}));
    ASSERT_EQ(model.getMaterials().size(), 1U);
    EXPECT_FALSE(model.getMeshes()[0] == before);

    app.frames(1);
    const RenderWorld3D::Instances instances = renderWorld->getInstances();
    ASSERT_EQ(instances.meshes.size(), 2U);
    EXPECT_EQ(std::ranges::count(instances.meshes, model.getMeshes()[0]), 2);
    EXPECT_EQ(std::ranges::count(instances.materials, std::vector<Material3D>{model.getMaterials()[0]}), 1);
    EXPECT_EQ(std::ranges::count(instances.materials, std::vector<Material3D>{own}), 1);
}

// A save of a model with its buffer and its image reloads the model once, each of its files alone reaches it, a file that no longer reads leaves it as it was, and an asset over one of a type that goes stale takes the new one.
TEST_F(Model3DTest, ReloadsOnceWithTheFilesBesideIt) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    constexpr std::array<float, 6> kCorners{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F};
    file.document["meshes"][0]["primitives"][0]["attributes"]["TEXCOORD_0"] = test::GltfFiles::addAccessor(file, kCorners, "VEC2", 3);
    file.document["meshes"][0]["primitives"][0]["material"] = 0;
    file.document["buffers"][0]["uri"] = "shape.bin";
    file.document["images"] = core::Json::array({core::Json{{"uri", "paint.png"}}});
    file.document["textures"] = core::Json::array({core::Json{{"source", 0}}});
    file.document["materials"] = core::Json::array({core::Json{{"pbrMetallicRoughness", {{"baseColorTexture", {{"index", 0}}}}}}});
    // clang-format off
    const auto save = [this, &file](int width) {
        app.package().setFile("content/models/shape.gltf", test::TestFiles::bytes(file.document.dump()));
        app.package().setFile("content/models/shape.bin", file.binary);
        app.package().setFile("content/models/paint.png", test::TestFiles::pngImage(width, 4, 0xFFFF0000U));
    };
    // clang-format on
    save(4);
    const Model3D model = load("models/shape.gltf");
    ASSERT_EQ(model.getTextures().size(), 1U);

    save(8);
    assets::Manager& assets = app.engine().getAssets();
    const std::vector<std::string> saved{"models/paint.png", "models/shape.bin", "models/shape.gltf"};
    const std::vector<assets::Manager::FileReload> files = assets.reload(saved);
    ASSERT_EQ(files.size(), 3U);
    EXPECT_EQ(files[0].reload, (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(files[1].reload, assets::Manager::Reload{});
    EXPECT_EQ(files[2].reload, assets::Manager::Reload{});
    EXPECT_EQ(model.getTextures()[0].getWidth(), 8);

    app.package().setFile("content/models/shape.bin", {0, 0, 0, 0});
    const std::vector<assets::Manager::FileReload> broken = assets.reload(std::span(saved).subspan(1, 1));
    ASSERT_TRUE(broken[0].error.has_value());
    const std::string reason = broken[0].error->what();
    EXPECT_NE(reason.find("models/shape.gltf"), std::string::npos) << reason;
    EXPECT_NE(reason.find("models/shape.bin"), std::string::npos) << reason;
    EXPECT_EQ(model.getTextures()[0].getWidth(), 8);

    save(16);
    EXPECT_EQ(assets.reload("models/shape.bin"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(model.getTextures()[0].getWidth(), 16);

    using Text = std::shared_ptr<std::string>;
    // clang-format off
    const core::Connection notes = assets.addType<Text, std::string, std::string>({
        .name = "note",
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [](std::string text, const assets::Manager::Request&) { return std::make_shared<std::string>(std::move(text)); },
    }, {});
    const core::Connection boards = assets.addType<Text, std::string, std::string>({
        .name = "board",
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return std::string(request.bytes.begin(), request.bytes.end()); },
        .finalize = [&assets](const std::string& note, const assets::Manager::Request&) { return std::make_shared<std::string>(*assets.load<Text>("note", note)); },
        .reload = [&assets](const Text& board, assets::Manager::Request& request) { *board = *assets.load<Text>("note", std::string(request.bytes.begin(), request.bytes.end())); },
    }, {});
    // clang-format on
    app.package().setFile("content/open.board", test::TestFiles::bytes("today.note"));
    app.package().setFile("content/today.note", test::TestFiles::bytes("Rain"));
    const Text board = assets.load<Text>("board", "open.board");
    const Text note = assets.load<Text>("note", "today.note");
    app.package().setFile("content/today.note", test::TestFiles::bytes("Sun"));
    EXPECT_EQ(assets.reload("today.note"), (assets::Manager::Reload{.inPlace = 1, .stale = 1}));
    EXPECT_EQ(*note, "Rain");
    EXPECT_EQ(*board, "Sun");
}

// A copy shows the scene of the file that it asks for, keeps it when the file reloads, and a name that the file lacks is an error.
TEST_F(Model3DTest, PlacesAnyOfItsScenes) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["nodes"] = core::Json::array({core::Json{{"name", "Sun"}, {"mesh", 0}}, core::Json{{"name", "Moon"}, {"mesh", 0}}});
    file.document["scenes"] = core::Json::parse(R"([{"name": "Day", "nodes": [0]}, {"name": "Night", "nodes": [1]}, {"nodes": [0, 1]}])");
    app.package().setFile("content/sky.glb", test::GltfFiles::glb(file));
    const Model3D model = load("sky.glb");
    ASSERT_EQ(model.getScenes().size(), 3U);
    EXPECT_EQ(model.getScene(), 0U);
    EXPECT_EQ(model.getScenes()[2].name, "scene 2");
    EXPECT_TRUE(graphics().instantiate(model, *tree, {}, {}).find("Sun").isValid());
    const nodes3d::Node3D night = graphics().instantiate(model, *tree, {}, {}, "Night");
    EXPECT_TRUE(night.find("Moon").isValid());
    EXPECT_FALSE(night.find("Sun").isValid());
    EXPECT_THROW(graphics().instantiate(model, *tree, {}, {}, "Dawn"), std::invalid_argument);

    file.document["nodes"].push_back(core::Json{{"name", "Star"}, {"mesh", 0}});
    file.document["scenes"][1]["nodes"] = core::Json::array({1, 2});
    app.package().setFile("content/sky.glb", test::GltfFiles::glb(file));
    EXPECT_EQ(app.engine().getAssets().reload("sky.glb"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_TRUE(night.find("Moon").isValid());
    EXPECT_TRUE(night.find("Star").isValid());
    EXPECT_FALSE(night.find("Sun").isValid());
}

// A description names a model as a prefab, changes the nodes of the scene that it picks and saves back to the same text, and the next instance takes a node that the file gained.
TEST_F(Model3DTest, BuildsThePrefabsThatNameIt) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["nodes"] = core::Json::array({core::Json{{"name", "Sun"}, {"mesh", 0}}, core::Json{{"name", "Moon"}, {"mesh", 0}}, core::Json{{"name", "Star"}, {"mesh", 0}}});
    file.document["scenes"] = core::Json::parse(R"([{"name": "Day", "nodes": [0]}, {"name": "Night", "nodes": [1, 2]}])");
    app.package().setFile("content/sky.glb", test::GltfFiles::glb(file));
    const Model3D model = load("sky.glb");
    // clang-format off
    const core::Json description = core::Json::parse(R"({"dimension": 3, "name": "level", "children": [{
        "prefab": "sky.glb", "prefabOptions": {"scene": "Night"}, "name": "sky", "position": [0, 2, 0],
        "nodes": {"Moon": {"position": [1, 0, 0], "components": {"mesh3d": {"castsShadows": false}}, "children": [{"name": "Flag"}, {"prefab": "sky.glb", "prefabOptions": {"scene": "Night"}, "name": "inner"}]}, "Star": false}
    }]})");
    // clang-format on
    auto& nodes = app.engine().getService<nodes::NodesPlugin>();
    const auto build = [&] { return nodes3d::Node3D::from(nodes::NodeSerializer::load(*tree, {}, description, nodes.getComponentTypes(), nodes.getPrefabKinds())); };
    const nodes3d::Node3D level = build();
    const nodes3d::Node3D moon = level.find("sky/Moon");
    ASSERT_TRUE(moon.isValid());
    EXPECT_EQ(moon.getPosition().x, 1.0F);
    EXPECT_TRUE(level.find("sky/Moon/Flag").isValid());
    EXPECT_TRUE(level.find("sky/Moon/inner/Star").isValid());
    EXPECT_FALSE(level.find("sky/Star").isValid());
    EXPECT_FALSE(level.find("sky/Sun").isValid());
    EXPECT_EQ(level.find("sky").getPrefab(), "sky.glb");
    EXPECT_EQ(nodes::NodeSerializer::save(level), description);
    app.frames(1);
    const RenderWorld3D::Instances instances = renderWorld->getInstances();
    EXPECT_EQ(std::ranges::count(instances.meshes, model.getMeshes()[0]), 3);

    file.document["nodes"].push_back(core::Json{{"name", "Comet"}, {"mesh", 0}});
    file.document["scenes"][1]["nodes"] = core::Json::array({1, 2, 3});
    app.package().setFile("content/sky.glb", test::GltfFiles::glb(file));
    EXPECT_EQ(app.engine().getAssets().reload("sky.glb").inPlace, 1U);
    EXPECT_TRUE(build().find("sky/Comet").isValid());
}

// A listener hears of a model once its instance, its copy or its clone stands whole, so it may add to the model or take it away.
TEST_F(Model3DTest, StandsWholeBeforeAListenerHearsOfIt) {
    auto& nodes = app.engine().getService<nodes::NodesPlugin>();
    const nodes3d::Node3D level = tree->add({.name = "level"});
    std::vector<std::string> heard;
    // clang-format off
    static_cast<void>(level.on(nodes::NodeEvent::ChildAdded, [&heard](const nodes::Node& child) {
        nodes3d::Node3D model = nodes3d::Node3D::from(child);
        heard.emplace_back(model.getName());
        if (heard.size() == 1) {
            static_cast<void>(model.add({.name = "badge"}));
        } else {
            model.destroy();
        }
    }));
    // clang-format on
    const core::Json description = core::Json::parse(R"({"dimension": 3, "prefab": "cube.glb", "name": "crate", "children": [{"name": "flag"}]})");
    const auto build = [&] { return nodes::NodeSerializer::load(*tree, level, description, nodes.getComponentTypes(), nodes.getPrefabKinds()); };
    const nodes::Node crate = build();
    EXPECT_TRUE(crate.find("badge").isValid());
    EXPECT_TRUE(crate.find("flag").isValid());
    EXPECT_FALSE(build().isValid());
    EXPECT_FALSE(graphics().instantiate(load("cube.glb"), *tree, level, {.name = "cube"}).isValid());
    EXPECT_FALSE(tree->clone(nodes3d::Node3D::from(crate), level).isValid());
    EXPECT_EQ(level.getChildCount(), 1U);
    EXPECT_EQ(heard, (std::vector<std::string>{"crate", "crate", "cube", "crate"}));
}

// The nodes of each copy match the nodes of the reloaded file by their paths of names, so a node that stays keeps the transform and the children that the app gave it and stays without the light that the app removed, a node that the file lost goes and a node that the file gained joins the copy.
TEST_F(Model3DTest, MatchesTheNodesOfItsCopiesWhenItsFileReloads) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["nodes"] = core::Json::array({core::Json{{"name", "Kept"}, {"mesh", 0}}, core::Json{{"name", "Gone"}, {"mesh", 0}}});
    file.document["scenes"][0]["nodes"] = core::Json::array({0, 1});
    file.document["extensionsUsed"] = {"KHR_lights_punctual"};
    file.document["extensions"]["KHR_lights_punctual"]["lights"] = core::Json::array({core::Json{{"type", "point"}}});
    file.document["nodes"][0]["extensions"]["KHR_lights_punctual"]["light"] = 0;
    app.package().setFile("content/pair.glb", test::GltfFiles::glb(file));
    const Model3D model = load("pair.glb");
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    nodes3d::Node3D kept = root.find("Kept");
    const nodes3d::Node3D gone = root.find("Gone");
    ASSERT_TRUE(kept.isValid());
    ASSERT_TRUE(gone.isValid());
    kept.setPosition({0.0F, 2.0F, 0.0F});
    const nodes3d::Node3D tag = kept.add({.name = "Tag"});
    nodes::Component light = kept.findComponent(graphics().getLightType());
    ASSERT_TRUE(light.isValid());
    light.remove();

    file.document["nodes"][1]["name"] = "Added";
    app.package().setFile("content/pair.glb", test::GltfFiles::glb(file));
    EXPECT_EQ(app.engine().getAssets().reload("pair.glb"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_FALSE(gone.isValid());
    EXPECT_EQ(root.find("Kept"), kept);
    EXPECT_EQ(kept.getPosition().y, 2.0F);
    EXPECT_TRUE(tag.isValid());
    EXPECT_EQ(tag.getParent(), kept);
    EXPECT_FALSE(kept.findComponent(graphics().getLightType()).isValid());

    const nodes3d::Node3D added = root.find("Added");
    ASSERT_TRUE(added.isValid());
    EXPECT_EQ(added.getParent(), root);
    EXPECT_TRUE(added.findComponent(graphics().getMeshType()).isValid());
    app.frames(1);
    EXPECT_EQ(renderWorld->size(), 2U);
}

// A node that the file hides is placed hidden, the selectability and hoverability of the nodes reach the model, and the model keeps the metadata of its file.
TEST_F(Model3DTest, PlacesTheVisibilityOfNodesAndKeepsTheMetadataOfTheFile) {
    const Model3D model = load("node-metadata.glb");
    EXPECT_EQ(model.getMetadata().at("dc:title"), "Boxes");
    ASSERT_EQ(model.getNodes().size(), 3U);
    EXPECT_FALSE(model.getNodes()[2].selectable);
    EXPECT_FALSE(model.getNodes()[2].hoverable);
    EXPECT_TRUE(model.getNodes()[0].selectable);

    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    EXPECT_TRUE(root.find("Shown").isVisible());
    EXPECT_FALSE(root.find("Hidden").isVisible());
    app.frames(1);
    EXPECT_EQ(renderWorld->size(), 3U);
    EXPECT_TRUE(load("cube.glb").getMetadata().is_null());
}

// A node of `MSFT_lod` draws one mesh in the place of its own, whose levels are the meshes of its levels, which leave the list of the model, each level below the square root of the share of the screen of the file with the level of the same place of its material, and the share past its levels leaves the mesh for nothing.
TEST_F(Model3DTest, DrawsTheLevelsOfANodeAsTheLevelsOfItsMesh) {
    const Model3D model = load("lod.glb");
    ASSERT_EQ(model.getMeshes().size(), 1U);
    ASSERT_EQ(model.getNodes()[0].mesh, std::optional<std::size_t>{0});
    const Mesh3D& rock = model.getMeshes()[0];
    ASSERT_EQ(rock.getSubmeshes().size(), 1U);
    EXPECT_EQ(rock.getSubmeshes()[0].indexCount, 36U);

    const std::span<const MeshData3D::Lod> lods = rock.getLods();
    ASSERT_EQ(lods.size(), 3U);
    EXPECT_NEAR(lods[0].screenSize, 0.5F, 1.0e-6F);
    EXPECT_NEAR(lods[1].screenSize, 0.2F, 1.0e-6F);
    EXPECT_NEAR(lods[2].screenSize, 0.05F, 1.0e-6F);
    ASSERT_EQ(lods[0].submeshes.size(), 1U);
    EXPECT_EQ(lods[0].submeshes[0].indexCount, 36U);
    ASSERT_EQ(lods[1].submeshes.size(), 1U);
    EXPECT_EQ(lods[1].submeshes[0].indexCount, 3U);
    EXPECT_TRUE(lods[2].submeshes.empty());

    // Every level draws the material of the file, and a far level its lower level of that material.
    const std::span<const Material3D> slots = model.getMeshMaterials(0);
    const std::span<const Material3D> materials = model.getMaterials();
    EXPECT_TRUE(slots[rock.getSubmeshes()[0].material] == materials[0]);
    EXPECT_TRUE(slots[lods[0].submeshes[0].material] == materials[1]);
    EXPECT_TRUE(slots[lods[1].submeshes[0].material] == materials[2]);
}

// The levels that a build adds name the vertices of their mesh, which the mesh then holds once, and each level draws the corners that the file gives it with the material slots of the mesh, so the materials that an app gives the mesh reach every level. A mesh that a node draws alone keeps its place beside the one with levels.
TEST_F(Model3DTest, SharesTheVerticesOfAMeshWithItsLevels) {
    test::GltfFiles::File file = unpack("lod.glb");
    core::Json& meshes = file.document["meshes"];
    for (const std::size_t level : {1U, 2U}) {
        meshes[level]["primitives"][0]["attributes"] = meshes[0]["primitives"][0]["attributes"];
    }
    file.document["materials"][0].erase("extensions");
    for (core::Json& mesh : meshes) {
        mesh["primitives"].push_back(mesh["primitives"][0]);
        mesh["primitives"][1]["material"] = 1;
    }
    file.document["nodes"][0]["extensions"]["HAYLEN_lod_errors"]["errors"] = {0.001, 0.02};
    file.document["extensionsUsed"].push_back("HAYLEN_lod_errors");

    const ModelData3D data = make(file);
    ASSERT_EQ(data.meshes.size(), 1U);
    const MeshData3D& rock = data.meshes[0].data;
    EXPECT_EQ(rock.getVertexCount(), 48U);
    ASSERT_EQ(rock.lods.size(), 3U);
    EXPECT_EQ(rock.indices.size(), 150U);
    EXPECT_FLOAT_EQ(rock.lods[1].error, 0.02F);
    EXPECT_EQ(rock.lods[1].trianglesBefore, 24U);
    EXPECT_EQ(data.meshes[0].materials, (std::vector<std::optional<std::size_t>>{0, 1}));
    for (const std::size_t level : {0U, 1U}) {
        ASSERT_EQ(rock.lods[level].submeshes.size(), 2U);
        EXPECT_EQ(rock.lods[level].submeshes[0].material, 0U);
        EXPECT_EQ(rock.lods[level].submeshes[1].material, 1U);
    }
    EXPECT_EQ(rock.lods[1].submeshes[0].indexCount, 3U);
    EXPECT_LT(rock.getCorner(rock.lods[1].submeshes[0].firstIndex + 2), 24U);

    file.document["nodes"].push_back({{"name", "Alone"}, {"mesh", 0}});
    file.document["scenes"][0]["nodes"].push_back(3);
    const ModelData3D both = make(file);
    ASSERT_EQ(both.meshes.size(), 2U);
    EXPECT_TRUE(both.meshes[both.nodes[3].mesh.value()].data.lods.empty());
    EXPECT_EQ(both.meshes[both.nodes[0].mesh.value()].data.lods.size(), 3U);
}

// The shares of the screen of a file are a hint, so a node whose shares are too few, out of order or not below 1 loads and draws its first level at every distance, as one without shares does, and the log names the file and the node.
TEST_F(Model3DTest, DrawsTheFirstLevelOfANodeWhoseSharesOfTheScreenGiveNoOrder) {
    for (const core::Json& shares : {core::Json::array({0.25}), core::Json::array({0.04, 0.25}), core::Json::array({1.0, 0.25})}) {
        test::GltfFiles::File file = unpack("lod.glb");
        file.document["nodes"][0]["extras"]["MSFT_screencoverage"] = shares;
        std::vector<std::string> warnings;
        // clang-format off
        test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
            if (level == core::Log::Level::Warning) {
                warnings.emplace_back(line);
            }
        });
        // clang-format on

        const ModelData3D data = make(file);
        listener.stop();

        EXPECT_EQ(data.nodes.at(0).mesh, file.document["nodes"][0]["mesh"].get<std::size_t>()) << shares;
        EXPECT_TRUE(data.meshes.at(data.nodes[0].mesh.value()).data.lods.empty()) << shares;
        ASSERT_EQ(warnings.size(), 1U) << shares;
        EXPECT_NE(warnings.front().find("node 0 of the glTF file \"models/changed.glb\""), std::string::npos) << warnings.front();
    }
}

// The graphs of `KHR_texture_procedurals` paint the textures of their materials, in both forms of the file, as a texture of a slot and as a layer of the maps, while a graph that a texture cannot show leaves its texture with the image of the file.
TEST_F(Model3DTest, PaintsTheProceduralGraphsOfItsMaterials) {
    const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
    const ModelData3D data = ModelData3D::fromGltf(gltf::GltfReader3D::read(*files, "texture-procedural.glb"), {.maxTextureSize = 4096}, kDecoders, {.proceduralSize = 64});
    ASSERT_EQ(data.materials.size(), 3U);

    const ModelData3D::Material& floor = data.materials[0];
    const graphics::Image& checkers = data.textures.at(floor.baseColorTexture.value()).image.getImage();
    EXPECT_EQ(checkers.getWidth(), 64);
    EXPECT_EQ(checkers.getPixel(8, 8), math::Color::fromRgba8(0, 0, 255));
    EXPECT_EQ(checkers.getPixel(24, 8), math::Color::fromRgba8(255, 0, 0));

    // A graph reads an image of the type of a color as light, so half of the values 200 and 100 of sRGB are the plain values 74 and 16.
    const ModelData3D::Material& cloth = data.materials[1];
    EXPECT_EQ(data.textures.at(cloth.metallicRoughnessTexture.value()).image.getImage().getPixel(8, 8), math::Color::fromRgba8(0, 74, 16));
    ASSERT_NE(cloth.maps, nullptr);
    EXPECT_EQ(cloth.maps->width, 64);
    EXPECT_LT(cloth.maps->pixels[0], 4);
    EXPECT_GT(cloth.maps->pixels[63 * 4], 251);

    EXPECT_EQ(data.textures.at(data.materials[2].baseColorTexture.value()).image.getImage().getPixel(0, 0), math::Color::fromRgba8(128, 128, 128));
    // The workers of a job system share the rows and paint the same images.
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    const ModelData3D shared = ModelData3D::fromGltf(gltf::GltfReader3D::read(*files, "texture-procedural.glb"), {.maxTextureSize = 4096}, kDecoders, {.proceduralSize = 64, .jobs = &jobs});
    EXPECT_TRUE(std::ranges::equal(shared.textures.at(shared.materials[0].baseColorTexture.value()).image.getImage().getPixels(), checkers.getPixels()));
    EXPECT_EQ(shared.materials[1].maps->pixels, cloth.maps->pixels);

    EXPECT_EQ(data.proceduralNotes, (std::vector<std::string>{"The procedural graph 2 \"World\" of the glTF file \"texture-procedural.glb\" does not show, and its textures keep the images of the file: its node 0 \"place\" reads the position of the surface."}));

    // A device of small textures paints fewer texels than the load asks for, which a sentence tells.
    const ModelData3D small = ModelData3D::fromGltf(gltf::GltfReader3D::read(*files, "texture-procedural.glb"), {.maxTextureSize = 32}, kDecoders, {.proceduralSize = 64});
    EXPECT_EQ(small.textures.at(small.materials[0].baseColorTexture.value()).image.getImage().getWidth(), 32);
    EXPECT_EQ(small.proceduralNotes.front(), "The procedural graph 0 \"Checkers\" of the glTF file \"texture-procedural.glb\" paints 32 texels along each side of a repeat of its texture instead of the 64 that \"proceduralSize\" asks for, since more would take too much work or a larger texture than Haylen paints.");
}

// The image-based light of the scene of a file becomes the environment of its model: a sky of its sharp faces in linear light, RGBD faces divided by their alpha, ambient harmonics of the radiance that its irradiance gives through the cosine lobe of each band, its intensity for both, and its whole rotation, here a tilt of a quarter turn around the x axis.
TEST_F(Model3DTest, GivesTheImageLightOfItsSceneAsAnEnvironment) {
    const ModelData3D data = read("image-light.glb");
    ASSERT_TRUE(data.environment);
    const ModelData3D::Environment& light = *data.environment;
    const math::Quat tilt = math::Quat::fromAxisAngle(math::Vec3::right(), std::numbers::pi_v<float> / 2.0F);
    EXPECT_TRUE(math::Quat::approximately(light.rotation, tilt));
    EXPECT_NEAR(light.harmonics[0].x, 1.0F, 1.0e-5F);
    EXPECT_NEAR(light.harmonics[0].y, 0.5F, 1.0e-5F);
    EXPECT_NEAR(light.harmonics[1].x, 1.0F, 1.0e-5F);
    EXPECT_FLOAT_EQ(light.harmonics[2].x, 0.0F);

    // The orange face of high dynamic range holds twice its color, which its alpha of one half divides out.
    const graphics::TextureImage& orange = data.textures.at(light.faces[0]).image;
    ASSERT_EQ(orange.getFormat(), gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_EQ(orange.getWidth(), 16);
    const float alpha = 128.0F / 255.0F;
    const math::Color half{alpha, 0.0F, 0.0F, 1.0F};
    EXPECT_NEAR(math::HalfFloat::toFloat(orange.getHalfLevels().front()[0]), 1.0F / alpha, 0.01F);
    EXPECT_NEAR(math::HalfFloat::toFloat(orange.getHalfLevels().front()[1]), half.getLinear().r / alpha, 0.01F);
    EXPECT_FLOAT_EQ(math::HalfFloat::toFloat(orange.getHalfLevels().front()[3]), 1.0F);

    const Model3D model = load("image-light.glb");
    ASSERT_TRUE(model.getEnvironment());
    const lighting3d::Environment3D::Options& options = model.getEnvironment()->getOptions();
    EXPECT_EQ(options.sky, lighting3d::Environment3D::Sky::Faces);
    EXPECT_EQ(options.ambient, lighting3d::Environment3D::Ambient::Harmonics);
    EXPECT_FLOAT_EQ(options.intensity, 2.0F);
    EXPECT_FLOAT_EQ(options.ambientIntensity, 2.0F);
    EXPECT_TRUE(math::Quat::approximately(options.rotation, tilt));
    EXPECT_EQ(options.resolution, 16);
    EXPECT_TRUE(options.faces[0] == model.getTextures()[light.faces[0]]);
    EXPECT_FALSE(load("cube.glb").getEnvironment());
}

// The probes that a bake left in a file light and mirror every copy of the model, and what a reflection probe shows turns with the copy.
TEST_F(Model3DTest, GivesTheBakedProbesOfItsFileToItsNodes) {
    test::GltfFiles::File file = unpack("image-light.glb");
    core::Json& document = file.document;
    std::vector<float> values(std::size_t{8} * 9 * 3);
    for (std::size_t value = 0; value < values.size(); ++value) {
        values[value] = static_cast<float>(value);
    }

    const std::size_t light = test::GltfFiles::addAccessor(file, values, "VEC3", values.size() / 3);
    document["extensionsUsed"] = {"EXT_lights_image_based", "HAYLEN_light_probes", "HAYLEN_reflection_probe"};
    // clang-format off
    document["nodes"].push_back(core::Json::parse(R"({"name": "Room", "extensions": {
        "HAYLEN_light_probes": {"size": [4, 3, 5], "counts": [2, 2, 2], "blendDistance": 0.25},
        "HAYLEN_reflection_probe": {"size": [4, 3, 5], "captureOffset": [0.5, 0, -1], "blendDistance": 0.25, "resolution": 16, "faces": [0, 1, 2, 3, 4, 5], "intensity": 1.5}
    }})"));
    // clang-format on
    document["nodes"][1]["extensions"]["HAYLEN_light_probes"]["harmonics"] = light;
    document["scenes"][0]["nodes"].push_back(1);
    app.package().setFile("content/room.glb", test::GltfFiles::glb(file));
    const Model3D model = load("room.glb");
    const nodes3d::Node3D room = graphics().instantiate(model, *tree, {}, {}).find("Room");

    const lighting3d::LightProbeGrid3D grid = graphics().getLightProbeGrid(room.findComponent(graphics().getLightProbeGridType()));
    EXPECT_EQ(grid.size, (math::Vec3{4.0F, 3.0F, 5.0F}));
    EXPECT_EQ(grid.blendDistance, 0.25F);
    ASSERT_TRUE(grid.probes);
    EXPECT_EQ(grid.probes->getHarmonics()[1].colors[2], (math::Vec3{33.0F, 34.0F, 35.0F}));

    const lighting3d::ReflectionProbe3D probe = graphics().getReflectionProbe(room.findComponent(graphics().getReflectionProbeType()));
    EXPECT_EQ(probe.size, (math::Vec3{4.0F, 3.0F, 5.0F}));
    EXPECT_EQ(probe.captureOffset, (math::Vec3{0.5F, 0.0F, -1.0F}));
    EXPECT_EQ(probe.blendDistance, 0.25F);
    EXPECT_TRUE(probe.turnsEnvironment);
    ASSERT_TRUE(probe.environment);
    const lighting3d::Environment3D::Options& shown = probe.environment->getOptions();
    EXPECT_EQ(shown.sky, lighting3d::Environment3D::Sky::Faces);
    EXPECT_EQ(shown.intensity, 1.5F);
    EXPECT_EQ(shown.resolution, 16);
    EXPECT_TRUE(shown.faces[5] == model.getTextures().back());
}

// The copies of a node of `EXT_mesh_gpu_instancing` become the batch of its mesh component, each its translation times its rotation times its scale in the space of the node, and the app takes the batch back.
TEST_F(Model3DTest, PlacesTheCopiesOfANodeAsTheBatchOfItsMesh) {
    const Model3D model = load("instancing.glb");
    const std::vector<math::Mat4>& copies = model.getNodes()[0].copies;
    ASSERT_EQ(copies.size(), 3U);
    EXPECT_EQ(copies[1], math::Mat4::compose({2.0F, 0.0F, 0.0F}, math::Quat{}, {1.0F, 2.0F, 1.0F}));
    const math::Vec4 turned = copies[2] * math::Vec4{1.0F, 0.0F, 0.0F, 1.0F};
    EXPECT_NEAR(turned.x, 4.0F, 1.0e-3F);
    EXPECT_NEAR(turned.z, -0.5F, 1.0e-3F);
    EXPECT_TRUE(model.getNodes()[1].copies.empty());

    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    const nodes::Component fence = root.find("Fence").findComponent(graphics().getMeshType());
    EXPECT_TRUE(graphics().isBatched(fence));
    EXPECT_EQ(graphics().getBatch(fence).size(), 3U);
    EXPECT_FALSE(graphics().isBatched(root.find("Single").findComponent(graphics().getMeshType())));
    app.frames(1);
    EXPECT_EQ(std::ranges::count_if(renderWorld->getInstances().batches, [](const RenderWorld3D::Batch& batch) { return batch.batched; }), 1);

    graphics().clearBatch(fence);
    app.frames(1);
    EXPECT_FALSE(graphics().isBatched(fence));
    EXPECT_EQ(std::ranges::count_if(renderWorld->getInstances().batches, [](const RenderWorld3D::Batch& batch) { return batch.batched; }), 0);
}

// A model of a file of doubles takes them as the floats that the GPU and the animators work in, its mesh around the radius of the Earth and its clip.
TEST_F(Model3DTest, TakesTheDoublesOfItsFileAsFloats) {
    const Model3D model = load("float64.glb");
    ASSERT_EQ(model.getMeshes().size(), 1U);
    EXPECT_EQ(model.getMeshes()[0].getBox().max, (math::Vec3{6378138.0F, 1.0F, 0.0F}));
    ASSERT_EQ(model.getClips().size(), 1U);
    EXPECT_EQ(model.getClips()[0]->getDuration(), 1.0F);
}

// A copy of a model shows the materials of a variant of its file and goes back to the materials of the file, a material that the app gave its mesh stays, and the copy keeps its variant when the file reloads.
TEST_F(Model3DTest, ShowsTheVariantsOfTheMaterialsOfACopy) {
    const Model3D model = load("material-variants.glb");
    EXPECT_EQ(std::vector<std::string>(model.getMaterialVariants().begin(), model.getMaterialVariants().end()), (std::vector<std::string>{"Red", "Blue", "Green"}));
    EXPECT_EQ(model.findMaterialVariant("Green"), std::optional<std::size_t>{2});
    EXPECT_EQ(model.getMeshMaterials(0, 0)[0], model.getMaterials()[0]);
    EXPECT_EQ(model.getMeshMaterials(0, 1)[0], model.getMaterials()[1]);

    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    // clang-format off
    const auto shown = [this] {
        app.frames(1);
        return renderWorld->getInstances().materials[0][0];
    };
    // clang-format on
    EXPECT_EQ(shown(), model.getMaterials()[0]);
    graphics().setMaterialVariant(root, "Blue");
    EXPECT_EQ(graphics().getMaterialVariant(root), "Blue");
    EXPECT_EQ(shown(), model.getMaterials()[1]);
    EXPECT_THROW(graphics().setMaterialVariant(root, "Purple"), std::invalid_argument);
    EXPECT_THROW(graphics().setMaterialVariant(root.getChildren()[0], "Blue"), std::invalid_argument);

    EXPECT_EQ(app.engine().getAssets().reload("material-variants.glb"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(graphics().getMaterialVariant(root), "Blue");
    EXPECT_EQ(shown(), model.getMaterials()[1]);

    graphics().setMaterialVariant(root, "");
    EXPECT_EQ(shown(), model.getMaterials()[0]);
    const Material3D own = Material3D::create({.roughness = 0.2F});
    const nodes::Component box = root.getChildren()[0].findComponent(graphics().getMeshType());
    graphics().setMesh(box, model.getMeshes()[0], {own});
    graphics().setMaterialVariant(root, "Green");
    EXPECT_EQ(shown(), own);
}

// A mesh component of a model starts from the morph weights of its node, which the app replaces through it, and refuses weights that its mesh cannot take.
TEST_F(Model3DTest, SetsTheMorphWeightsOfAMeshComponent) {
    const nodes3d::Node3D root = graphics().instantiate(load("morph.glb"), *tree, {}, {});
    const nodes::Component face = root.getChildren()[0].findComponent(graphics().getMeshType());
    const std::span<const float> starts = graphics().getMorphWeights(face);
    EXPECT_EQ(std::vector<float>(starts.begin(), starts.end()), (std::vector<float>{0.25F, 0.75F}));

    graphics().setMorphWeights(face, std::array{1.0F, 0.0F});
    app.frames(1);
    ASSERT_EQ(renderWorld->size(), 1U);
    EXPECT_EQ(renderWorld->getInstances().morphWeights[0], (std::vector<float>{1.0F, 0.0F}));
    EXPECT_THROW(graphics().setMorphWeights(face, std::array{1.0F}), std::invalid_argument);
    EXPECT_THROW(graphics().setMorphWeights(face, std::array{std::nanf(""), 0.0F}), std::invalid_argument);
    EXPECT_THROW(graphics().setMorphWeights(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()), {}), std::invalid_argument);
}

// A character becomes a root with an animator of its skeleton and clip, and its skinned body is a node under the root that draws once a frame runs.
TEST_F(Model3DTest, PlacesACharacterInATree) {
    const Model3D model = load("character.glb");
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {.position = {2.0F, 0.0F, 0.0F}});
    EXPECT_EQ(root.getName(), "character.glb");
    EXPECT_EQ(root.getPosition().x, 2.0F);

    const animation3d::Animation3DPlugin& animation = app.engine().getService<animation3d::Animation3DPlugin>();
    const animation3d::Animator3D animator(root.findComponent(animation.getAnimatorType()));
    EXPECT_EQ(animator.getSkeleton(), model.getSkeleton());
    ASSERT_EQ(animator.getClips().size(), 1U);
    EXPECT_EQ(animator.getClips()[0]->getName(), "Wave");

    const std::vector<nodes3d::Node3D> children = root.getChildren();
    ASSERT_EQ(children.size(), 1U);
    EXPECT_EQ(children[0].getName(), "Body");
    EXPECT_TRUE(children[0].findComponent(graphics().getMeshType()).isValid());

    app.frames(1);
    EXPECT_EQ(renderWorld->size(), 1U);
}

// A spline that swings past the values of a material between two keys plays the nearest one without a word, and a key of the file outside them plays the same way with one warning. A cutoff above 1 is no such key, and an index of refraction of 0 takes no animation.
TEST_F(Model3DTest, KeepsAnAnimatedMaterialInsideItsValues) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    constexpr std::array<float, 2> kTimes{0.0F, 1.0F};
    constexpr std::array<float, 6> kSwinging{0.0F, 1.0F, 1.0F, 0.0F, 0.9F, 0.0F};
    constexpr std::array<float, 2> kWrong{0.5F, 1.5F};
    const std::size_t times = test::GltfFiles::addAccessor(file, kTimes, "SCALAR", 2);
    const std::size_t swinging = test::GltfFiles::addAccessor(file, kSwinging, "SCALAR", 6);
    const std::size_t wrong = test::GltfFiles::addAccessor(file, kWrong, "SCALAR", 2);
    core::Json& document = file.document;
    document["accessors"][times]["min"] = {0.0};
    document["accessors"][times]["max"] = {1.0};
    document["materials"] = core::Json::array({core::Json{{"alphaMode", "MASK"}, {"extensions", {{"KHR_materials_ior", {{"ior", 0}}}}}}});
    document["meshes"][0]["primitives"][0]["material"] = 0;
    document["extensionsUsed"] = {"KHR_animation_pointer", "KHR_materials_ior"};
    // clang-format off
    const auto key = [](const char* property) {
        const std::string pointer = std::string("/materials/0/") + property;
        return core::Json{{"sampler", 0}, {"target", {{"path", "pointer"}, {"extensions", {{"KHR_animation_pointer", {{"pointer", pointer}}}}}}}};
    };
    // clang-format on
    const core::Json channels = core::Json::array({key("pbrMetallicRoughness/roughnessFactor")});
    document["animations"] = core::Json::array();
    document["animations"].push_back({{"name", "Swing"}, {"samplers", core::Json::array({core::Json{{"input", times}, {"output", swinging}, {"interpolation", "CUBICSPLINE"}}})}, {"channels", channels}});
    document["animations"].push_back({{"name", "Wrong"}, {"samplers", core::Json::array({core::Json{{"input", times}, {"output", wrong}}})}, {"channels", channels}});
    document["animations"].push_back({{"name", "Hide"}, {"samplers", core::Json::array({core::Json{{"input", times}, {"output", wrong}}})}, {"channels", core::Json::array({key("alphaCutoff"), key("extensions/KHR_materials_ior/ior")})}});
    app.package().setFile("content/paint.glb", test::GltfFiles::glb(file));

    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on
    const nodes3d::Node3D root = graphics().instantiate(load("paint.glb"), *tree, {}, {});
    animation3d::Animator3D animator(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    animator.setPaused(true);
    // clang-format off
    const auto show = [&](const char* clip, float time) {
        animator.setClip(clip);
        animator.setTime(time);
        app.frames(1);
        return renderWorld->getInstances().materials[0][0].getOptions();
    };
    // clang-format on
    EXPECT_EQ(show("Swing", 0.5F).roughness, 1.0F);
    EXPECT_EQ(show("Wrong", 0.75F).roughness, 1.0F);
    EXPECT_EQ(show("Wrong", 0.0F).roughness, 0.5F);
    const Material3D::Options hidden = show("Hide", 0.75F);
    EXPECT_FLOAT_EQ(hidden.alphaCutoff, 1.25F);
    EXPECT_GT(hidden.ior, 1000.0F);
    ASSERT_EQ(app.engine().getError(), nullptr) << app.engine().getError()->what();
    listener.stop();
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_NE(warnings[0].find("The animation 1 of the glTF file \"paint.glb\" keys \"/materials/0/pbrMetallicRoughness/roughnessFactor\" with the value 1.5, which must lie from 0 to 1"), std::string::npos) << warnings[0];
}

// A clip of a file whose curves pass the values that a light or a camera takes plays the nearest ones, also where one property bounds another, and a key outside them is told once, however many nodes hold the light.
TEST_F(Model3DTest, KeepsAnimatedLightsAndCamerasInsideTheirValues) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    core::Json& document = file.document;
    document["cameras"] = {{{"type", "perspective"}, {"perspective", {{"yfov", 1.0}, {"znear", 0.1}, {"zfar", 10.0}}}}, {{"type", "orthographic"}, {"orthographic", {{"xmag", 1.0}, {"ymag", 1.0}, {"znear", 0.5}, {"zfar", 10.0}}}}};
    document["extensions"]["KHR_lights_punctual"]["lights"] = core::Json::array({core::Json{{"type", "spot"}, {"intensity", 1.0}, {"range", 1.0}, {"spot", {{"innerConeAngle", 0.2}, {"outerConeAngle", 0.8}}}}});
    document["extensionsUsed"] = {"KHR_animation_pointer", "KHR_lights_punctual"};
    const core::Json light{{"KHR_lights_punctual", {{"light", 0}}}};
    document["nodes"].push_back({{"name", "Lens"}, {"camera", 0}});
    document["nodes"].push_back({{"name", "Plan"}, {"camera", 1}});
    document["nodes"].push_back({{"name", "Spot"}, {"extensions", light}});
    document["nodes"].push_back({{"name", "Twin"}, {"extensions", light}});
    document["scenes"][0]["nodes"] = {0, 1, 2, 3, 4};
    constexpr std::array<float, 2> kTimes{0.0F, 1.0F};
    const std::size_t times = test::GltfFiles::addAccessor(file, kTimes, "SCALAR", 2);
    document["accessors"][times]["min"] = {0.0};
    document["accessors"][times]["max"] = {1.0};
    document["animations"] = core::Json::array();

    // clang-format off
    const auto addClip = [&](const char* name) {
        document["animations"].push_back({{"name", name}, {"samplers", core::Json::array()}, {"channels", core::Json::array()}});
    };
    const auto addChannel = [&](const std::string& pointer, std::size_t output, const char* interpolation) {
        core::Json& clip = document["animations"].back();
        clip["samplers"].push_back({{"input", times}, {"output", output}, {"interpolation", interpolation}});
        clip["channels"].push_back({{"sampler", clip["samplers"].size() - 1}, {"target", {{"path", "pointer"}, {"extensions", {{"KHR_animation_pointer", {{"pointer", pointer}}}}}}}});
    };
    // A spline from a value back to it that passes the value plus a quarter of the slope halfway.
    const auto addSwing = [&](const std::string& pointer, float value, float slope) {
        addChannel(pointer, test::GltfFiles::addAccessor(file, std::array{0.0F, value, slope, -slope, value, 0.0F}, "SCALAR", 6), "CUBICSPLINE");
    };
    const auto addLine = [&](const std::string& pointer, float from, float to) {
        addChannel(pointer, test::GltfFiles::addAccessor(file, std::array{from, to}, "SCALAR", 2), "LINEAR");
    };
    // clang-format on

    const std::string lamp = "/extensions/KHR_lights_punctual/lights/0/";
    addClip("Swing");
    addSwing(lamp + "intensity", 1.0F, -8.0F);
    addSwing(lamp + "range", 1.0F, -8.0F);
    addSwing(lamp + "spot/innerConeAngle", 0.2F, -4.0F);
    addSwing(lamp + "spot/outerConeAngle", 1.0F, 4.0F);
    addChannel(lamp + "color", test::GltfFiles::addAccessor(file, std::array{0.0F, 0.0F, 0.0F, 0.5F, 1.0F, 1.0F, -8.0F, 0.0F, 0.0F, 8.0F, 0.0F, 0.0F, 0.5F, 1.0F, 1.0F, 0.0F, 0.0F, 0.0F}, "VEC3", 6), "CUBICSPLINE");
    addSwing("/cameras/0/perspective/yfov", 3.0F, 4.0F);
    addSwing("/cameras/0/perspective/znear", 0.1F, -4.0F);
    addSwing("/cameras/1/orthographic/ymag", 1.0F, -8.0F);
    addSwing("/cameras/1/orthographic/znear", 0.5F, -8.0F);
    addClip("Cross");
    addSwing(lamp + "spot/innerConeAngle", 0.2F, 4.0F);
    addLine(lamp + "spot/outerConeAngle", 0.8F, 0.8F);
    addSwing("/cameras/0/perspective/zfar", 10.0F, -80.0F);
    addClip("Widen");
    addLine(lamp + "spot/innerConeAngle", 0.2F, 0.9F);
    addLine(lamp + "spot/outerConeAngle", 0.4F, 1.2F);
    addClip("Wrong");
    addLine(lamp + "intensity", 2.0F, -1.0F);
    app.package().setFile("content/parts.glb", test::GltfFiles::glb(file));

    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on
    const nodes3d::Node3D root = graphics().instantiate(load("parts.glb"), *tree, {}, {});
    nodes::Component spot = root.find("Spot").findComponent(graphics().getLightType());
    const nodes::Component lens = root.find("Lens").findComponent(graphics().getCameraType());
    const nodes::Component plan = root.find("Plan").findComponent(graphics().getCameraType());
    spot.set("castsShadows", core::Variant::fromBool(true));
    animation3d::Animator3D animator(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    animator.setPaused(true);
    // clang-format off
    const auto show = [&](const char* clip, float time) {
        animator.setClip(clip);
        animator.setTime(time);
        app.frames(1);
        ASSERT_EQ(app.engine().getError(), nullptr) << clip << ": " << app.engine().getError()->what();
    };
    // clang-format on

    show("Swing", 0.5F);
    const lighting3d::Light3D dark = graphics().getLight(spot);
    EXPECT_EQ(dark.intensity, 0.0F);
    EXPECT_EQ(dark.color.r, 0.0F);
    EXPECT_GT(dark.range, 0.0F);
    EXPECT_LT(dark.range, 1e-6F);
    EXPECT_EQ(dark.innerConeAngle, 0.0F);
    EXPECT_NEAR(dark.outerConeAngle, math::Math::kHalfPi, 1e-6F);
    EXPECT_NEAR(graphics().getCamera(lens).fieldOfView, math::Math::kPi, 1e-6F);
    EXPECT_GT(graphics().getCamera(lens).nearPlane, 0.0F);
    EXPECT_GT(graphics().getCamera(plan).orthographicSize, 0.0F);
    EXPECT_LT(graphics().getCamera(plan).orthographicSize, 1e-6F);
    EXPECT_EQ(graphics().getCamera(plan).nearPlane, 0.0F);

    // The far plane alone moves, so it stops at the near one, which the clip before left where its last key put it.
    show("Swing", 0.0F);
    show("Cross", 0.5F);
    EXPECT_EQ(graphics().getLight(spot).outerConeAngle, 0.8F);
    EXPECT_NEAR(graphics().getLight(spot).innerConeAngle, 0.8F, 1e-6F);
    EXPECT_EQ(graphics().getCamera(lens).nearPlane, 0.1F);
    EXPECT_NEAR(graphics().getCamera(lens).farPlane, 0.1F, 1e-6F);
    EXPECT_GT(graphics().getCamera(lens).farPlane, 0.1F);

    // Both angles grow past the outer one of the frame before in one step, which is no crossed pair.
    show("Widen", 0.0F);
    show("Widen", 1.0F);
    EXPECT_EQ(graphics().getLight(spot).innerConeAngle, 0.9F);
    EXPECT_EQ(graphics().getLight(spot).outerConeAngle, 1.2F);

    show("Wrong", 1.0F);
    EXPECT_EQ(graphics().getLight(spot).intensity, 0.0F);
    listener.stop();
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_NE(warnings[0].find("keys \"/extensions/KHR_lights_punctual/lights/0/intensity\" with the value -1, which must be 0 or more"), std::string::npos) << warnings[0];
}

// A mesh starts from the morph weights of its node, and the animation of the weights of the file moves them as the animator plays it, crossfading into the weights of a clip that keys the same node.
TEST_F(Model3DTest, AnimatesTheMorphWeightsOfAMesh) {
    const Model3D model = load("morph.glb");
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    app.frames(1);
    ASSERT_EQ(renderWorld->size(), 1U);
    EXPECT_EQ(renderWorld->getInstances().morphWeights[0], (std::vector<float>{0.25F, 0.75F}));

    const animation3d::Animation3DPlugin& animation = app.engine().getService<animation3d::Animation3DPlugin>();
    animation3d::Animator3D animator(root.findComponent(animation.getAnimatorType()));
    animator.setClip("animation 0");
    animator.setPaused(true);
    animator.setTime(0.5F);
    app.frames(1);
    const nodes3d::Node3D quad = root.find("Quad");
    ASSERT_EQ(animator.getMorphWeights(quad).size(), 2U);
    EXPECT_NEAR(renderWorld->getInstances().morphWeights[0][0], 0.5F, 1e-5F);
    EXPECT_NEAR(renderWorld->getInstances().morphWeights[0][1], 0.5F, 1e-5F);
    EXPECT_TRUE(animator.getMorphWeights(root).empty());

    const animation3d::Track3D held({.target = "Quad", .property = "weights", .type = animation3d::Track3D::Type::Weights, .times = {0.0F, 1.0F}, .values = {1.0F, 1.0F, 1.0F, 1.0F}});
    animator.addClip(std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "Held", .tracks = {held}})));
    animation3d::Animator3D::StateGraphTarget states(animator);
    states.play("Held", 0.0F, {.seconds = 1.0F});
    animator.setPaused(false);
    app.frames(1, 0.1);

    // The clip that fades out plays on, from the weights at its half to those a tenth of a second later, and the clip that comes in has a tenth of the share.
    const std::vector<float> mixed = renderWorld->getInstances().morphWeights[0];
    EXPECT_NEAR(mixed[0], (0.9F * 0.6F) + (0.1F * 1.0F), 1e-4F);
    EXPECT_NEAR(mixed[1], (0.9F * 0.4F) + (0.1F * 1.0F), 1e-4F);
}

// A character with a skin and a morph target takes both from the one clip of its file, so its instance holds the bent joints and the weight of the target in the same frame.
TEST_F(Model3DTest, BendsAndMorphsACharacterInOneFrame) {
    const nodes3d::Node3D root = graphics().instantiate(load("character-morph.glb"), *tree, {}, {});
    animation3d::Animator3D animator(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    animator.setClip("Wave");
    animator.setPaused(true);
    animator.setTime(0.0F);
    app.frames(1);
    ASSERT_EQ(renderWorld->size(), 1U);
    const std::vector<float> straight = renderWorld->getInstances().palettes[0];
    ASSERT_FALSE(straight.empty());
    EXPECT_EQ(renderWorld->getInstances().morphWeights[0], std::vector<float>{0.0F});

    animator.setTime(0.5F);
    app.frames(1);
    EXPECT_NE(renderWorld->getInstances().palettes[0], straight);
    ASSERT_EQ(renderWorld->getInstances().morphWeights[0].size(), 1U);
    EXPECT_NEAR(renderWorld->getInstances().morphWeights[0][0], 1.0F, 1e-5F);
}

// The node of a character that an app gives another mesh, without joints or morph targets, shows that mesh as it is while the clip plays on.
TEST_F(Model3DTest, ShowsAPlainMeshInPlaceOfTheOneOfACharacter) {
    const nodes3d::Node3D root = graphics().instantiate(load("character-morph.glb"), *tree, {}, {});
    animation3d::Animator3D animator(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()));
    animator.setClip("Wave");
    app.frames(1);
    ASSERT_EQ(renderWorld->size(), 1U);

    const nodes::Component component = root.find("Body").findComponent(graphics().getMeshType());
    const Mesh3D ball = Mesh3D::create(app.engine().getGraphics(), Primitives3D::icosphere({.subdivisions = 0}));
    graphics().setMorphWeights(component, std::vector<float>{0.5F});
    graphics().setMesh(component, ball, {Material3D::create()});
    app.frames(2);
    ASSERT_EQ(renderWorld->size(), 1U);
    EXPECT_EQ(renderWorld->getInstances().meshes[0], ball);
    EXPECT_TRUE(graphics().getMorphWeights(component).empty());
}

// Every camera of the file takes over the projection of the camera that the app starts its cameras from at its node, and every light of `KHR_lights_punctual` shines in the render world at its node, a light without a range reaching as far as it gives a surface 0.01 lux.
TEST_F(Model3DTest, PlacesTheCamerasAndLightsOfTheFile) {
    const Model3D model = load("camera-light.gltf");
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {.position = {1.0F, 0.0F, 0.0F}});
    const std::vector<nodes3d::Node3D> children = root.getChildren();
    ASSERT_EQ(children.size(), 6U);

    const Camera3D lens = graphics().getCamera(children[0].findComponent(graphics().getCameraType()));
    EXPECT_EQ(lens.projection, Camera3D::Projection::Perspective);
    EXPECT_EQ(lens.fieldOfView, 0.8F);
    EXPECT_EQ(lens.nearPlane, 0.1F);
    EXPECT_EQ(lens.farPlane, 100.0F);
    EXPECT_EQ(lens.position, (math::Vec3{1.0F, 0.0F, 5.0F}));
    EXPECT_EQ(lens.samples, std::nullopt);
    EXPECT_TRUE(std::isinf(graphics().getCamera(children[1].findComponent(graphics().getCameraType())).farPlane));
    const Camera3D plan = graphics().getCamera(children[2].findComponent(graphics().getCameraType()));
    EXPECT_EQ(plan.projection, Camera3D::Projection::Orthographic);
    EXPECT_EQ(plan.orthographicSize, 6.0F);
    EXPECT_EQ(plan.farPlane, 50.0F);

    const lighting3d::Light3D bulb = graphics().getLight(root.find("Lamp").findComponent(graphics().getLightType()));
    EXPECT_EQ(bulb.type, lighting3d::Light3D::Type::Point);
    EXPECT_EQ(bulb.intensity, 20.0F);
    EXPECT_EQ(bulb.range, 12.0F);
    EXPECT_GT(bulb.color.g, 0.9F);
    const lighting3d::Light3D beam = graphics().getLight(root.find("Spot").findComponent(graphics().getLightType()));
    EXPECT_EQ(beam.type, lighting3d::Light3D::Type::Spot);
    EXPECT_NEAR(beam.range, std::sqrt(40.0F / 0.01F), 1e-3F);
    EXPECT_EQ(beam.outerConeAngle, 0.6F);
    EXPECT_EQ(bulb.sourceRadius, 0.0F);
    EXPECT_EQ(beam.sourceRadius, 0.0F);

    app.frames(1);
    const std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    ASSERT_EQ(world->getLightCount(), 3U);
    EXPECT_EQ(world->getLights()[1].position, (math::Vec3{3.0F, 4.0F, 0.0F}));
    EXPECT_NEAR(world->getLights()[1].direction.y, -1.0F, 1e-5F);
    EXPECT_EQ(world->getLights()[2].type, lighting3d::Light3D::Type::Directional);
    EXPECT_NEAR(world->getLights()[2].direction.z, -0.7071068F, 1e-5F);
}

// A light of `EXT_lights_ies` shines as a point light by its profile at the peak of the profile times the multiplier of its node, along the negative z axis of the node, and a node with a light of `KHR_lights_punctual` as well places the light of its profile on a child of its own.
TEST_F(Model3DTest, PlacesTheProfiledLightsOfTheFile) {
    const Model3D model = load("light-profile.glb");
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    const lighting3d::Light3D desk = graphics().getLight(root.find("Desk Lamp").findComponent(graphics().getLightType()));
    EXPECT_EQ(desk.type, lighting3d::Light3D::Type::Point);
    ASSERT_TRUE(desk.profile);
    EXPECT_FLOAT_EQ(desk.profile->getPeakIntensity(), 800.0F);
    EXPECT_FLOAT_EQ(desk.intensity, 1600.0F);
    EXPECT_EQ(desk.sourceRadius, 0.0F);
    EXPECT_NEAR(desk.range, std::sqrt(1600.0F / 0.01F), 1e-2F);
    EXPECT_NEAR(desk.color.getLinear().g, 0.5F, 1e-4F);

    const nodes3d::Node3D hall = root.find("Hall Lamp");
    EXPECT_FALSE(graphics().getLight(hall.findComponent(graphics().getLightType())).profile);
    const lighting3d::Light3D profiled = graphics().getLight(hall.find("Hall Lamp profile").findComponent(graphics().getLightType()));
    ASSERT_TRUE(profiled.profile);
    EXPECT_FLOAT_EQ(profiled.intensity, 400.0F);

    app.frames(1);
    const std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    ASSERT_EQ(world->getLightCount(), 3U);
    EXPECT_EQ(world->getLightProfiles().size(), 2U);
    EXPECT_NEAR(world->getLights()[0].direction.z, -1.0F, 1e-5F);
    EXPECT_NEAR(world->getLights()[0].widthAxis.x, 1.0F, 1e-5F);
}

// A track of `mesh3d.tint` writes the tint of the mesh of the node it names through the component, which the instance shows, as the encoded color of the linear color of its keys.
TEST_F(Model3DTest, AnimatesAPropertyOfTheComponentOfANode) {
    const Model3D model = load("morph.glb");
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, {}, {});
    const animation3d::Animation3DPlugin& animation = app.engine().getService<animation3d::Animation3DPlugin>();
    animation3d::Animator3D animator(root.findComponent(animation.getAnimatorType()));
    const animation3d::Track3D tint({.target = "Quad", .property = "mesh3d.tint", .type = animation3d::Track3D::Type::Color, .times = {0.0F, 1.0F}, .values = {1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 1.0F}});
    animator.addClip(std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "Tint", .tracks = {tint}})));
    animator.setClip("Tint");
    animator.setPaused(true);
    animator.setTime(1.0F);
    app.frames(1);

    const std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    ASSERT_EQ(world->size(), 1U);
    const math::Color shown = world->getInstances().tints[0];
    EXPECT_NEAR(shown.r, 0.0F, 1e-5F);
    EXPECT_NEAR(shown.b, 1.0F, 1e-5F);

    const animation3d::Track3D missing({.target = "Quad", .property = "mesh3d.glow", .times = {0.0F}, .values = {1.0F}});
    animator.addClip(std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "Glow", .tracks = {missing}})));
    EXPECT_THROW(animator.setClip("Glow"), std::invalid_argument);
}

// The pointers of a glTF animation move the nodes, the cameras and the lights of the copy that plays it and a material that this copy takes for itself, so another copy of the model keeps the material of the file, while the model counts the pointers that no clip keys.
TEST_F(Model3DTest, AnimatesThePointersOfItsFile) {
    const Model3D model = load("animation-pointer.glb");
    EXPECT_EQ(model.getSkippedChannels(), 1U);
    const nodes3d::Node3D played = graphics().instantiate(model, *tree, {}, {});
    const nodes3d::Node3D still = graphics().instantiate(model, *tree, {}, {});
    const animation3d::Animation3DPlugin& animation = app.engine().getService<animation3d::Animation3DPlugin>();
    animation3d::Animator3D animator(played.findComponent(animation.getAnimatorType()));
    animator.setClip("Glow");
    animator.setPaused(true);
    animator.setTime(0.5F);
    app.frames(1);

    EXPECT_FLOAT_EQ(played.find("Sign").getPosition().y, 1.0F);
    EXPECT_TRUE(played.find("Sign").isVisible());
    EXPECT_FLOAT_EQ(graphics().getLight(played.find("Lamp").findComponent(graphics().getLightType())).intensity, 20.0F);
    EXPECT_FLOAT_EQ(graphics().getLight(still.find("Lamp").findComponent(graphics().getLightType())).intensity, 10.0F);
    EXPECT_FLOAT_EQ(graphics().getCamera(played.find("Lens").findComponent(graphics().getCameraType())).fieldOfView, 1.0F);

    // The copy that plays shows a material of its own between red and blue with its texture slid a quarter, and the other copy shows the material of the file.
    ASSERT_EQ(renderWorld->size(), 2U);
    const std::span<const std::vector<Material3D>> materials = renderWorld->getInstances().materials;
    const auto animated = std::ranges::find_if(materials, [&model](const std::vector<Material3D>& slots) { return !(slots.at(0) == model.getMaterials()[0]); });
    ASSERT_NE(animated, materials.end());
    EXPECT_EQ(std::ranges::count_if(materials, [&model](const std::vector<Material3D>& slots) { return slots.at(0) == model.getMaterials()[0]; }), 1);
    const Material3D::Options& options = animated->at(0).getOptions();
    EXPECT_NEAR(options.baseColor.getLinear().r, 0.5F, 1e-3F);
    EXPECT_NEAR(options.baseColor.getLinear().b, 0.5F, 1e-3F);
    EXPECT_FLOAT_EQ(options.baseColorTransform.offset.x, 0.25F);

    animator.setTime(1.0F);
    app.frames(1);
    EXPECT_FALSE(played.find("Sign").isVisible());
    EXPECT_TRUE(still.find("Sign").isVisible());

    // A crossfade into a clip that keys no property of the material takes the material of the copy back to the values of the material of the file.
    const animation3d::Track3D raised({.target = "Sign", .property = "position", .type = animation3d::Track3D::Type::Vec3, .times = {0.0F, 1.0F}, .values = {0.0F, 1.0F, 0.0F, 0.0F, 1.0F, 0.0F}});
    animator.addClip(std::make_shared<const animation3d::Clip3D>(animation3d::Clip3D({.name = "Raised", .tracks = {raised}})));
    animation3d::Animator3D::StateGraphTarget states(animator);
    states.play("Raised", 0.0F, {.seconds = 1.0F});
    animator.setPaused(false);
    app.frames(12, 0.1);
    const Material3D::Options& file = model.getMaterials()[0].getOptions();
    const auto rested = std::ranges::find_if(renderWorld->getInstances().materials, [&model](const std::vector<Material3D>& slots) { return !(slots.at(0) == model.getMaterials()[0]); });
    ASSERT_NE(rested, renderWorld->getInstances().materials.end());
    const Material3D::Options& restedOptions = rested->at(0).getOptions();
    EXPECT_NEAR(restedOptions.baseColor.getLinear().r, file.baseColor.getLinear().r, 1e-3F);
    EXPECT_NEAR(restedOptions.baseColor.getLinear().b, file.baseColor.getLinear().b, 1e-3F);
    EXPECT_NEAR(restedOptions.baseColorTransform.offset.x, file.baseColorTransform.offset.x, 1e-5F);
}

// The nodes of the scene keep their hierarchy and transforms under the root, which takes the name that the app gives it.
TEST_F(Model3DTest, PlacesTheHierarchyOfTheScene) {
    const Model3D model = load("hierarchy.glb");
    const nodes3d::Node3D parent = tree->add({.name = "Holder"});
    const nodes3d::Node3D root = graphics().instantiate(model, *tree, parent, {.name = "Family"});
    EXPECT_EQ(root.getParent(), parent);
    EXPECT_EQ(root.getName(), "Family");
    EXPECT_TRUE(root.find("Root/Turned/Leaf").isValid());
    EXPECT_TRUE(root.find("Alone").isValid());
    EXPECT_FALSE(root.findComponent(app.engine().getService<animation3d::Animation3DPlugin>().getAnimatorType()).isValid());
    const math::Transform3D placed = root.find("Root/Turned").getTransform();
    const math::Transform3D& turned = model.getNodes()[3].transform;
    EXPECT_EQ(placed.position, turned.position);
    EXPECT_EQ(placed.scale, turned.scale);
    EXPECT_NEAR(math::Quat::dot(placed.rotation, turned.rotation), 1.0F, 1e-6F);

    app.frames(1);
    EXPECT_EQ(renderWorld->size(), 4U);
}

} // namespace haylen::graphics3d
