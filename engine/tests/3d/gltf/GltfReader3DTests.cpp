#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/gltf/PointSource3D.hpp"
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/CountingPackage.hpp"
#include "support/GltfFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::gltf {

class GltfReader3DTest : public ::testing::Test {
  protected:
    static inline const graphics::ImageDecoders kDecoders{};

    [[nodiscard]] static const io::Package& package() {
        static const std::unique_ptr<io::Package> files = io::Package::openDirectory(test::GltfFiles::getFolder());
        return *files;
    }

    [[nodiscard]] static GltfDocument3D read(std::string_view path) {
        return GltfReader3D::read(package(), path);
    }

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view path) {
        return package().readAsset(path);
    }

    // The values of an attribute of the one primitive of a file, as floats.
    [[nodiscard]] static std::vector<float> attribute(const GltfDocument3D& document, std::string_view name) {
        const std::optional<std::size_t> accessor = document.meshes.at(0).primitives.at(0).findAttribute(name);
        EXPECT_TRUE(accessor.has_value()) << name;
        return accessor ? AccessorReader3D::readFloats(document, *accessor) : std::vector<float>();
    }

    // The corners of the triangles of the one primitive of a cube, each its position, normal and texture coordinates in thousandths, in order, so two files that number their vertices differently compare equal.
    [[nodiscard]] static std::vector<std::array<int, 8>> corners(const GltfDocument3D& document) {
        const std::vector<float> positions = attribute(document, "POSITION");
        const std::vector<float> normals = attribute(document, "NORMAL");
        const std::vector<float> texcoords = attribute(document, "TEXCOORD_0");
        std::vector<std::array<int, 8>> found;
        for (const std::uint32_t index : AccessorReader3D::readUnsigned(document, *document.meshes.at(0).primitives.at(0).indices)) {
            const std::array<float, 8> values{positions.at(index * 3), positions.at(index * 3 + 1), positions.at(index * 3 + 2), normals.at(index * 3), normals.at(index * 3 + 1), normals.at(index * 3 + 2), texcoords.at(index * 2), texcoords.at(index * 2 + 1)};
            std::array<int, 8> corner{};
            std::ranges::transform(values, corner.begin(), [](float value) { return static_cast<int>(std::lround(value * 1000.0F)); });
            found.push_back(corner);
        }

        std::ranges::sort(found);
        return found;
    }
};

// A GLB file reads its buffer from its binary chunk, its image from a buffer view, and every object of the core with the defaults of the specification.
TEST_F(GltfReader3DTest, ReadsAGlbFileWithItsBinaryChunkAndImage) {
    const GltfDocument3D document = read("cube.glb");
    EXPECT_EQ(document.file, "cube.glb");
    EXPECT_EQ(document.asset.version, "2.0");
    EXPECT_EQ(document.asset.copyright, "Made for the tests of Haylen.");
    ASSERT_EQ(document.buffers.size(), 1U);
    EXPECT_EQ(document.buffers[0].storage, GltfBuffer3D::Storage::Glb);
    EXPECT_EQ(document.buffers[0].data.size(), document.buffers[0].byteLength);
    EXPECT_EQ(document.scene, 0U);
    ASSERT_EQ(document.nodes.size(), 1U);
    EXPECT_EQ(document.nodes[0].name, "Cube");
    EXPECT_EQ(document.nodes[0].extras.at("spin"), true);
    ASSERT_EQ(document.meshes.size(), 1U);
    const GltfMesh3D::Primitive& primitive = document.meshes[0].primitives.at(0);
    EXPECT_EQ(primitive.mode, GltfMesh3D::Primitive::Mode::Triangles);
    EXPECT_TRUE(primitive.findAttribute("TANGENT").has_value());
    EXPECT_FALSE(primitive.findAttribute("COLOR_0").has_value());
    ASSERT_TRUE(primitive.indices.has_value());
    EXPECT_EQ(document.accessors[*primitive.indices].count, 36U);

    const GltfMaterial3D& material = document.materials.at(0);
    EXPECT_EQ(material.name, "Checker");
    EXPECT_EQ(material.metallicFactor, 0.0F);
    EXPECT_EQ(material.roughnessFactor, 0.5F);
    ASSERT_TRUE(material.baseColorTexture.has_value());
    EXPECT_EQ(material.alphaMode, GltfMaterial3D::AlphaMode::Opaque);
    EXPECT_EQ(material.alphaCutoff, 0.5F);
    const GltfSampler3D& sampler = document.samplers.at(0);
    EXPECT_EQ(sampler.magFilter, GltfSampler3D::Filter::Linear);
    EXPECT_EQ(sampler.minFilter, GltfSampler3D::Filter::LinearMipmapLinear);
    EXPECT_EQ(sampler.wrapS, GltfSampler3D::Wrap::Repeat);

    EXPECT_EQ(document.images.at(0).mimeType, "image/png");
    const graphics::Image image = document.decodeImage(0, 64, kDecoders);
    EXPECT_EQ(image.getWidth(), 16);
    EXPECT_EQ(image.getPixel(0, 0).toRgba8(), math::Color::fromRgba8(230, 120, 40, 255).toRgba8());
}

// A `.gltf` file reads its buffer and its image from files beside it, which it names by relative URIs whose percent-encoded characters decode, and the bytes of the three forms of one model are the same.
TEST_F(GltfReader3DTest, ReadsTheSameModelFromFilesBesideItAndFromDataUris) {
    const GltfDocument3D glb = read("cube.glb");
    GltfReader3D reader = GltfReader3D::open(package(), "cube/cube.gltf");
    EXPECT_EQ(reader.getExternalFiles(), (std::vector<std::string>{"cube/cube.bin", "textures/checker-board.png"}));
    reader.loadResources();
    const GltfDocument3D separate = reader.finish();
    const GltfDocument3D embedded = read("cube-embedded.gltf");

    EXPECT_EQ(separate.buffers.at(0).storage, GltfBuffer3D::Storage::File);
    EXPECT_EQ(separate.buffers.at(0).uri, "cube.bin");
    EXPECT_EQ(separate.images.at(0).path, "textures/checker-board.png");
    EXPECT_EQ(separate.images.at(0).mimeType, "image/png");
    EXPECT_EQ(embedded.buffers.at(0).storage, GltfBuffer3D::Storage::DataUri);
    EXPECT_EQ(embedded.images.at(0).storage, GltfBuffer3D::Storage::DataUri);
    for (const GltfDocument3D* document : {&separate, &embedded}) {
        EXPECT_EQ(AccessorReader3D::readFloats(*document, 0), AccessorReader3D::readFloats(glb, 0));
        EXPECT_EQ(AccessorReader3D::readUnsigned(*document, 4), AccessorReader3D::readUnsigned(glb, 4));
        EXPECT_EQ(document->decodeImage(0, 64, kDecoders).getPixels().size(), glb.decodeImage(0, 64, kDecoders).getPixels().size());
    }
}

// The binary chunk of a GLB file in a package streams in by range, so the reader reads the header, the JSON and the buffer and never the whole file twice.
TEST_F(GltfReader3DTest, ReadsTheBinaryChunkOfAGlbFileByRange) {
    auto counting = std::make_shared<test::CountingPackage>(std::shared_ptr<const io::Package>(io::Package::openDirectory(test::GltfFiles::getFolder())));
    const GltfDocument3D document = GltfReader3D::read(*counting, "cube.glb");
    EXPECT_LE(counting->getReadBytes(), package().getAssetSize("cube.glb") + 4);
    EXPECT_EQ(counting->getOpenReaders(), 0U);
    EXPECT_EQ(document.buffers.at(0).data.size(), document.buffers.at(0).byteLength);
}

// Bytes in memory read a GLB file and a `.gltf` file whose resources are `data:` URIs.
TEST_F(GltfReader3DTest, ReadsBytesInMemory) {
    const std::vector<std::uint8_t> glb = bytes("cube.glb");
    EXPECT_EQ(GltfReader3D::read(glb, "download.glb").meshes.size(), 1U);
    const std::vector<std::uint8_t> text = bytes("cube-embedded.gltf");
    EXPECT_EQ(GltfReader3D::read(text, "download.gltf").images.size(), 1U);
}

// Cylinders keep indices of 32 bits and a material with every texture of the metallic-roughness model, its factors, the scale of its normals and the strength of its occlusion.
TEST_F(GltfReader3DTest, ReadsEveryTextureOfTheMaterialModel) {
    const GltfDocument3D document = read("cylinder.glb");
    const GltfMaterial3D& material = document.materials.at(0);
    EXPECT_EQ(material.normalScale, 0.75F);
    EXPECT_EQ(material.occlusionStrength, 0.5F);
    ASSERT_TRUE(material.emissiveTexture.has_value());
    ASSERT_TRUE(material.metallicRoughnessTexture.has_value());
    EXPECT_EQ(material.emissiveFactor.z, 1.0F);
    EXPECT_FLOAT_EQ(material.baseColorFactor.z, 0.85F);
    EXPECT_EQ(document.accessors.at(*document.meshes[0].primitives[0].indices).componentType, GltfAccessor3D::ComponentType::UnsignedInt);
}

// A primitive without indices and without a material draws its vertices in order with the default material, and colors of normalized bytes read as floats from 0 to 1.
TEST_F(GltfReader3DTest, ReadsAPrimitiveWithoutIndicesOrMaterial) {
    const GltfDocument3D document = read("icosphere.glb");
    const GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.at(0);
    EXPECT_FALSE(primitive.indices.has_value());
    EXPECT_FALSE(primitive.material.has_value());
    EXPECT_EQ(document.accessors.at(primitive.attributes[0].accessor).count, 240U);
    const GltfMaterial3D defaults;
    EXPECT_EQ(defaults.baseColorFactor.w, 1.0F);
    EXPECT_EQ(defaults.metallicFactor, 1.0F);
    EXPECT_FALSE(defaults.doubleSided);

    const std::vector<float> colors = AccessorReader3D::readFloats(document, *primitive.findAttribute("COLOR_0"));
    ASSERT_EQ(colors.size(), 240U * 4U);
    for (const float value : colors) {
        EXPECT_GE(value, 0.0F);
        EXPECT_LE(value, 1.0F);
    }
}

// Nodes keep their parents, a matrix that splits into translation, rotation and scale, a mirror by a negative scale, instances of one mesh and the default scene among several.
TEST_F(GltfReader3DTest, ReadsTheHierarchyOfNodesAndScenes) {
    const GltfDocument3D document = read("hierarchy.glb");
    ASSERT_EQ(document.scenes.size(), 2U);
    EXPECT_EQ(document.scene, 1U);
    EXPECT_EQ(document.scenes[1].nodes, (std::vector<std::size_t>{0, 5}));
    const GltfNode3D& root = document.nodes.at(0);
    ASSERT_TRUE(root.matrix.has_value());
    EXPECT_FALSE(root.parent.has_value());
    EXPECT_TRUE(math::Mat4::approximately(root.getLocalMatrix(), math::Mat4::compose(root.translation, root.rotation, root.scale)));
    EXPECT_EQ(root.translation.x, 1.0F);
    EXPECT_EQ(document.nodes.at(4).parent, 3U);
    EXPECT_EQ(document.nodes.at(2).scale.x, -1.0F);
    EXPECT_LT(document.nodes.at(2).getLocalMatrix().getLinear().getDeterminant(), 0.0F);
    EXPECT_EQ(document.nodes[1].mesh, document.nodes[2].mesh);
    EXPECT_EQ(document.nodes[2].mesh, document.nodes[5].mesh);
}

// A skin keeps its joints, its skeleton and its inverse bind matrices, two sets of joints and weights read as numbers, and an animation keeps every path with every interpolation and its length.
TEST_F(GltfReader3DTest, ReadsSkinsAndAnimations) {
    const GltfDocument3D document = read("character.glb");
    const GltfSkin3D& skin = document.skins.at(0);
    EXPECT_EQ(skin.joints, (std::vector<std::size_t>{2, 3, 5}));
    EXPECT_EQ(skin.skeleton, 4U);
    ASSERT_TRUE(skin.inverseBindMatrices.has_value());
    const std::vector<float> matrices = AccessorReader3D::readFloats(document, *skin.inverseBindMatrices);
    ASSERT_EQ(matrices.size(), 48U);
    EXPECT_EQ(matrices[16 + 13], -1.0F);

    const GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.at(0);
    EXPECT_EQ(AccessorReader3D::readUnsigned(document, *primitive.findAttribute("JOINTS_1")).size(), 64U);
    EXPECT_EQ(document.accessors.at(*primitive.findAttribute("JOINTS_1")).componentType, GltfAccessor3D::ComponentType::UnsignedShort);

    const GltfAnimation3D& animation = document.animations.at(0);
    EXPECT_EQ(animation.name, "Wave");
    ASSERT_EQ(animation.channels.size(), 3U);
    EXPECT_EQ(animation.channels[0].path, GltfAnimation3D::Path::Rotation);
    EXPECT_EQ(animation.channels[1].path, GltfAnimation3D::Path::Translation);
    EXPECT_EQ(animation.channels[2].path, GltfAnimation3D::Path::Scale);
    EXPECT_EQ(animation.samplers[0].interpolation, animation::Interpolation::Linear);
    EXPECT_EQ(animation.samplers[1].interpolation, animation::Interpolation::Step);
    EXPECT_EQ(animation.samplers[2].interpolation, animation::Interpolation::CubicSpline);
    EXPECT_EQ(document.getDuration(0), 1.0F);
}

// Morph targets keep their attributes, a sparse target reads zeros with its replaced values in place, and the weights of the mesh and the node and of an animation in normalized bytes read as floats.
TEST_F(GltfReader3DTest, ReadsMorphTargetsWithSparseData) {
    const GltfDocument3D document = read("morph.glb");
    const GltfMesh3D& mesh = document.meshes.at(0);
    EXPECT_EQ(mesh.getTargetCount(), 2U);
    EXPECT_EQ(mesh.weights, (std::vector<float>{0.0F, 0.5F}));
    EXPECT_EQ(document.nodes.at(0).weights, (std::vector<float>{0.25F, 0.75F}));
    EXPECT_EQ(mesh.primitives[0].targets[0][0].name, "NORMAL");
    EXPECT_EQ(mesh.primitives[0].targets[0][1].name, "POSITION");
    const std::size_t position = mesh.primitives[0].targets[0][1].accessor;
    EXPECT_EQ(AccessorReader3D::readFloats(document, position), (std::vector<float>{0, 0, 0, 0, 0, 0, 0, 0, 0.5F, 0, 0, 0}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, document.animations.at(0).samplers.at(0).output), (std::vector<float>{0.0F, 1.0F, 1.0F, 0.0F}));
}

// Cameras keep both projections, a perspective without a far plane or an aspect ratio, and the lights of `KHR_lights_punctual` keep their types, units and cones with the nodes that place them.
TEST_F(GltfReader3DTest, ReadsCamerasAndLights) {
    const GltfDocument3D document = read("camera-light.gltf");
    ASSERT_EQ(document.cameras.size(), 3U);
    EXPECT_EQ(document.cameras[0].perspective.aspectRatio, 1.5F);
    EXPECT_EQ(document.cameras[0].perspective.zfar, 100.0F);
    EXPECT_FALSE(document.cameras[1].perspective.zfar.has_value());
    EXPECT_FALSE(document.cameras[1].perspective.aspectRatio.has_value());
    EXPECT_EQ(document.cameras[2].type, GltfCamera3D::Type::Orthographic);
    EXPECT_EQ(document.cameras[2].orthographic.xmag, 4.0F);
    EXPECT_EQ(document.extensionsUsed, (std::vector<std::string>{"KHR_lights_punctual"}));
    ASSERT_EQ(document.lights.size(), 3U);
    EXPECT_EQ(document.lights[0].name, "Bulb");
    EXPECT_EQ(document.lights[0].type, GltfLight3D::Type::Point);
    EXPECT_EQ(document.lights[0].intensity, 20.0F);
    EXPECT_EQ(document.lights[0].range, 12.0F);
    EXPECT_EQ(document.lights[1].type, GltfLight3D::Type::Spot);
    EXPECT_EQ(document.lights[1].spot.outerConeAngle, 0.6F);
    EXPECT_FALSE(document.lights[2].range.has_value());
    EXPECT_EQ(document.lights[2].color, (math::Vec3{1.0F, 0.95F, 0.9F}));
    EXPECT_EQ(document.nodes.at(3).light, std::optional<std::size_t>{0});
    EXPECT_EQ(document.nodes.at(5).light, std::optional<std::size_t>{2});
    EXPECT_FALSE(document.nodes.at(0).light.has_value());
}

// The extensions of the layers of materials read into the values of the material with the defaults of their specifications, and the texture transform into the texture that a layer reads.
TEST_F(GltfReader3DTest, ReadsTheLayersOfMaterialsAndTheTransformsOfTheirTextures) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"KHR_materials_clearcoat", "KHR_materials_sheen", "KHR_materials_dispersion", "KHR_materials_iridescence", "KHR_materials_diffuse_transmission", "KHR_materials_retroreflection", "KHR_texture_transform"};
    file.document["extensionsRequired"] = {"KHR_materials_clearcoat"};
    file.document["textures"] = core::Json::array({core::Json::object()});
    const core::Json transform = {{"KHR_texture_transform", {{"offset", {0.5, 0.25}}, {"rotation", 1.5}, {"texCoord", 1}}}};
    const core::Json clearcoat = {{"clearcoatFactor", 1.0}, {"clearcoatRoughnessFactor", 0.2}, {"clearcoatNormalTexture", {{"index", 0}, {"scale", 0.5}, {"extensions", transform}}}};
    const core::Json layers = {{"KHR_materials_clearcoat", clearcoat}, {"KHR_materials_sheen", {{"sheenColorFactor", {1.0, 0.5, 0.0}}}}, {"KHR_materials_dispersion", {{"dispersion", 0.4}}}, {"KHR_materials_iridescence", core::Json::object()}, {"KHR_materials_diffuse_transmission", {{"diffuseTransmissionFactor", 0.6}}}, {"KHR_materials_retroreflection", {{"retroreflectionTexture", {{"index", 0}}}}}};
    file.document["materials"] = {{{"extensions", layers}}};
    const GltfDocument3D document = GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb");

    const GltfMaterial3D& material = document.materials.at(0);
    ASSERT_TRUE(material.clearcoat.has_value());
    EXPECT_EQ(material.clearcoat->factor, 1.0F);
    EXPECT_EQ(material.clearcoat->roughnessFactor, 0.2F);
    EXPECT_EQ(material.clearcoat->normalScale, 0.5F);
    ASSERT_TRUE(material.clearcoat->normalTexture.has_value());
    ASSERT_TRUE(material.clearcoat->normalTexture->transform.has_value());
    EXPECT_EQ(material.clearcoat->normalTexture->transform->offset, (math::Vec2{0.5F, 0.25F}));
    EXPECT_EQ(material.clearcoat->normalTexture->transform->rotation, 1.5F);
    EXPECT_EQ(material.clearcoat->normalTexture->transform->scale, (math::Vec2{1.0F, 1.0F}));
    EXPECT_EQ(material.clearcoat->normalTexture->transform->texCoord, 1U);
    ASSERT_TRUE(material.sheen.has_value());
    EXPECT_EQ(material.sheen->colorFactor.y, 0.5F);
    EXPECT_EQ(material.dispersion, 0.4F);
    ASSERT_TRUE(material.iridescence.has_value());
    EXPECT_EQ(material.iridescence->ior, 1.3F);
    EXPECT_EQ(material.iridescence->thicknessMaximum, 400.0F);
    ASSERT_TRUE(material.diffuseTransmission.has_value());
    EXPECT_EQ(material.diffuseTransmission->factor, 0.6F);
    EXPECT_EQ(material.diffuseTransmission->colorFactor, (math::Vec3{1.0F, 1.0F, 1.0F}));
    EXPECT_FALSE(material.diffuseTransmission->texture.has_value());
    ASSERT_TRUE(material.retroreflection.has_value());
    EXPECT_EQ(material.retroreflection->factor, 0.0F);
    ASSERT_TRUE(material.retroreflection->texture.has_value());
    EXPECT_EQ(material.retroreflection->texture->index, 0U);
    EXPECT_FALSE(material.specular.has_value());
    EXPECT_FALSE(material.anisotropy.has_value());

    file.document["materials"][0]["extensions"]["KHR_materials_sheen"]["sheenColorFactor"] = {1.5, 0.0, 0.0};
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb")), GltfReadError3D);
}

// The scatter of a material reads with the defaults of its draft, and an anisotropy at either end or a material that also takes the diffuse transmission or no light fails.
TEST_F(GltfReader3DTest, ReadsTheScatterOfMaterials) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"KHR_materials_scatter", "KHR_materials_transmission"};
    file.document["textures"] = core::Json::array({core::Json::object()});
    const core::Json scatter = {{"scatterStrengthFactor", 0.75}, {"multiscatterColorTexture", {{"index", 0}}}, {"scatterAnisotropy", -0.5}};
    file.document["materials"] = {{{"extensions", {{"KHR_materials_scatter", scatter}, {"KHR_materials_transmission", {{"transmissionFactor", 1.0}}}}}}, {{"extensions", {{"KHR_materials_scatter", core::Json::object()}}}}};
    const GltfDocument3D document = GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb");

    const std::optional<GltfMaterial3D::Scatter>& frosted = document.materials.at(0).scatter;
    ASSERT_TRUE(frosted.has_value());
    EXPECT_EQ(frosted->strengthFactor, 0.75F);
    EXPECT_EQ(frosted->anisotropy, -0.5F);
    EXPECT_EQ(frosted->multiscatterColorFactor, (math::Vec3{1.0F, 1.0F, 1.0F}));
    ASSERT_TRUE(frosted->multiscatterColorTexture.has_value());
    EXPECT_EQ(frosted->multiscatterColorTexture->index, 0U);
    EXPECT_FALSE(frosted->strengthTexture.has_value());
    const std::optional<GltfMaterial3D::Scatter>& plain = document.materials.at(1).scatter;
    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(plain->strengthFactor, 0.0F);
    EXPECT_EQ(plain->anisotropy, 0.0F);

    test::GltfFiles::File forward = file;
    forward.document["materials"][1]["extensions"]["KHR_materials_scatter"]["scatterAnisotropy"] = 1.0;
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(forward), "models/triangle.glb")), GltfReadError3D);
    test::GltfFiles::File diffuse = file;
    diffuse.document["materials"][1]["extensions"]["KHR_materials_diffuse_transmission"] = core::Json::object();
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(diffuse), "models/triangle.glb")), GltfReadError3D);
    test::GltfFiles::File unlit = file;
    unlit.document["materials"][1]["extensions"]["KHR_materials_unlit"] = core::Json::object();
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(unlit), "models/triangle.glb")), GltfReadError3D);
}

// The splats of a primitive of points read with their color space and the highest degree of their harmonics, and a primitive that draws no points, lacks an attribute, holds part of a degree, names another kernel or holds a splat attribute without the extension fails.
TEST_F(GltfReader3DTest, ReadsTheGaussianSplatsOfPrimitives) {
    const test::GltfFiles::File file = test::GltfFiles::splats();
    const GltfDocument3D document = GltfReader3D::read(test::GltfFiles::glb(file), "models/splats.glb");
    const std::optional<GltfMesh3D::Primitive::GaussianSplatting>& splatting = document.meshes.at(0).primitives.at(0).gaussianSplatting;
    ASSERT_TRUE(splatting.has_value());
    EXPECT_EQ(splatting->colorSpace, GltfMesh3D::Primitive::GaussianSplatting::ColorSpace::SrgbRec709Display);
    EXPECT_EQ(splatting->degree, 0);

    test::GltfFiles::File linear = file;
    constexpr std::array<float, 9> kCoefficients{};
    for (const std::string& name : {std::string("KHR_gaussian_splatting:SH_DEGREE_1_COEF_0"), std::string("KHR_gaussian_splatting:SH_DEGREE_1_COEF_1"), std::string("KHR_gaussian_splatting:SH_DEGREE_1_COEF_2")}) {
        linear.document["meshes"][0]["primitives"][0]["attributes"][name] = test::GltfFiles::addAccessor(linear, kCoefficients, "VEC3", 3);
    }

    linear.document["meshes"][0]["primitives"][0]["extensions"]["KHR_gaussian_splatting"]["colorSpace"] = "lin_rec709_display";
    const GltfDocument3D lit = GltfReader3D::read(test::GltfFiles::glb(linear), "models/splats.glb");
    ASSERT_TRUE(lit.meshes.at(0).primitives.at(0).gaussianSplatting.has_value());
    EXPECT_EQ(lit.meshes.at(0).primitives.at(0).gaussianSplatting->degree, 1);
    EXPECT_EQ(lit.meshes.at(0).primitives.at(0).gaussianSplatting->colorSpace, GltfMesh3D::Primitive::GaussianSplatting::ColorSpace::LinRec709Display);

    test::GltfFiles::File triangles = file;
    triangles.document["meshes"][0]["primitives"][0]["mode"] = 4;
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(triangles), "models/splats.glb")), GltfReadError3D);
    test::GltfFiles::File opaque = file;
    opaque.document["meshes"][0]["primitives"][0]["attributes"].erase("KHR_gaussian_splatting:OPACITY");
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(opaque), "models/splats.glb")), GltfReadError3D);
    test::GltfFiles::File partial = linear;
    partial.document["meshes"][0]["primitives"][0]["attributes"].erase("KHR_gaussian_splatting:SH_DEGREE_1_COEF_2");
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(partial), "models/splats.glb")), GltfReadError3D);
    test::GltfFiles::File box = file;
    box.document["meshes"][0]["primitives"][0]["extensions"]["KHR_gaussian_splatting"]["kernel"] = "box";
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(box), "models/splats.glb")), GltfReadError3D);
    test::GltfFiles::File plain = file;
    plain.document["meshes"][0]["primitives"][0].erase("extensions");
    plain.document.erase("extensionsUsed");
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(plain), "models/splats.glb")), GltfReadError3D);
}

// The points of an octree that a load leaves in the file read later, a few at a time, with their attributes, and an octree over something else than plain points or without a cube fails.
TEST_F(GltfReader3DTest, ReadsThePointsOfAnOctreeFromTheFile) {
    const test::GltfFiles::File file = test::GltfFiles::pointOctree();
    const std::vector<std::uint8_t> glb = test::GltfFiles::glb(file);
    const io::MemoryPackage package("app", {{"content/models/cloud.glb", glb}});
    GltfReader3D reader = GltfReader3D::open(package, "models/cloud.glb");
    reader.loadResources({.points = true});
    const GltfDocument3D document = reader.finish();
    const GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.at(0);
    ASSERT_TRUE(primitive.octree.has_value());
    EXPECT_EQ(primitive.octree->corner, math::Vec3());
    EXPECT_EQ(primitive.octree->size, 1.0F);
    EXPECT_TRUE(std::ranges::equal(document.getViewBytes(primitive.octree->bufferView), std::array<std::uint8_t, 4>{0, 1, 3, 0}));

    ASSERT_NE(primitive.octree->source, nullptr);
    EXPECT_FALSE(document.accessors.at(*primitive.findAttribute("POSITION")).bufferView.has_value());
    const GltfDocument3D points = primitive.octree->source->read(1, 2);
    EXPECT_EQ(attribute(points, "POSITION"), (std::vector<float>{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}));
    EXPECT_EQ(attribute(points, "NORMAL"), (std::vector<float>{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F}));

    test::GltfFiles::File triangles = file;
    triangles.document["meshes"][0]["primitives"][0]["mode"] = 4;
    test::GltfFiles::File indexed = file;
    indexed.document["meshes"][0]["primitives"][0]["indices"] = 2;
    test::GltfFiles::File flat = file;
    flat.document["meshes"][0]["primitives"][0]["extensions"]["HAYLEN_point_octree"]["size"] = 0;
    for (const test::GltfFiles::File& broken : {triangles, indexed, flat}) {
        EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(broken), "models/cloud.glb")), GltfReadError3D);
    }
}

// The variants of the materials of a file read with the mappings of each primitive, whose material stands for the variants that no mapping names, and a primitive that maps a variant twice or a variant that the file lacks fails.
TEST_F(GltfReader3DTest, ReadsTheVariantsOfMaterials) {
    const GltfDocument3D document = read("material-variants.glb");
    EXPECT_EQ(document.variants, (std::vector<std::string>{"Red", "Blue", "Green"}));
    const GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.at(0);
    ASSERT_EQ(primitive.variantMaterials.size(), 2U);
    EXPECT_EQ(primitive.variantMaterials[1].name, "Painted green");
    EXPECT_EQ(primitive.findMaterial(0), std::optional<std::size_t>{0});
    EXPECT_EQ(primitive.findMaterial(1), std::optional<std::size_t>{1});
    EXPECT_EQ(primitive.findMaterial(2), std::optional<std::size_t>{2});

    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"KHR_materials_variants"};
    file.document["extensions"] = {{"KHR_materials_variants", {{"variants", {{{"name", "Plain"}}}}}}};
    file.document["materials"] = {core::Json::object(), core::Json::object()};
    const core::Json twice = {{"mappings", {{{"material", 0}, {"variants", {0}}}, {{"material", 1}, {"variants", {0}}}}}};
    file.document["meshes"][0]["primitives"][0]["extensions"] = {{"KHR_materials_variants", twice}};
    try {
        static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb"));
        ADD_FAILURE() << "A primitive that maps a variant twice must fail.";
    } catch (const GltfReadError3D& error) {
        EXPECT_EQ(error.getProblem(), GltfReadError3D::Problem::DuplicateElement);
    }

    const core::Json missing = {{"mappings", {{{"material", 1}, {"variants", {3}}}}}};
    file.document["meshes"][0]["primitives"][0]["extensions"] = {{"KHR_materials_variants", missing}};
    try {
        static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb"));
        ADD_FAILURE() << "A mapping of a variant that the file lacks must fail.";
    } catch (const GltfReadError3D& error) {
        EXPECT_EQ(error.getProblem(), GltfReadError3D::Problem::InvalidIndex);
    }
}

// The visibility, the selectability and the hoverability of nodes read with true for a node without them, the packets of metadata reach the objects that name them, and a packet that the file lacks fails.
TEST_F(GltfReader3DTest, ReadsTheFlagsOfNodesAndTheirMetadata) {
    const GltfDocument3D document = read("node-metadata.glb");
    ASSERT_EQ(document.nodes.size(), 3U);
    EXPECT_TRUE(document.nodes[0].visible);
    EXPECT_FALSE(document.nodes[1].visible);
    EXPECT_TRUE(document.nodes[1].selectable);
    EXPECT_FALSE(document.nodes[2].selectable);
    EXPECT_FALSE(document.nodes[2].hoverable);
    ASSERT_EQ(document.xmpPackets.size(), 2U);
    const core::Json* license = document.findXmpPacket(document.asset.extensions);
    ASSERT_NE(license, nullptr);
    EXPECT_EQ(license->at("xmpRights:UsageTerms"), "MIT License");
    const core::Json* locked = document.findXmpPacket(document.nodes[2].extensions);
    ASSERT_NE(locked, nullptr);
    EXPECT_EQ(locked->at("dc:title"), "Locked box");
    EXPECT_EQ(document.findXmpPacket(document.nodes[0].extensions), nullptr);

    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"KHR_xmp_json_ld"};
    file.document["extensions"] = {{"KHR_xmp_json_ld", {{"packets", {{{"dc:title", "Triangle"}}}}}}};
    file.document["nodes"][0]["extensions"] = {{"KHR_xmp_json_ld", {{"packet", 1}}}};
    try {
        static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb"));
        ADD_FAILURE() << "A packet that the file lacks must fail.";
    } catch (const GltfReadError3D& error) {
        EXPECT_EQ(error.getProblem(), GltfReadError3D::Problem::InvalidIndex);
    }
}

// The extensions of the emission, the index of refraction, the transmission, the volume and the unlit surface read with the defaults of their specifications.
TEST_F(GltfReader3DTest, ReadsTheTransmissionVolumeAndUnlitSurfacesOfMaterials) {
    test::GltfFiles::File file = test::GltfFiles::triangle();
    file.document["extensionsUsed"] = {"KHR_materials_emissive_strength", "KHR_materials_ior", "KHR_materials_transmission", "KHR_materials_volume", "KHR_materials_unlit"};
    file.document["extensionsRequired"] = {"KHR_materials_transmission", "KHR_materials_unlit"};
    const core::Json volume = {{"thicknessFactor", 0.25}, {"attenuationDistance", 2.0}, {"attenuationColor", {0.5, 1.0, 0.25}}};
    const core::Json glass = {{"KHR_materials_emissive_strength", {{"emissiveStrength", 4.0}}}, {"KHR_materials_ior", core::Json::object()}, {"KHR_materials_transmission", {{"transmissionFactor", 0.9}}}, {"KHR_materials_volume", volume}};
    file.document["materials"] = {{{"extensions", glass}}, {{"extensions", {{"KHR_materials_unlit", core::Json::object()}}}}};
    const GltfDocument3D document = GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb");

    const GltfMaterial3D& material = document.materials.at(0);
    EXPECT_EQ(material.emissiveStrength, 4.0F);
    EXPECT_EQ(material.ior, 1.5F);
    ASSERT_TRUE(material.transmission.has_value());
    EXPECT_EQ(material.transmission->factor, 0.9F);
    ASSERT_TRUE(material.volume.has_value());
    EXPECT_EQ(material.volume->thicknessFactor, 0.25F);
    EXPECT_EQ(material.volume->attenuationDistance, 2.0F);
    EXPECT_EQ(material.volume->attenuationColor.z, 0.25F);
    EXPECT_FALSE(material.unlit);
    EXPECT_TRUE(document.materials.at(1).unlit);

    file.document["materials"][0]["extensions"]["KHR_materials_volume"]["attenuationDistance"] = 0.0;
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(test::GltfFiles::glb(file), "models/triangle.glb")), GltfReadError3D);
}

// A grid of 49 materials that share one sphere keeps a material for every metalness and roughness.
TEST_F(GltfReader3DTest, ReadsTheGridOfMaterials) {
    const GltfDocument3D document = read("material-grid.glb");
    ASSERT_EQ(document.materials.size(), 49U);
    EXPECT_EQ(document.materials[0].metallicFactor, 0.0F);
    EXPECT_EQ(document.materials[48].metallicFactor, 1.0F);
    EXPECT_EQ(document.materials[48].roughnessFactor, 1.0F);
    EXPECT_EQ(document.meshes[0].primitives[0].attributes, document.meshes[48].primitives[0].attributes);
}

// Every mode of primitive reads, each with a vertex count that its mode joins.
TEST_F(GltfReader3DTest, ReadsEveryModeOfPrimitive) {
    const GltfDocument3D document = read("primitive-modes.gltf");
    const std::vector<GltfMesh3D::Primitive>& primitives = document.meshes.at(0).primitives;
    ASSERT_EQ(primitives.size(), 7U);
    for (std::size_t mode = 0; mode < primitives.size(); ++mode) {
        EXPECT_EQ(static_cast<std::size_t>(primitives[mode].mode), mode);
    }
}

// Accessors of every type and component type read as the numbers they store, with the padding of the columns of small matrices left out, normalized integers turned into floats, sparse values over a buffer view and an attribute of the app.
TEST_F(GltfReader3DTest, ReadsEveryTypeOfAccessor) {
    const GltfDocument3D document = read("accessor-types.gltf");
    EXPECT_EQ(AccessorReader3D::readFloats(document, 0), (std::vector<float>{1, 2, 3, 4, 5, 6, 7, 8}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 1), (std::vector<float>{0, 1, 2, 3, 4, 5, 6, 7, 8, -9, -8, -7, -6, -5, -4, -3, -2, -1}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 2).size(), 16U);
    EXPECT_EQ(AccessorReader3D::readFloats(document, 3), (std::vector<float>{-1.0F, 1.0F, 0.0F, 64.0F / 127.0F}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 4), (std::vector<float>{0.0F, 1.0F, -1.0F}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 5)[0], 1.0F);
    EXPECT_EQ(AccessorReader3D::readUnsigned(document, 6), (std::vector<std::uint32_t>{4000000000U}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 8), (std::vector<float>{9, 9, 2, 2, 7, 7}));
    EXPECT_TRUE(document.meshes.at(0).primitives.at(0).findAttribute("_TEMPERATURE").has_value());
}

// Vertices that interleave in one buffer view read across its stride.
TEST_F(GltfReader3DTest, ReadsInterleavedVertices) {
    const GltfDocument3D document = read("interleaved.glb");
    EXPECT_EQ(document.bufferViews.at(0).byteStride, 32U);
    EXPECT_EQ(AccessorReader3D::readFloats(document, 0), (std::vector<float>{0, 0, 0, 1, 0, 0, 0, 1, 0}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 1), (std::vector<float>{0, 0, 1, 0, 0, 1, 0, 0, 1}));
    EXPECT_EQ(AccessorReader3D::readFloats(document, 2), (std::vector<float>{0, 0, 1, 0, 0, 1}));
}

// Samplers keep every filter and wrap mode, a JPEG image in a buffer view and a PNG image in a `data:` URI decode, and materials keep every alpha mode, their cutoff, both faces and a second set of texture coordinates.
TEST_F(GltfReader3DTest, ReadsSamplersImagesAndAlphaModes) {
    const GltfDocument3D document = read("samplers.gltf");
    ASSERT_EQ(document.samplers.size(), 6U);
    EXPECT_EQ(document.samplers[0].magFilter, GltfSampler3D::Filter::Nearest);
    EXPECT_EQ(document.samplers[2].minFilter, GltfSampler3D::Filter::NearestMipmapNearest);
    EXPECT_EQ(document.samplers[5].minFilter, GltfSampler3D::Filter::LinearMipmapLinear);
    EXPECT_EQ(document.samplers[0].wrapS, GltfSampler3D::Wrap::ClampToEdge);
    EXPECT_EQ(document.samplers[0].wrapT, GltfSampler3D::Wrap::MirroredRepeat);
    EXPECT_EQ(document.images[0].mimeType, "image/jpeg");
    EXPECT_EQ(document.images[1].mimeType, "image/png");
    const graphics::Image jpeg = document.decodeImage(0, 64, kDecoders);
    EXPECT_NEAR(jpeg.getPixel(0, 0).r * 255.0F, 192.0F, 2.0F);
    EXPECT_NEAR(jpeg.getPixel(8, 0).r * 255.0F, 64.0F, 2.0F);
    EXPECT_EQ(document.decodeImage(1, 64, kDecoders).getWidth(), 4);

    EXPECT_EQ(document.materials[0].alphaMode, GltfMaterial3D::AlphaMode::Mask);
    EXPECT_EQ(document.materials[0].alphaCutoff, 0.25F);
    EXPECT_TRUE(document.materials[0].doubleSided);
    EXPECT_EQ(document.materials[0].baseColorTexture->texCoord, 1U);
    EXPECT_EQ(document.materials[1].alphaMode, GltfMaterial3D::AlphaMode::Blend);
    EXPECT_EQ(AccessorReader3D::readFloats(document, *document.meshes[0].primitives[0].findAttribute("TEXCOORD_1")), (std::vector<float>{0, 0, 1, 0, 0, 1}));
}

// A texture of the extension of WebP images keeps its PNG fallback as its source and names its WebP image in its extension, which decodes like any image.
TEST_F(GltfReader3DTest, DecodesTheWebpImageOfItsExtension) {
    const GltfDocument3D document = read("texture-webp.glb");
    EXPECT_EQ(document.extensionsUsed, (std::vector<std::string>{"EXT_texture_webp"}));
    const GltfTexture3D& texture = document.textures.at(0);
    EXPECT_EQ(texture.source, 0U);
    EXPECT_EQ(texture.extensions.at("EXT_texture_webp").at("source"), 1);
    EXPECT_EQ(document.images.at(1).mimeType, "image/webp");
    const graphics::Image image = document.decodeImage(1, 64, kDecoders);
    EXPECT_EQ(image.getWidth(), 16);
    EXPECT_EQ(image.getPixel(0, 0).toRgba8(), math::Color::fromRgba8(220, 60, 40, 255).toRgba8());
}

// A texture of the extension of KTX2 images keeps its PNG fallback as its source and names its KTX2 image in its extension, whose bytes match its media type.
TEST_F(GltfReader3DTest, ReadsTheKtx2ImageOfItsExtension) {
    const GltfDocument3D document = read("texture-basisu.glb");
    EXPECT_EQ(document.extensionsUsed, (std::vector<std::string>{"KHR_materials_clearcoat", "KHR_texture_basisu"}));
    const GltfTexture3D& texture = document.textures.at(0);
    EXPECT_EQ(texture.source, 0U);
    EXPECT_EQ(texture.extensions.at("KHR_texture_basisu").at("source"), 1);
    EXPECT_EQ(document.images.at(1).mimeType, "image/ktx2");
}

// The build of an app encodes the image beside a model into a KTX2 texture at the path of the image, which the model takes by the bytes of the file.
TEST_F(GltfReader3DTest, TakesTheKtx2TextureThatTheBuildWroteAtThePathOfAnImage) {
    const GltfDocument3D basis = read("texture-basisu.glb");
    const std::span<const std::uint8_t> texture = basis.getImageBytes(1);
    std::map<std::string, std::vector<std::uint8_t>> files;
    for (const char* path : {"cube/cube.gltf", "cube/cube.bin"}) {
        files.emplace(std::string("content/") + path, bytes(path));
    }
    files.emplace("content/textures/checker-board.png", std::vector<std::uint8_t>(texture.begin(), texture.end()));

    const GltfDocument3D document = GltfReader3D::read(io::MemoryPackage("app", std::move(files)), "cube/cube.gltf");
    EXPECT_EQ(document.images.at(0).path, "textures/checker-board.png");
    EXPECT_EQ(document.images.at(0).mimeType, "image/ktx2");
}

// The buffer views of streams of meshoptimizer decode into their fallback buffer, which the file leaves without bytes, and give the data of the cube that no stream compresses: positions in version 0 of the vertex codec, normals of signed bytes through the octahedral filter and indices of triangles.
TEST_F(GltfReader3DTest, DecodesTheStreamsOfMeshoptimizer) {
    const GltfDocument3D reference = read("cube.glb");
    const GltfDocument3D document = read("mesh-meshopt.glb");
    ASSERT_EQ(document.buffers.size(), 2U);
    EXPECT_EQ(document.buffers[1].storage, GltfBuffer3D::Storage::Decoded);
    ASSERT_TRUE(document.bufferViews.at(1).compression.has_value());
    EXPECT_EQ(document.bufferViews[1].compression->filter, GltfBufferView3D::Compression::Filter::Octahedral);
    EXPECT_EQ(document.bufferViews.at(3).compression->mode, GltfBufferView3D::Compression::Mode::Triangles);
    for (const std::string_view name : {"POSITION", "NORMAL", "TEXCOORD_0"}) {
        EXPECT_EQ(attribute(document, name), attribute(reference, name)) << name;
    }

    EXPECT_EQ(AccessorReader3D::readUnsigned(document, *document.meshes[0].primitives[0].indices), AccessorReader3D::readUnsigned(reference, *reference.meshes[0].primitives[0].indices));
}

// The streams of `KHR_meshopt_compression` decode in version 1 of the vertex codec, their colors through the color filter, here the normals of the cube made colors, and their indices through the codec of index sequences.
TEST_F(GltfReader3DTest, DecodesTheSecondVersionOfTheStreamsOfMeshoptimizer) {
    const GltfDocument3D reference = read("cube.glb");
    const GltfDocument3D document = read("mesh-meshopt-khr.glb");
    EXPECT_EQ(document.bufferViews.at(1).compression->filter, GltfBufferView3D::Compression::Filter::Color);
    EXPECT_EQ(attribute(document, "POSITION"), attribute(reference, "POSITION"));
    EXPECT_EQ(AccessorReader3D::readUnsigned(document, *document.meshes[0].primitives[0].indices), AccessorReader3D::readUnsigned(reference, *reference.meshes[0].primitives[0].indices));

    const std::vector<float> colors = attribute(document, "COLOR_0");
    const std::vector<float> normals = attribute(reference, "NORMAL");
    ASSERT_EQ(colors.size(), 24U * 4U);
    for (std::size_t vertex = 0; vertex < 24; ++vertex) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            EXPECT_NEAR(colors[vertex * 4 + channel], normals[vertex * 3 + channel] * 0.5F + 0.5F, 2.0F / 255.0F);
        }

        EXPECT_NEAR(colors[vertex * 4 + 3], 1.0F, 2.0F / 255.0F);
    }
}

// A mesh of Draco decodes into a buffer after the buffers of the file, with a buffer view for each of its accessors, and gives the triangles of the cube that nothing compresses, though Draco numbers their vertices in another order.
TEST_F(GltfReader3DTest, DecodesTheMeshesOfDraco) {
    const GltfDocument3D document = read("mesh-draco.glb");
    EXPECT_EQ(document.buffers.back().storage, GltfBuffer3D::Storage::Decoded);
    const GltfMesh3D::Primitive& primitive = document.meshes.at(0).primitives.at(0);
    ASSERT_TRUE(primitive.draco.has_value());
    EXPECT_EQ(primitive.draco->attributes.size(), 3U);
    EXPECT_EQ(primitive.mode, GltfMesh3D::Primitive::Mode::Triangles);
    EXPECT_TRUE(document.accessors[*primitive.indices].bufferView.has_value());
    EXPECT_EQ(corners(document), corners(read("cube.glb")));
}

// Tools write one accessor for the indices of the compressed meshes that hold the same triangles, while the data of each mesh gives its own order of the vertices, so each mesh reads the indices of its own data.
TEST_F(GltfReader3DTest, GivesEachMeshOfDracoTheIndicesOfItsData) {
    test::GltfFiles::File file = test::GltfFiles::unpack(package().readAsset("mesh-draco.glb"));
    core::Json& json = file.document;
    core::Json mesh = json["meshes"][0];
    core::Json& data = mesh["primitives"][0]["extensions"]["KHR_draco_mesh_compression"]["bufferView"];
    json["bufferViews"].push_back(json["bufferViews"][data.get<std::size_t>()]);
    data = json["bufferViews"].size() - 1;
    json["meshes"].push_back(mesh);

    const std::size_t accessors = json["accessors"].size();
    const GltfDocument3D document = GltfReader3D::read(test::GltfFiles::glb(file), "shared.glb");
    const GltfMesh3D::Primitive& first = document.meshes.at(0).primitives.at(0);
    const GltfMesh3D::Primitive& second = document.meshes.at(1).primitives.at(0);
    EXPECT_LT(*first.indices, accessors);
    EXPECT_GE(*second.indices, accessors);
    EXPECT_NE(document.accessors[*first.indices].bufferView, document.accessors[*second.indices].bufferView);
    EXPECT_EQ(AccessorReader3D::readUnsigned(document, *second.indices), AccessorReader3D::readUnsigned(document, *first.indices));
}

// The attributes that `KHR_mesh_quantization` allows read as the numbers they store: positions of shorts as whole numbers, twice the cube that a node scales by one half, normals of normalized signed bytes as unit vectors and texture coordinates of unsigned bytes as whole numbers.
TEST_F(GltfReader3DTest, ReadsTheQuantizedAttributes) {
    const GltfDocument3D reference = read("cube.glb");
    const GltfDocument3D document = read("mesh-quantized.glb");
    EXPECT_EQ(document.accessors[*document.meshes.at(0).primitives.at(0).findAttribute("POSITION")].componentType, GltfAccessor3D::ComponentType::Short);
    std::vector<float> doubled = attribute(reference, "POSITION");
    std::ranges::transform(doubled, doubled.begin(), [](float value) { return value * 2.0F; });
    EXPECT_EQ(attribute(document, "POSITION"), doubled);
    EXPECT_EQ(attribute(document, "NORMAL"), attribute(reference, "NORMAL"));
    EXPECT_EQ(attribute(document, "TEXCOORD_0"), attribute(reference, "TEXCOORD_0"));
}

// The accessors of `KHR_accessor_float64` hold doubles wherever floats go, in the positions of a triangle as far away as the radius of the Earth and in the keyframes of its animation, which read with every digit as doubles and rounded as floats.
TEST_F(GltfReader3DTest, ReadsTheDoublesOfItsAccessors) {
    const GltfDocument3D document = read("float64.glb");
    const std::optional<std::size_t> positions = document.meshes.at(0).primitives.at(0).findAttribute("POSITION");
    ASSERT_TRUE(positions);
    EXPECT_EQ(document.accessors[*positions].componentType, GltfAccessor3D::ComponentType::Double);
    EXPECT_EQ(document.accessors[*positions].max, (std::vector<double>{6378138.125, 1.0, 0.0}));

    const std::vector<double> exact = AccessorReader3D::readDoubles(document, *positions);
    ASSERT_EQ(exact.size(), 9U);
    EXPECT_EQ(exact[0], 6378137.125);
    EXPECT_EQ(exact[3], 6378138.125);
    const std::vector<float> rounded = AccessorReader3D::readFloats(document, *positions);
    ASSERT_EQ(rounded.size(), 9U);
    EXPECT_EQ(rounded[0], 6378137.0F);

    const GltfAnimation3D::Sampler& sampler = document.animations.at(0).samplers.at(0);
    EXPECT_EQ(document.accessors[sampler.input].componentType, GltfAccessor3D::ComponentType::Double);
    EXPECT_EQ(AccessorReader3D::readDoubles(document, sampler.input), (std::vector<double>{0.0, 0.5, 1.0}));
    EXPECT_EQ(AccessorReader3D::readDoubles(document, sampler.output)[3], 0.000001);
}

// The copies of `EXT_mesh_gpu_instancing` keep their attributes by name, those of the app among them, each with one element for each copy.
TEST_F(GltfReader3DTest, ReadsTheCopiesOfANode) {
    const GltfDocument3D document = read("instancing.glb");
    const GltfNode3D& fence = document.nodes.at(0);
    ASSERT_EQ(fence.instanceAttributes.size(), 4U);
    const std::optional<std::size_t> translations = fence.findInstanceAttribute("TRANSLATION");
    ASSERT_TRUE(translations);
    EXPECT_EQ(AccessorReader3D::readFloats(document, *translations), (std::vector<float>{0, 0, 0, 2, 0, 0, 4, 0, 0}));
    const std::optional<std::size_t> numbers = fence.findInstanceAttribute("_ID");
    ASSERT_TRUE(numbers);
    EXPECT_EQ(AccessorReader3D::readFloats(document, *numbers), (std::vector<float>{0, 1, 2}));
    EXPECT_FALSE(fence.findInstanceAttribute("COLOR"));
    EXPECT_TRUE(document.nodes.at(1).instanceAttributes.empty());
}

// The levels of `MSFT_lod` name the lower nodes and materials, and the shares of the screen come from the extras of the node.
TEST_F(GltfReader3DTest, ReadsTheLevelsOfDetailOfANodeAndAMaterial) {
    const GltfDocument3D document = read("lod.glb");
    EXPECT_EQ(document.nodes.at(0).lods, (std::vector<std::size_t>{1, 2}));
    EXPECT_EQ(document.nodes.at(0).lodCoverages, (std::vector<float>{0.25F, 0.04F, 0.0025F}));
    EXPECT_TRUE(document.nodes.at(1).lods.empty());
    EXPECT_EQ(document.materials.at(0).lods, (std::vector<std::size_t>{1, 2}));
    EXPECT_TRUE(document.materials.at(1).lods.empty());
}

// The manifold of `EXT_mesh_manifold` draws over the positions of the primitives, and its indices with the merges in place join the faces of the cube at its eight corners.
TEST_F(GltfReader3DTest, ReadsTheManifoldOfAMesh) {
    const GltfDocument3D document = read("manifold.glb");
    const GltfMesh3D& block = document.meshes.at(0);
    ASSERT_TRUE(block.manifold);
    EXPECT_EQ(block.manifold->primitive.findAttribute("POSITION"), block.primitives.at(0).findAttribute("POSITION"));
    ASSERT_TRUE(block.manifold->primitive.indices);
    ASSERT_TRUE(block.manifold->mergeIndices);
    ASSERT_TRUE(block.manifold->mergeValues);
    const std::vector<std::uint32_t> corners = AccessorReader3D::readUnsigned(document, *block.manifold->primitive.indices);
    EXPECT_EQ(corners.size(), 36U);
    EXPECT_EQ(std::set<std::uint32_t>(corners.begin(), corners.end()).size(), 8U);
    EXPECT_FALSE(read("cube.glb").meshes.at(0).manifold);
}

TEST_F(GltfReader3DTest, ReadsTheImageLightOfAScene) {
    const GltfDocument3D document = read("image-light.glb");
    ASSERT_EQ(document.imageLights.size(), 1U);
    EXPECT_EQ(document.scenes.at(0).imageLight, 0U);
    const GltfImageLight3D& light = document.imageLights[0];
    EXPECT_EQ(light.name, "Studio");
    EXPECT_FLOAT_EQ(light.intensity, 2.0F);
    EXPECT_NEAR(light.rotation.x, 0.7071068F, 1.0e-6F);
    EXPECT_NEAR(light.irradianceCoefficients[1].x, 2.0943951F, 1.0e-6F);
    EXPECT_EQ(light.specularImageSize, 16);
    ASSERT_EQ(light.specularImages.size(), 2U);
    EXPECT_EQ(light.specularImages[1][0], 6U);
    EXPECT_FALSE(read("cube.glb").scenes.at(0).imageLight);
}

// The light profiles of `EXT_lights_ies` keep their text, from a buffer view or a `data:` URI, and a node names its profile with the multiplier and the linear color of its light.
TEST_F(GltfReader3DTest, ReadsTheLightProfilesOfNodes) {
    const GltfDocument3D document = read("light-profile.glb");
    ASSERT_EQ(document.lightProfiles.size(), 2U);
    EXPECT_EQ(document.lightProfiles[0].name, "Desk");
    EXPECT_EQ(document.lightProfiles[0].storage, GltfBuffer3D::Storage::BufferView);
    EXPECT_EQ(document.lightProfiles[1].storage, GltfBuffer3D::Storage::DataUri);
    const std::span<const std::uint8_t> desk = document.getLightProfileBytes(0);
    const std::vector<std::uint8_t> file = bytes("desk-lamp.ies");
    EXPECT_TRUE(std::ranges::equal(desk, file));
    const std::span<const std::uint8_t> hall = document.getLightProfileBytes(1);
    EXPECT_TRUE(std::string(hall.begin(), hall.end()).starts_with("IESNA:LM-63-2002\nTILT=NONE"));

    const std::optional<GltfNode3D::ProfileLight>& lamp = document.nodes.at(0).profileLight;
    ASSERT_TRUE(lamp);
    EXPECT_EQ(lamp->profile, 0U);
    EXPECT_FLOAT_EQ(lamp->multiplier, 2.0F);
    EXPECT_EQ(lamp->color, (math::Vec3{1.0F, 0.5F, 0.25F}));
    ASSERT_TRUE(document.nodes.at(1).profileLight);
    EXPECT_FLOAT_EQ(document.nodes.at(1).profileLight->multiplier, 1.0F);
    EXPECT_EQ(document.nodes.at(1).light, 0U);
}

// The videos of `KHR_texture_video` keep their bytes, from a buffer view or a `data:` URI, while a video in a file beside the document stays there and gives its path, and a texture says when its video starts and how it plays.
TEST_F(GltfReader3DTest, ReadsTheVideosOfTextures) {
    const GltfDocument3D document = read("texture-video.glb");
    ASSERT_EQ(document.videos.size(), 2U);
    EXPECT_EQ(document.videos[0].mimeType, "video/webm;codecs=vp9");
    EXPECT_EQ(document.getVideoBytes(0).size(), 9U);
    const std::optional<GltfTexture3D::VideoSource>& screen = document.textures.at(0).video;
    ASSERT_TRUE(screen);
    EXPECT_TRUE(screen->autoplay);
    EXPECT_TRUE(screen->loop);
    EXPECT_EQ(document.textures[0].getImage(), 0U);
    const std::optional<GltfTexture3D::VideoSource>& panel = document.textures.at(1).video;
    ASSERT_TRUE(panel);
    EXPECT_EQ(panel->source, 1U);
    EXPECT_FLOAT_EQ(panel->playhead, 0.25F);
    EXPECT_FALSE(panel->autoplay);

    // clang-format off
    const std::string text = R"({
        "asset": {"version": "2.0"},
        "extensionsUsed": ["KHR_texture_video"],
        "extensions": {"KHR_texture_video": {"videos": [{"uri": "../videos/news.mp4"}, {"uri": "data:video/webm;base64,bG9vcA==", "mimeType": "video/webm;codecs=vp9"}]}}
    })";
    // clang-format on
    std::map<std::string, std::vector<std::uint8_t>> files{{"content/models/television.gltf", {text.begin(), text.end()}}};
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(io::MemoryPackage("app", files), "models/television.gltf")), GltfReadError3D);
    files.emplace("content/videos/news.mp4", std::vector<std::uint8_t>{0});
    const GltfDocument3D television = GltfReader3D::read(io::MemoryPackage("app", std::move(files)), "models/television.gltf");
    EXPECT_EQ(television.videos.at(0).path, "videos/news.mp4");
    EXPECT_TRUE(television.getVideoBytes(0).empty());
    const std::span<const std::uint8_t> loop = television.getVideoBytes(1);
    EXPECT_EQ(std::string(loop.begin(), loop.end()), "loop");
}

// A channel of `KHR_animation_pointer` names no node and keeps its pointer, whatever property it names.
TEST_F(GltfReader3DTest, ReadsTheChannelsOfAnimationPointers) {
    const GltfDocument3D document = read("animation-pointer.glb");
    const std::vector<GltfAnimation3D::Channel>& channels = document.animations.at(0).channels;
    ASSERT_EQ(channels.size(), 8U);
    EXPECT_EQ(channels[0].path, GltfAnimation3D::Path::Pointer);
    EXPECT_FALSE(channels[0].node.has_value());
    EXPECT_EQ(channels[0].pointer, "/nodes/0/translation");
    EXPECT_EQ(channels[4].pointer, "/materials/0/pbrMetallicRoughness/baseColorFactor");
    EXPECT_EQ(channels[7].pointer, "/materials/0/extensions/VENDOR_materials_glow/glowFactor");
    EXPECT_EQ(document.animations[0].samplers[1].interpolation, animation::Interpolation::Step);
}

// A decode of an image names the image and the file, and refuses an image longer than the largest side that the caller names.
TEST_F(GltfReader3DTest, DecodesImagesWithinTheLargestSide) {
    const GltfDocument3D document = read("cube.glb");
    EXPECT_THROW(static_cast<void>(document.decodeImage(0, 8, kDecoders)), std::runtime_error);
    EXPECT_THROW(static_cast<void>(document.decodeImage(3, 64, kDecoders)), std::out_of_range);
}

} // namespace haylen::gltf
