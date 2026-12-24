#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/ShaderPackages.hpp"

namespace haylen::graphics3d {

// Makes materials of 3D: shared handles whose changes every handle sees, numbers of their own and versions that grow, and the checks of their options.
class Material3DTest : public ::testing::Test {};

TEST_F(Material3DTest, SharesItsOptionsBetweenHandlesAndCountsItsChanges) {
    const Material3D first = Material3D::create();
    Material3D handle = first;
    const Material3D second = Material3D::create();
    EXPECT_EQ(handle, first);
    EXPECT_NE(second.getId(), first.getId());
    EXPECT_EQ(first.getVersion(), 1U);

    handle.setOptions({.alphaMode = Material3D::AlphaMode::Mask, .alphaCutoff = 0.25F, .doubleSided = true});
    EXPECT_EQ(first.getOptions().alphaMode, Material3D::AlphaMode::Mask);
    EXPECT_FLOAT_EQ(first.getOptions().alphaCutoff, 0.25F);
    EXPECT_TRUE(first.getOptions().doubleSided);
    EXPECT_EQ(first.getVersion(), 2U);
}

// The type registry describes the options that a person tunes with their defaults from a new material, and changes them through the checks of the material.
TEST_F(Material3DTest, DescribesTheOptionsThatAPersonTunesInTheTypeRegistry) {
    core::TypeRegistry types;
    const core::TypeDescriptor& type = types.add<Material3D>();
    const core::TypeDescriptor::Property* roughness = type.findProperty("roughness");
    ASSERT_NE(roughness, nullptr);
    EXPECT_EQ(roughness->getGroup(), "Surface");
    EXPECT_EQ(roughness->getRange(), (core::TypeDescriptor::Range{.min = 0.0, .max = 1.0}));
    ASSERT_TRUE(roughness->getDefaultValue().has_value());
    EXPECT_DOUBLE_EQ(roughness->getDefaultValue()->getNumber(), 0.5);
    EXPECT_EQ(type.findProperty("baseColorTexture"), nullptr);

    const core::TypeDescriptor::Property* alphaMode = type.findProperty("alphaMode");
    ASSERT_NE(alphaMode, nullptr);
    EXPECT_EQ(alphaMode->getEnumNameAt(3), "blend");

    Material3D material = Material3D::create();
    type.write(&material, *roughness, core::Variant::fromNumber(0.25));
    EXPECT_FLOAT_EQ(material.getOptions().roughness, 0.25F);
    EXPECT_EQ(material.getVersion(), 2U);
    EXPECT_THROW(type.write(&material, *roughness, core::Variant::fromNumber(2.0)), std::invalid_argument);
    EXPECT_FLOAT_EQ(material.getOption<&Material3D::Options::roughness>(), 0.25F);
}

// Options, values and textures that the material already holds keep its version, so a view where the app sets them in every frame holds still.
TEST_F(Material3DTest, KeepsItsVersionForWhatItAlreadyHolds) {
    Material3D::Options options{.model = Material3D::Model::Unlit};
    options.shader = graphics::Shader::parse(test::MaterialShaders::rawPattern(), "pattern.shader");
    Material3D material = Material3D::create(options);
    material.setOptions(options);
    EXPECT_EQ(material.getVersion(), 1U);

    const math::Color tint{.r = 0.2F, .g = 0.4F, .b = 0.6F, .a = 1.0F};
    material.set("test_tint", tint);
    material.set("test_tint", tint);
    EXPECT_EQ(material.getVersion(), 2U);
    material.setTexture("test_texture", graphics::Texture{});
    EXPECT_EQ(material.getVersion(), 2U);

    options.doubleSided = true;
    material.setOptions(options);
    EXPECT_EQ(material.getVersion(), 3U);
}

TEST_F(Material3DTest, RefusesSharesOutsideTheirRangeAndAColorThatIsNotFinite) {
    EXPECT_THROW(static_cast<void>(Material3D::create({.alphaCutoff = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.metallic = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.roughness = -0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.occlusionStrength = 2.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.normalScale = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.emissiveColor = {.r = std::numeric_limits<float>::quiet_NaN()}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.emissiveStrength = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.baseColor = {.r = std::numeric_limits<float>::quiet_NaN()}})), std::invalid_argument);

    // A refused change keeps the options and the version that the material had.
    Material3D material = Material3D::create();
    EXPECT_THROW(material.setOptions({.alphaCutoff = -0.5F}), std::invalid_argument);
    EXPECT_FLOAT_EQ(material.getOptions().alphaCutoff, 0.5F);
    EXPECT_EQ(material.getVersion(), 1U);
}

// A render state that cannot draw is refused: a blend for a surface that is not blended, a bias that is not finite, an order out of its range, a blend equation that reads the blend color and an empty tag.
TEST_F(Material3DTest, RefusesARenderStateThatCannotDraw) {
    using Blend = Material3D::Blend;
    using Factor = gpu::Device::BlendFactor;
    EXPECT_THROW(static_cast<void>(Material3D::create({.blend = Blend::Additive})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.depthBias = std::numeric_limits<float>::infinity()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.renderOrder = Material3D::kMaxRenderOrder + 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .blend = Blend::Custom, .blendEquation = {.sourceColor = Factor::BlendColor}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.tags = {""}})), std::invalid_argument);

    const Material3D glow = Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .blend = Blend::Additive, .renderOrder = Material3D::kMinRenderOrder, .tags = {"water"}});
    EXPECT_EQ(glow.getOptions().blend, Blend::Additive);
    EXPECT_EQ(glow.getOptions().tags.front(), "water");
}

// A cap is one flat opaque face that the stencil finds, so every material that draws otherwise closes no cut, while a material that cannot close its own takes another one, and one that names itself holds no handle of itself.
TEST_F(Material3DTest, ClosesItsCutsOnlyWithAMaterialOfAFlatOpaqueFace) {
    using Alpha = Material3D::AlphaMode;
    const Material3D::ClipCap own{.closes = true};
    const Material3D flat = Material3D::create();
    const std::array<Material3D::Options, 6> refused{{{.alphaMode = Alpha::Mask}, {.alphaMode = Alpha::Blend}, {.transmission = 1.0F}, {.depthWrite = Material3D::DepthWrite::Never}, {.overlay = true}, {.stencil = Material3D::Stencil{}}}};
    for (Material3D::Options options : refused) {
        EXPECT_THROW(static_cast<void>(Material3D::create({.clipCap = Material3D::ClipCap::of(Material3D::create(options))})), std::invalid_argument);
        options.clipCap = own;
        EXPECT_THROW(static_cast<void>(Material3D::create(options)), std::invalid_argument);
        options.clipCap = Material3D::ClipCap::of(flat);
        const Material3D closed = Material3D::create(options);
        ASSERT_NE(closed.findClipCap(), nullptr);
        EXPECT_TRUE(*closed.findClipCap() == flat);
        EXPECT_THROW(static_cast<void>(Material3D::create({.clipCap = Material3D::ClipCap::of(closed)})), std::invalid_argument);
    }

    EXPECT_EQ(flat.findClipCap(), nullptr);
    Material3D itself = Material3D::create();
    itself.setOption<&Material3D::Options::clipCap>(Material3D::ClipCap::of(itself));
    EXPECT_EQ(itself.getOptions().clipCap, own);
}

// A surface shader whose programs read a storage buffer of their own draws through no material, since no material binds one.
TEST_F(Material3DTest, RefusesSurfaceShadersThatReadStorageBuffersOfTheirOwn) {
    test::EngineFixture fixture;
    graphics::ShaderPackage::Layout layout;
    layout.storageBuffers = {{.name = "records", .stage = 0, .slot = 3, .stride = 16}};
    layout.outputs = 1;
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::material("surface3d", layout)));

    try {
        static_cast<void>(Material3D::create({.shader = shader}));
        FAIL() << "A material of 3D took a surface shader that reads a storage buffer of its own.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("The surface shader \"surface3d\" reads the storage buffer \"records\", which no material binds."), std::string::npos) << error.what();
    }
}

// The transmission of a material is a share, its index of refraction 1 or more, its thickness 0 or more and its attenuation distance above 0, and only a lit surface transmits, whatever its alpha mode.
TEST_F(Material3DTest, TakesTransmissionForALitSurfaceOfAnyAlphaMode) {
    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .transmission = 1.0F, .ior = 1.33F, .thickness = 0.2F, .attenuationDistance = 0.5F})));
    EXPECT_THROW(static_cast<void>(Material3D::create({.transmission = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.ior = 0.9F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.thickness = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.attenuationDistance = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.attenuationColor = {.g = std::numeric_limits<float>::infinity()}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.model = Material3D::Model::Unlit, .transmission = 0.5F})), std::invalid_argument);
    for (const Material3D::AlphaMode mode : {Material3D::AlphaMode::Opaque, Material3D::AlphaMode::Mask, Material3D::AlphaMode::Hashed, Material3D::AlphaMode::Blend}) {
        const Material3D glass = Material3D::create({.alphaMode = mode, .transmission = 0.5F});
        EXPECT_TRUE(Material3D::isTransmissive(glass.getOptions()));
    }
}

// A lit material reflects an environment of its own, which every handle of the environment shares, and an unlit one without an environment mapping reflects none.
TEST_F(Material3DTest, TakesAReflectionEnvironmentOnlyForASurfaceThatShowsASky) {
    const lighting3d::Environment3D studio = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio});
    Material3D material = Material3D::create({.reflectionEnvironment = studio});
    EXPECT_EQ(material.getOption<&Material3D::Options::reflectionEnvironment>(), studio);
    EXPECT_THROW(material.setOption<&Material3D::Options::model>(Material3D::Model::Unlit), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.model = Material3D::Model::Unlit, .reflectionEnvironment = studio})), std::invalid_argument);
}

// A surface fades with the distance either way between two distances of 0 or more, only as the standard surface of a hashed or blended material.
TEST_F(Material3DTest, FadesWithTheDistanceOnlyThroughItsAlpha) {
    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.alphaMode = Material3D::AlphaMode::Hashed, .fadeStart = 30.0F, .fadeEnd = 40.0F})));
    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .fadeStart = 2.0F, .fadeEnd = 0.5F})));
    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.fadeStart = 5.0F, .fadeEnd = 5.0F})));
    EXPECT_THROW(static_cast<void>(Material3D::create({.fadeStart = 30.0F, .fadeEnd = 40.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.alphaMode = Material3D::AlphaMode::Hashed, .fadeStart = -1.0F, .fadeEnd = 40.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .fadeStart = 1.0F, .fadeEnd = std::numeric_limits<float>::infinity()})), std::invalid_argument);
}

// The metallic and roughness, normal and occlusion textures hold values, so a texture of colors there is a mistake that the material names, while its color textures take colors.
TEST_F(Material3DTest, TakesOnlyLinearTexturesForItsValues) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture colors = device.createTexture(graphics::Image(2, 2));
    const graphics::Texture values = device.createTexture(graphics::Image(2, 2), {.colorSpace = graphics::Texture::ColorSpace::Linear});

    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.baseColorTexture = colors, .metallicRoughnessTexture = values, .normalTexture = values, .occlusionTexture = values, .emissiveTexture = colors})));
    try {
        static_cast<void>(Material3D::create({.normalTexture = colors}));
        ADD_FAILURE() << "The material took a texture of colors for its normals.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The normal texture of a material holds values, not colors, so it takes a texture of the color space \"linear\", such as one loaded with the option colorSpace = \"linear\", not one of \"srgb\".");
    }

    EXPECT_THROW(static_cast<void>(Material3D::create({.metallicRoughnessTexture = colors})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.occlusionTexture = colors})), std::invalid_argument);
}

// The layers follow the ranges of their extensions of glTF, and a material has layers once one of them changes how its surface reflects.
TEST_F(Material3DTest, TakesLayersWithinTheRangesOfTheirExtensions) {
    EXPECT_FALSE(Material3D::create().hasExtensions());
    EXPECT_FALSE(Material3D::create({.dispersion = 0.5F}).hasExtensions());
    EXPECT_TRUE(Material3D::create({.clearcoat = 1.0F, .clearcoatRoughness = 0.1F}).hasExtensions());
    EXPECT_TRUE(Material3D::create({.sheenColor = math::Color::white()}).hasExtensions());
    EXPECT_TRUE(Material3D::create({.specular = 0.5F}).hasExtensions());

    EXPECT_THROW(static_cast<void>(Material3D::create({.dispersion = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.clearcoat = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.sheenColor = {.r = std::numeric_limits<float>::quiet_NaN()}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.iridescenceIor = 0.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.iridescenceThicknessMinimum = -1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.flakeDensity = 0.0F})), std::invalid_argument);
    try {
        static_cast<void>(Material3D::create({.anisotropy = 2.0F}));
        ADD_FAILURE() << "The material took an anisotropy past 1.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The anisotropy of a material must lie from 0 to 1.");
    }
}

// Subsurface scattering draws through the variants of the extensions, with a radius above 0 and an anisotropy between its ends.
TEST_F(Material3DTest, TakesSubsurfaceScatteringWithARadiusAndAnAnisotropyBetweenItsEnds) {
    const Material3D skin = Material3D::create({.thickness = 0.02F, .subsurface = 1.0F, .subsurfaceColor = {.r = 1.0F, .g = 0.6F, .b = 0.5F}, .subsurfaceRadius = 0.005F, .subsurfaceAnisotropy = 0.8F});
    EXPECT_TRUE(skin.hasExtensions());
    EXPECT_FALSE(Material3D::create({.subsurfaceRadius = 0.1F}).hasExtensions());

    EXPECT_THROW(static_cast<void>(Material3D::create({.subsurface = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.subsurfaceRadiusScale = {.g = std::numeric_limits<float>::infinity()}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.subsurfaceRadius = 0.0F})), std::invalid_argument);
    try {
        static_cast<void>(Material3D::create({.subsurfaceAnisotropy = 1.0F}));
        ADD_FAILURE() << "The material took a subsurface anisotropy of 1.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The subsurface anisotropy of a material must lie between -1 and 1, without either end.");
    }
}

// The scatter of the transmission draws through the variants of the extensions, with a share from 0 to 1 and an anisotropy between its ends.
TEST_F(Material3DTest, TakesATransmissionScatterWithAnAnisotropyBetweenItsEnds) {
    const Material3D frosted = Material3D::create({.transmission = 1.0F, .transmissionScatter = 1.0F, .transmissionScatterColor = {.r = 0.9F, .g = 0.95F, .b = 1.0F}, .transmissionScatterAnisotropy = 0.6F});
    EXPECT_TRUE(frosted.hasExtensions());
    EXPECT_FALSE(Material3D::create({.transmission = 1.0F, .transmissionScatterAnisotropy = 0.6F}).hasExtensions());

    EXPECT_THROW(static_cast<void>(Material3D::create({.transmissionScatter = 1.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.transmissionScatterColor = {.b = std::numeric_limits<float>::quiet_NaN()}})), std::invalid_argument);
    try {
        static_cast<void>(Material3D::create({.transmissionScatterAnisotropy = -1.0F}));
        ADD_FAILURE() << "The material took a transmission scatter anisotropy of -1.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The transmission scatter anisotropy of a material must lie between -1 and 1, without either end.");
    }
}

// Every map of the material names a layer of one texture array of values, the first or second texture coordinates and a wrap without a border.
TEST_F(Material3DTest, TakesTheMapsOfItsLayersFromOneTextureArrayOfValues) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Image image(2, 2);
    const std::array<const graphics::Image*, 2> images{&image, &image};
    const graphics::Texture layers = MapTexture3D::create(device, images);
    const graphics::Texture flat = device.createTexture(image, {.colorSpace = graphics::Texture::ColorSpace::Linear});

    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.mapTexture = layers, .clearcoatMap = {.layer = 1, .transform = {.texCoord = 1}}, .sheenColorMap = {.layer = 0, .wrapU = graphics::Texture::Wrap::Mirror}})));
    EXPECT_THROW(static_cast<void>(Material3D::create({.mapTexture = flat})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.mapTexture = layers, .specularMap = {.layer = 0, .transform = {.texCoord = 2}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.mapTexture = layers, .anisotropyMap = {.layer = 0, .wrapV = graphics::Texture::Wrap::Border}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.mapTexture = layers, .iridescenceMap = {.layer = 0, .transform = {.rotation = std::numeric_limits<float>::infinity()}}})), std::invalid_argument);
    try {
        static_cast<void>(Material3D::create({.mapTexture = layers, .clearcoatNormalMap = {.layer = 2}}));
        ADD_FAILURE() << "The material took a map of a layer that its map texture lacks.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "A map of a material names a layer that its map texture of 2 layers lacks. Give the material a map texture with that layer, or leave the map out.");
    }
}

// The projection, stochastic tiling and the maps of the relief, the details, the alpha and the light take the extensions, whose alpha the passes that read only the alpha follow, within the ranges of their values and only on the standard surface.
TEST_F(Material3DTest, ProjectsTilesAndReliefsItsTexturesThroughTheExtensions) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Image image(2, 2);
    const std::array<const graphics::Image*, 2> images{&image, &image};
    const graphics::Texture layers = MapTexture3D::create(device, images);

    const Material3D projected = Material3D::create({.projection = Material3D::Projection::Object, .projectionScale = 2.0F, .projectionSharpness = 8.0F});
    EXPECT_TRUE(projected.hasExtensions());
    EXPECT_TRUE(projected.hasExtendedAlpha());
    EXPECT_TRUE(Material3D::create({.model = Material3D::Model::Unlit, .stochasticTiling = true}).hasExtendedAlpha());
    EXPECT_FALSE(Material3D::create({.clearcoat = 1.0F}).hasExtendedAlpha());

    const Material3D relief = Material3D::create({.heightScale = 0.08F, .detailNormalScale = 0.5F, .lightMapRange = 4.0F, .mapTexture = layers, .alphaMap = {.layer = 0}, .heightMap = {.layer = 1}, .detailColorMap = {.layer = 0, .transform = {.scale = {8.0F, 8.0F}}}, .detailNormalMap = {.layer = 1}, .lightMap = {.layer = 0, .transform = {.texCoord = 1}}});
    EXPECT_TRUE(relief.hasExtendedAlpha());
    EXPECT_TRUE(Material3D::readsSecondCoordinates(relief.getOptions()));

    EXPECT_THROW(static_cast<void>(Material3D::create({.projectionScale = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.projectionSharpness = 0.5F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.heightScale = -0.1F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.detailNormalScale = std::numeric_limits<float>::quiet_NaN()})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.lightMapRange = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.mapTexture = layers, .lightMap = {.layer = 2}})), std::invalid_argument);
}

// Each texture reads the first or second texture coordinates through a finite transform, and the material tells whether a texture or a map it has reads the second ones.
TEST_F(Material3DTest, ReadsItsTexturesThroughTheirTransforms) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture texture = device.createTexture(graphics::Image(2, 2));
    const Material3D::TextureTransform second{.texCoord = 1};

    EXPECT_FALSE(Material3D::readsSecondCoordinates({.emissiveTransform = second}));
    EXPECT_TRUE(Material3D::readsSecondCoordinates({.emissiveTexture = texture, .emissiveTransform = second}));
    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.baseColorTexture = texture, .baseColorTransform = {.texCoord = 1, .offset = {0.5F, 0.0F}, .rotation = 1.0F, .scale = {2.0F, -1.0F}}})));
    EXPECT_THROW(static_cast<void>(Material3D::create({.normalTransform = {.texCoord = 2}})), std::invalid_argument);
    try {
        static_cast<void>(Material3D::create({.occlusionTransform = {.scale = {std::numeric_limits<float>::quiet_NaN(), 1.0F}}}));
        ADD_FAILURE() << "The material took a transform that is not finite.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The offset, rotation and scale of a texture or a map of a material must be finite numbers.");
    }
}

// The depth texture of a render target holds distances, so a material takes the color of the target and refuses its depth.
TEST_F(Material3DTest, TakesTheColorOfARenderTargetAndRefusesItsDepth) {
    test::EngineFixture fixture;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::RenderTarget target = device.createRenderTarget(4, 4, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .depthTexture = true});

    EXPECT_NO_THROW(static_cast<void>(Material3D::create({.baseColorTexture = target.getTexture(), .emissiveTexture = target.getTexture()})));
    try {
        static_cast<void>(Material3D::create({.baseColorTexture = target.getDepthTexture()}));
        ADD_FAILURE() << "The material took the depth of a render target for its colors.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The base color texture of a material must hold colors, not the depth of a render target.");
    }
}

// The textures of a material are filtered, so one in a format that the device samples only without filtering is refused.
TEST_F(Material3DTest, RefusesATextureThatTheDeviceDoesNotFilter) {
    test::EngineFixture fixture;
    const std::vector<std::byte> texel(16);
    const std::array<std::span<const std::byte>, 1> levels{texel};
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Device::TextureData{.width = 1, .height = 1, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels});

    try {
        static_cast<void>(Material3D::create({.baseColorTexture = texture}));
        ADD_FAILURE() << "The material took a texture that the device does not filter.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string_view(error.what()), "The base color texture of a material is filtered, and this device samples the format \"rgba32Float\" only without filtering. Give it a texture in a format that the device filters, as its format support tells, such as \"rgba16Float\".");
    }
}

} // namespace haylen::graphics3d
