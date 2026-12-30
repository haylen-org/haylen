#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/graphics/LightClusters3D.hpp"
#include "3d/graphics/LightCulling3D.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/MotionProbe.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "gpu/support/ViewCapture3D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/animation/Skinning3D.hpp"
#include "haylen/3d/graphics/Afterimage3D.hpp"
#include "haylen/3d/graphics/AmbientOcclusion3D.hpp"
#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/AntialiasingMaterial3D.hpp"
#include "haylen/3d/graphics/Ascii3D.hpp"
#include "haylen/3d/graphics/Bend3D.hpp"
#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Bloom3D.hpp"
#include "haylen/3d/graphics/Blur3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/ColorLook3D.hpp"
#include "haylen/3d/graphics/ColorVision3D.hpp"
#include "haylen/3d/graphics/Crt3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/DepthOfField3D.hpp"
#include "haylen/3d/graphics/EdgeLines3D.hpp"
#include "haylen/3d/graphics/EffectMaterial3D.hpp"
#include "haylen/3d/graphics/EyeDome3D.hpp"
#include "haylen/3d/graphics/FlashReduction3D.hpp"
#include "haylen/3d/graphics/FogVolumeInstance3D.hpp"
#include "haylen/3d/graphics/Fur3D.hpp"
#include "haylen/3d/graphics/Glitch3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/3d/graphics/Halftone3D.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/Lens3D.hpp"
#include "haylen/3d/graphics/LensFlares3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Mirror3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/MotionBlur3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/Pixelation3D.hpp"
#include "haylen/3d/graphics/PlanarCamera3D.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/Posterize3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/RadialBlur3D.hpp"
#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/SceneTransition3D.hpp"
#include "haylen/3d/graphics/ScreenGlobalIllumination3D.hpp"
#include "haylen/3d/graphics/ScreenReflections3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/ShieldHits3D.hpp"
#include "haylen/3d/graphics/Smaa3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/graphics/TemporalAntialiasing3D.hpp"
#include "haylen/3d/graphics/VertexAnimation3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Modules3DClient.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/3d/particles/VectorField3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/ColorLut.hpp"
#include "haylen/graphics/ColorVision.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FeatureViews3D.hpp"
#include "support/ParticleDrift3D.hpp"

namespace haylen::gpu {

// Draws render worlds with the 3D renderer of a real engine on the device of each graphics API, through a capture into a render target, and reads its pixels back: depth, indices of 16 and 32 bits, blending, the light of the clear color through the output of a view, 2D drawn over 3D, surfaces lit by directional, point and spot lights, the textures of lit materials, the shadows of the sun and of spot lights, and the meshes that skins and morph targets deform on the GPU as the CPU poses them.
class GpuRenderer3DTest : public ::testing::TestWithParam<Api> {
  protected:
    static constexpr int kSize = 64;

    // The difference in 255ths that a channel may take.
    static constexpr float kTolerance = 3.0F / 255.0F;

    // The difference in linear light that a lit pixel may take from the light that the metallic and roughness model of glTF gives it.
    static constexpr float kLightTolerance = 0.012F;

    // The temporal antialiasing with the jitter of the frame that a test names, in the place of the count of the frames of the view, which grows by the frames that waited for a program or a bake and so tells how busy the machine is.
    class NumberedAntialiasing final : public graphics3d::Antialiasing3D {
      public:
        explicit NumberedAntialiasing(graphics::Device& device) : temporal(device) {}

        [[nodiscard]] Support getSupport(graphics3d::Tier3D tier, const Device::Capabilities& capabilities) const override {
            return temporal.getSupport(tier, capabilities);
        }
        [[nodiscard]] Needs getNeeds(graphics3d::Tier3D tier, const Device::Capabilities& capabilities) const override {
            return temporal.getNeeds(tier, capabilities);
        }
        [[nodiscard]] math::Vec2 getJitter(std::uint64_t, float enlargement) const override {
            return temporal.getJitter(number, enlargement);
        }
        Result render(const Frame& frame) override {
            return temporal.render(frame);
        }
        [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override {
            return temporal.getTileChanges(reach);
        }

        std::uint64_t number = 0;

      private:
        graphics3d::TemporalAntialiasing3D temporal;
    };

    // A glow of an sRGB color at a strength, with the colors of the screen that the reference curves of AgX and ACES give its light, from the definitions of the curves with the exact primaries of Rec. 2020 in double precision.
    struct ReferenceGlow {
        std::uint32_t color = 0;
        float strength = 1.0F;
        std::uint32_t agx = 0;
        std::uint32_t aces = 0;
    };

    // Gray from middle gray to 16 times white, and the primaries at 4 times white, beyond what a display of sRGB shows.
    static constexpr std::array<ReferenceGlow, 7> kReferenceGlows{{
        {.color = 0xFFFFFFFFU, .strength = 0.18F, .agx = 0xFF808080U, .aces = 0xFF5B5B5BU},
        {.color = 0xFFFFFFFFU, .strength = 1.0F, .agx = 0xFFCACACAU, .aces = 0xFFCECECEU},
        {.color = 0xFFFFFFFFU, .strength = 4.0F, .agx = 0xFFEFEFEFU, .aces = 0xFFF5F5F5U},
        {.color = 0xFFFFFFFFU, .strength = 16.0F, .agx = 0xFFFEFEFEU, .aces = 0xFFFEFEFEU},
        {.color = 0xFFFF0000U, .strength = 4.0F, .agx = 0xFFFFA48EU, .aces = 0xFFFF6D36U},
        {.color = 0xFF00FF00U, .strength = 4.0F, .agx = 0xFFC9F0ADU, .aces = 0xFFD3F6A2U},
        {.color = 0xFF0000FFU, .strength = 4.0F, .agx = 0xFF83A8FFU, .aces = 0xFF5E0FFAU},
    }};

    // The base color of the lit surfaces, an sRGB gray of 0.5, which is about 0.214 in linear light, so no lit pixel reaches the top of the range.
    static constexpr math::Color kGray{.r = 0.5F, .g = 0.5F, .b = 0.5F, .a = 1.0F};

    void SetUp() override {
        if (GetParam() == Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<test::LoggedErrors>();

        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        } catch (const std::runtime_error& error) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
        }

        ASSERT_TRUE(fixture->readShaders3D());

        // A mobile GPU starts with a quality of one sample, while the images that the tests compare with hold the count that suits the device.
        graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
        graphics3d::Quality3D quality = renderer.getQuality();
        quality.samples.reset();
        renderer.setQuality(quality);
        target = fixture->engine().getGraphics().createRenderTarget(kSize, kSize);
        camera.position = {0.0F, 0.0F, 4.0F};
        camera.clearColor = math::Color::black();

        // The tests read the light of the view as it is, clipped at 1, unless they check a curve of tone mapping.
        camera.post.toneMapping = "none";
    }

    // Whether the lights of 3D cast shadows on the device, which a driver of the table of driver issues keeps from them.
    static constexpr std::string_view kNoShadows = "The device breaks the comparisons of the shadow maps of 3D where a draw also reads their depths, which the capability \"depthReadsBesideComparisons\" tells, so its lights cast no shadows and its transmissive surfaces show no light behind them.";

    [[nodiscard]] bool castsShadows() const {
        return fixture->engine().getGraphics().getGpu().getCapabilities().depthReadsBesideComparisons;
    }

    // The world, the meshes and the engine with its device go before the surface they draw into.
    void TearDown() override {
        methods.clear();
        numbered.reset();
        world.reset();
        triangle = {};
        target = {};
        fixture.reset();
        surface.reset();

        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    // A triangle that covers the middle of the view from the camera at 4 meters.
    [[nodiscard]] graphics3d::Mesh3D makeTriangle() {
        graphics3d::MeshData3D data;
        data.positions = {{-2.0F, -2.0F, 0.0F}, {2.0F, -2.0F, 0.0F}, {0.0F, 2.0F, 0.0F}};
        data.indices = {0, 1, 2};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    // A square of 20 meters that faces the camera at the origin, so it covers the whole view, with the normals the options ask for, and texture coordinates that grow to the right and up, with their tangents when the options ask for them.
    [[nodiscard]] graphics3d::Mesh3D makeWall(bool withNormals, bool withTangents = false) {
        graphics3d::MeshData3D data;
        data.positions = {{-10.0F, -10.0F, 0.0F}, {10.0F, -10.0F, 0.0F}, {10.0F, 10.0F, 0.0F}, {-10.0F, 10.0F, 0.0F}};
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        if (withNormals) {
            data.normals.assign(4, {0.0F, 0.0F, 1.0F});
        }

        data.indices = {0, 1, 2, 0, 2, 3};
        if (withTangents) {
            data.generateTangents();
        }

        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    // The place in the world of a point of the view in pixels from its top left corner, on the plane through the origin that faces the camera at 4 meters.
    [[nodiscard]] static math::Vec3 getPlace(math::Vec2 pixel) {
        constexpr float kMiddle = kSize * 0.5F;
        const float metersPerPixel = 4.0F * std::tan(math::Math::kPi / 6.0F) / kMiddle;
        return {(pixel.x - kMiddle) * metersPerPixel, (kMiddle - pixel.y) * metersPerPixel, 0.0F};
    }

    // The transform that brings the wall of `makeWall` onto that plane as a square around a point of the view, whose edges lie as many pixels away from it.
    [[nodiscard]] static math::Mat4 getSquare(math::Vec2 middle, float reach) {
        const float scale = getPlace({kSize * 0.5F + reach, 0.0F}).x / 10.0F;
        return math::Mat4::compose(getPlace(middle), math::Quat::identity(), {scale, scale, 1.0F});
    }

    graphics3d::MeshInstance3D addSquare(math::Vec2 middle, float reach, math::Color color) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color});
        return world->add({.mesh = makeWall(false), .materials = {material}, .transform = getSquare(middle, reach)});
    }

    // Draws the world through one effect of the lens.
    [[nodiscard]] graphics::Image readWith(std::string_view name, graphics3d::PostSettings3D settings) {
        camera.samples = 1;
        camera.post.effects = {{.name = std::string(name), .settings = std::move(settings)}};
        return readScene();
    }

    // Adds an emitter with one particle at the origin to the world, which moved for a moment.
    [[nodiscard]] std::shared_ptr<particles3d::ParticleEmitter3D> addSpark(particles3d::EmitterConfig3D config) {
        config.rate = 0.0F;
        config.bursts = {{.count = {1, 1}}};
        const std::shared_ptr<particles3d::ParticleEmitter3D> spark = fixture->engine().getService<particles3d::Particles3DPlugin>().makeEmitter(std::move(config));
        spark->update(0.001F);
        world->addPart(spark);
        return spark;
    }

    // Particles of 2 meters in half of the red light, with the blend.
    [[nodiscard]] static particles3d::EmitterConfig3D makeGlow(graphics3d::Material3D::Blend blend) {
        return {.startSize = {2.0F, 2.0F}, .endSize = {2.0F, 2.0F}, .colors = {math::Color::fromLinear({0.5F, 0.0F, 0.0F, 1.0F})}, .blend = blend};
    }

    // The surface shader and the raw shader that draw a sphere inside their mesh, by the name of each.
    [[nodiscard]] static std::array<std::pair<std::string_view, graphics::Shader>, 2> getMarchedSphereShaders() {
        return {{{"surface", graphics::Shader::parse(core::EmbeddedFiles::getMarchedSphereShader())}, {"raw", graphics::Shader::parse(core::EmbeddedFiles::getRawSphereShader())}}};
    }

    // An unlit material of a shader of `getMarchedSphereShaders` that draws a sphere of the center and the radius in the world inside its mesh in the color, and writes the depth of the points of the sphere in every pass.
    [[nodiscard]] static graphics3d::Material3D makeMarchedSphere(const graphics::Shader& shader, math::Color color, math::Vec3 center, float radius) {
        graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
        options.shader = shader;
        graphics3d::Material3D material = graphics3d::Material3D::create(options);
        const std::array colorValues{color.r, color.g, color.b, 1.0F};
        const std::array sphere{center.x, center.y, center.z, radius};
        material.set("test_color", colorValues);
        material.set("test_sphere", sphere);
        return material;
    }

    // A texture of one color, whose values reach the program as they are.
    [[nodiscard]] graphics::Texture makeFlat(math::Color color) {
        return fixture->engine().getGraphics().createTexture(1, 1, color, {.colorSpace = graphics::Texture::ColorSpace::Linear});
    }

    // An unlit red wall left of the edge and a blue one right of it, 2 meters behind the origin, which transmissive surfaces show behind them.
    void addSplitWall(float edge) {
        graphics3d::MeshData3D half;
        half.positions = {{0.0F, -10.0F, 0.0F}, {10.0F, -10.0F, 0.0F}, {10.0F, 10.0F, 0.0F}, {0.0F, 10.0F, 0.0F}};
        half.indices = {0, 1, 2, 0, 2, 3};
        const graphics3d::Mesh3D side = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), half);
        const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
        const graphics3d::Material3D blue = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 0.0F, 1.0F, 1.0F}});
        static_cast<void>(world->add({.mesh = side, .materials = {red}, .transform = math::Mat4::compose({edge - 10.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        static_cast<void>(world->add({.mesh = side, .materials = {blue}, .transform = math::Mat4::compose({edge, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    // Whether the device samples the depth image of 3D views, which the G-buffer keeps for the surfaces that read it.
    [[nodiscard]] bool samplesViewDepth() {
        const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
        return fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(renderer.getDepthFormat()).sample;
    }

    void addWall(const graphics3d::Mesh3D& mesh, graphics3d::Material3D::Options options) {
        options.baseColor = kGray;
        options.roughness = 1.0F;
        static_cast<void>(world->add({.mesh = mesh, .materials = {graphics3d::Material3D::create(options)}}));
    }

    // A sphere of the radius with its normals, and with texture coordinates that run around it and down it when asked, made of rings from the top to the bottom, whose triangles run counter-clockwise seen from outside.
    [[nodiscard]] static graphics3d::MeshData3D getSphereData(float radius, bool withCoordinates = false) {
        constexpr std::uint32_t kRings = 24;
        constexpr std::uint32_t kSegments = 48;
        graphics3d::MeshData3D data;
        for (std::uint32_t ring = 0; ring <= kRings; ++ring) {
            const float polar = math::Math::kPi * static_cast<float>(ring) / static_cast<float>(kRings);
            for (std::uint32_t segment = 0; segment <= kSegments; ++segment) {
                const float azimuth = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(kSegments);
                const math::Vec3 normal{std::sin(polar) * std::sin(azimuth), std::cos(polar), std::sin(polar) * std::cos(azimuth)};
                data.positions.push_back(normal * radius);
                data.normals.push_back(normal);
                if (withCoordinates) {
                    data.uv0.push_back({static_cast<float>(segment) / static_cast<float>(kSegments), static_cast<float>(ring) / static_cast<float>(kRings)});
                }
            }
        }

        for (std::uint32_t ring = 0; ring < kRings; ++ring) {
            for (std::uint32_t segment = 0; segment < kSegments; ++segment) {
                const std::uint32_t top = ring * (kSegments + 1) + segment;
                const std::uint32_t bottom = top + kSegments + 1;
                data.indices.insert(data.indices.end(), {top, bottom, bottom + 1, top, bottom + 1, top + 1});
            }
        }

        return data;
    }

    [[nodiscard]] graphics3d::Mesh3D makeSphere(float radius, bool withCoordinates = false) {
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), getSphereData(radius, withCoordinates));
    }

    // The color in linear light of a ball of 1 meter at a point of its surface, which differs at every point.
    [[nodiscard]] static math::Color getBallColor(math::Vec3 point) {
        return {point.x * 0.4F + 0.5F, point.y * 0.4F + 0.5F, point.z * 0.4F + 0.5F, 1.0F};
    }

    // The direction from the middle of a model toward the eye of a view of its impostor, whose views lie in a square grid over the octahedron.
    [[nodiscard]] static math::Vec3 getViewDirection(int column, int row, int views) {
        const float across = static_cast<float>(column) / static_cast<float>(views - 1) * 2.0F - 1.0F;
        const float down = static_cast<float>(row) / static_cast<float>(views - 1) * 2.0F - 1.0F;
        const float height = 1.0F - std::abs(across) - std::abs(down);
        if (height >= 0.0F) {
            return math::Vec3{across, height, down}.getNormalized();
        }

        return math::Vec3{std::copysign(1.0F - std::abs(down), across), height, std::copysign(1.0F - std::abs(across), down)}.getNormalized();
    }

    // Expects that an impostor of the ball looks like the ball from three sides, lit by a sun and cut by a wall.
    void expectSameLook(const graphics3d::RenderWorld3D::InstanceOptions& model, const graphics3d::RenderWorld3D::InstanceOptions& impostor) {
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-0.3F, 0.3F, -1.0F}.getNormalized()}));
        addAt(makeTriangle(), 0.5F, {1.0F, 0.0F, 0.0F, 1.0F});
        for (const math::Vec3 side : {math::Vec3{0.0F, 0.0F, 1.0F}, math::Vec3{1.0F, 0.6F, 0.8F}, math::Vec3{-0.3F, -1.0F, 0.2F}}) {
            camera.position = side.getNormalized() * 4.0F;
            camera.lookAt({});
            const graphics3d::MeshInstance3D shown = world->add(model);
            const graphics::Image expected = readScene();
            world->remove(shown);
            const graphics3d::MeshInstance3D copy = world->add(impostor);
            const graphics::Image actual = readScene();
            world->remove(copy);

            int different = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    const math::Color first = expected.getPixel(x, y).getLinear();
                    const math::Color second = actual.getPixel(x, y).getLinear();
                    different += std::max({std::abs(first.r - second.r), std::abs(first.g - second.g), std::abs(first.b - second.b)}) > 0.1F ? 1 : 0;
                }
            }

            // The ball covers about 650 pixels, whose edge alone may differ.
            EXPECT_LT(different, 130) << "from " << side.x << ", " << side.y << ", " << side.z;
        }
    }

    // The model of a file that holds the impostor of the ball, with the colors, the normals and the depths of every view.
    [[nodiscard]] static graphics3d::ModelData3D getBallImpostor() {
        constexpr int kViews = 12;
        constexpr int kViewSize = 48;
        constexpr float kRadius = static_cast<float>(kViewSize) / static_cast<float>(kViewSize - 2);
        graphics::Image colors(kViews * kViewSize, kViews * kViewSize);
        graphics::Image normals(kViews * kViewSize, kViews * kViewSize);
        for (int y = 0; y < colors.getHeight(); ++y) {
            for (int x = 0; x < colors.getWidth(); ++x) {
                const math::Vec3 toward = getViewDirection(x / kViewSize, y / kViewSize, kViews);
                const math::Vec3 level{toward.z, 0.0F, -toward.x};
                const math::Vec3 right = level.getLength() > 1.0e-4F ? level.getNormalized() : math::Vec3::right();
                const math::Vec3 up = math::Vec3::cross(toward, right);
                const float across = ((static_cast<float>(x % kViewSize) + 0.5F) / static_cast<float>(kViewSize) * 2.0F - 1.0F) * kRadius;
                const float above = (1.0F - (static_cast<float>(y % kViewSize) + 0.5F) / static_cast<float>(kViewSize) * 2.0F) * kRadius;
                const float distance = std::hypot(across, above);
                const float height = std::sqrt(std::max(1.0F - distance * distance, 0.0F));
                const math::Vec3 point = (right * across + up * above) / std::max(distance, 1.0F) + toward * height;
                const math::Color color = math::Color::fromLinear(getBallColor(point));
                colors.setPixel(x, y, {color.r, color.g, color.b, distance < 1.0F ? 1.0F : 0.0F});
                normals.setPixel(x, y, {point.x * 0.5F + 0.5F, point.y * 0.5F + 0.5F, point.z * 0.5F + 0.5F, height / kRadius * 0.5F + 0.5F});
            }
        }

        graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = true, .colorSpace = graphics::Texture::ColorSpace::Srgb};
        graphics3d::ModelData3D model;
        model.textures.push_back({.image = graphics::TextureImage::prepare(std::move(colors), options), .options = options});
        options.colorSpace = graphics::Texture::ColorSpace::Linear;
        model.textures.push_back({.image = graphics::TextureImage::prepare(std::move(normals), options), .options = options});
        model.materials.push_back({.options = {.metallic = 0.0F, .roughness = 1.0F, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .doubleSided = true}, .baseColorTexture = 0, .impostor = graphics3d::ModelData3D::Impostor{.views = kViews, .radius = kRadius, .normalDepthTexture = 1}});

        graphics3d::ModelData3D::Mesh& mesh = model.meshes.emplace_back();
        mesh.data.positions = {{-1.0F, -1.0F, -1.0F}, {1.0F, -1.0F, 1.0F}, {1.0F, 1.0F, 1.0F}, {-1.0F, 1.0F, -1.0F}};
        mesh.data.normals.assign(4, {0.0F, 0.0F, 1.0F});
        mesh.data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        mesh.data.indices = {0, 1, 2, 0, 2, 3};
        mesh.data.submeshes = {{.indexCount = 6}};
        mesh.materials = {0};
        return model;
    }

    // A cube of the size without normals, which a lit material draws with the normal of each face.
    [[nodiscard]] graphics3d::Mesh3D makeCube(float size) {
        const float half = size * 0.5F;
        graphics3d::MeshData3D data;
        data.positions = {{-half, -half, -half}, {half, -half, -half}, {half, half, -half}, {-half, half, -half}, {-half, -half, half}, {half, -half, half}, {half, half, half}, {-half, half, half}};
        data.indices = {4, 5, 6, 4, 6, 7, 1, 0, 3, 1, 3, 2, 5, 1, 2, 5, 2, 6, 0, 4, 7, 0, 7, 3, 7, 6, 2, 7, 2, 3, 0, 1, 5, 0, 5, 4};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    }

    void addLit(const graphics3d::Mesh3D& mesh, const math::Mat4& transform) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .transform = transform}));
    }

    // The light of a pixel of the target, back in linear light.
    [[nodiscard]] static float readLight(const graphics::Image& image, int x, int y) {
        return image.getPixel(x, y).getLinear().g;
    }

    void addAt(const graphics3d::Mesh3D& mesh, float z, math::Color color, graphics3d::Material3D::AlphaMode mode = graphics3d::Material3D::AlphaMode::Opaque) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color, .alphaMode = mode});
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .transform = math::Mat4::compose({0.0F, 0.0F, z}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    // Adds a splat of one color from every side to the data, a ball of a gaussian whose standard deviation is `scale`.
    static void addSplat(graphics3d::SplatData3D& data, math::Vec3 position, float scale, math::Vec3 color, float opacity) {
        // The value of the spherical harmonic of degree 0, which is the same in every direction.
        constexpr float kFirstHarmonic = 0.2820948F;
        data.positions.push_back(position);
        data.rotations.push_back(math::Quat::identity());
        data.scales.push_back({scale, scale, scale});
        data.opacities.push_back(opacity);
        data.harmonics.push_back((color - math::Vec3{0.5F, 0.5F, 0.5F}) / kFirstHarmonic);
    }

    void addCloud(const graphics3d::SplatData3D& data) {
        const graphics3d::Splats3D cloud = graphics3d::Splats3D::create(fixture->engine().getGraphics(), data);
        world->setSplats(world->add({.mesh = cloud.getMesh(), .materials = {cloud.getMaterial()}}), cloud);
    }

    // Whether the device draws, filters and makes the mip levels of the images of half floats that hold the environments and the reflection probes.
    [[nodiscard]] bool bakesEnvironments() const {
        const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
        return halves.render && halves.filter && halves.mipmaps;
    }

    static constexpr std::string_view kNoEnvironments = "The device draws, filters or makes the mip levels of no images of half floats, so it bakes no environments and no reflection probes.";

    // Whether the device marches through the clouds with a body of the atmosphere, which it also bakes.
    [[nodiscard]] bool marchesClouds() const {
        return bakesEnvironments() && fixture->engine().getService<haylen::graphics3d::Renderer3D>().getTier() == graphics3d::Tier3D::Modern;
    }

    static constexpr std::string_view kNoCloudVolumes = "The device marches through no clouds, which only the modern tier does on a device that bakes environments.";

    // Whether the device samples the images of floats and of half floats that hold the splats of a cloud.
    [[nodiscard]] bool holdsSplats() const {
        const Device::Capabilities& capabilities = fixture->engine().getGraphics().getGpu().getCapabilities();
        return capabilities.getFormat(Device::PixelFormat::Rgba32Float).sample && capabilities.getFormat(Device::PixelFormat::Rgba16Float).sample && capabilities.getFormat(Device::PixelFormat::R32Float).sample;
    }

    // Whether the views gather a volumetric fog in a grid, which takes compute and storage buffers.
    [[nodiscard]] bool gathersFog() const {
        const std::vector<graphics3d::Capabilities3D::Feature> features = fixture->engine().getService<haylen::graphics3d::Renderer3D>().getCapabilities().features;
        const auto found = std::ranges::find(features, graphics3d::Degradation3D::Kind::VolumetricFog, &graphics3d::Capabilities3D::Feature::kind);
        return found != features.end() && found->support.state == graphics3d::ViewEffect3D::Support::State::Supported;
    }

    static constexpr std::string_view kNoFogGrid = "The device runs no compute programs, which fill the grid of a volumetric fog.";
    static constexpr std::string_view kNoSplats = "The device samples no images of floats or of half floats, which hold the splats of a cloud.";

    // Gives the grids of the volumetric fog cells of as many pixels along each side, whatever the quality that the device starts with, since a mobile GPU starts with larger cells.
    void takeFogCells(int side) {
        graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
        graphics3d::Quality3D quality = renderer.getQuality();
        quality.fog = {.resolution = 1.0F / static_cast<float>(side), .slices = 64};
        renderer.setQuality(quality);
    }

    // Narrows the camera to the middle of a view of as many rows, so the cells of the grid of a volumetric fog span the angles that they span in that view.
    void showMiddleOfRows(int rows) {
        camera.fieldOfView = 2.0F * std::atan(std::tan(camera.fieldOfView * 0.5F) * static_cast<float>(kSize) / static_cast<float>(rows));
    }

    // Replaces the scene with one that draws the world through the camera into the target, with the 2D of `overlay` after it, in every frame, or in the frames of a count and in none after them, so the frames that wait for a read add no work to the GPU.
    std::shared_ptr<test::DrawingScene> drawScene(std::function<void(graphics2d::Renderer2D&)> overlay, std::optional<int> frames) {
        // clang-format off
        auto scene = std::make_shared<test::DrawingScene>([this, overlay = std::move(overlay)](core::Engine& engine) {
            if (orbit) {
                orbit->update(camera, {}, getFrameTime(orbitFrames++));
            }

            engine.getFrameComposer().beginCapture(target);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            if (overlay) {
                overlay(engine.getService<haylen::graphics2d::Renderer2D>());
            }

            engine.getFrameComposer().endCapture();
        }, frames);
        // clang-format on
        fixture->engine().getService<core::SceneManager>().replace(scene);
        return scene;
    }

    // Plays frames until the scene drew its count of frames and the engine completed the last of them, since a device that compiles pipelines in the background shows a view only once they compiled.
    void finishScene(const test::DrawingScene& scene) {
        EXPECT_TRUE(fixture->frameUntil([this, &scene] { return scene.hasDrawnItsFrames(fixture->engine()); }, test::EngineFixture::kCompileTimeout)) << "The scene never drew its frames.";
    }

    // Replaces the scene with one that runs the drawing in the frames of a count, and plays them until the engine completed the last of them.
    void playScene(std::function<void(core::Engine&)> drawing, int frames) {
        const auto scene = std::make_shared<test::DrawingScene>(std::move(drawing), frames);
        fixture->engine().getService<core::SceneManager>().replace(scene);
        finishScene(*scene);
    }

    // Draws the world in `kSettleFrames` frames while `put` moves something a tenth of a meter in each, about one pixel and a half, from the left toward the right, and answers the place of the last frame, which the target keeps. A frame that the engine did not complete draws again from the same place, as the scene counts it.
    float slide(const std::function<void(float)>& put) {
        float place = -2.0F;
        bool drew = false;
        // clang-format off
        playScene([this, &put, &place, &drew](core::Engine& engine) {
            const bool repeats = drew && !engine.isFrameComplete();
            place += repeats ? 0.0F : 0.1F;
            drew = true;
            put(place);
            engine.getFrameComposer().beginCapture(target);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            engine.getFrameComposer().endCapture();
        }, kSettleFrames);
        // clang-format on
        return place;
    }

    // Plays frames of a scene that draws in every frame until the engine completes one, since a device that compiles pipelines in the background shows a view only once they compiled, and until a view that already shows takes the effects and the antialiasing that its camera names now, which it does once their programs are prepared.
    void waitForView() {
        const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
        fixture->frames(1);
        EXPECT_TRUE(fixture->frameUntil([this, &renderer] { return fixture->engine().isFrameComplete() && !renderer.isCapturing(); }, test::EngineFixture::kCompileTimeout)) << "The view never drew.";
    }

    // The scene through the camera, captured in tiles of a size while the scene goes on drawing. Each tile draws until its effects hold still, at most `kMaxTileFrames` frames, and a capture that adapts its exposure draws the whole view before them.
    [[nodiscard]] graphics3d::Renderer3D::Capture captureScene(int width, int height, int tileSize) {
        std::optional<graphics3d::Renderer3D::Capture> captured;
        std::string failure;
        const core::LifetimeSource owner;
        // clang-format off
        fixture->engine().getService<haylen::graphics3d::Renderer3D>().capture(world, camera, {.width = width, .height = height, .tileSize = tileSize}, [&captured, &failure](core::Result<graphics3d::Renderer3D::Capture> drawn) {
            if (drawn.isOk()) {
                captured = std::move(drawn).getValue();
            } else {
                failure = drawn.getFailure().message;
            }
        }, owner.getLifetime());
        // clang-format on
        const int tiles = ((width + tileSize - 1) / tileSize) * ((height + tileSize - 1) / tileSize);
        const int most = (tiles + 1) * graphics3d::Renderer3D::kMaxTileFrames;
        EXPECT_TRUE(fixture->frameWithin(most, [&captured, &failure] { return captured.has_value() || !failure.empty(); })) << "The capture never finished within " << most << " frames.";
        EXPECT_TRUE(captured.has_value()) << failure;
        return captured.value_or(graphics3d::Renderer3D::Capture{.image = graphics::Image(width, height)});
    }

    // How many pixels of two images of one size differ in a channel by more than the tolerance.
    [[nodiscard]] static int countDiffering(const graphics::Image& first, const graphics::Image& second) {
        int differing = 0;
        for (int y = 0; y < first.getHeight(); ++y) {
            for (int x = 0; x < first.getWidth(); ++x) {
                const math::Color one = first.getPixel(x, y);
                const math::Color other = second.getPixel(x, y);
                const float difference = std::max({std::abs(one.r - other.r), std::abs(one.g - other.g), std::abs(one.b - other.b)});
                differing += difference > kTolerance ? 1 : 0;
            }
        }
        return differing;
    }

    // Draws the world for the frames, two unless the test lets the history of effects gather, with the 2D of `overlay` after it, and reads the target back as the last of them drew it.
    [[nodiscard]] graphics::Image readScene(std::function<void(graphics2d::Renderer2D&)> overlay = {}, int frames = 2) {
        finishScene(*drawScene(std::move(overlay), frames));
        return readTarget(target);
    }

    // Draws the world in one frame and returns what the renderer counted in it.
    [[nodiscard]] graphics3d::Renderer3D::Stats readStats() {
        finishScene(*drawScene({}, 1));
        return fixture->engine().getService<haylen::graphics3d::Renderer3D>().getStats();
    }

    // Reads the pixels of the render target back, after the frames that drew it.
    [[nodiscard]] graphics::Image readTarget(const graphics::RenderTarget& read) {
        return test::ViewCapture3D::read(*fixture, read);
    }

    // The light of the small bright spots that a view under temporal antialiasing shows in the last of a row of frames, squared so that spots smeared over their neighbors count for less. The view of each frame takes the camera that `place` gives it for the frames that are left, and keeps its last image after them. The row starts a history of its own once the programs of the view are ready, and each of its frames has its own offset of the jitter, so every run measures the same frame.
    [[nodiscard]] float measureSparks(const std::function<graphics3d::Camera3D(float)>& place) {
        if (numbered == nullptr) {
            numbered = std::make_shared<NumberedAntialiasing>(fixture->engine().getGraphics());
            methods.push_back(fixture->engine().getService<graphics3d::Renderer3D>().addAntialiasing("numbered", numbered));
        }

        camera.antialiasing = "numbered";
        // clang-format off
        const auto draw = [this, &place](core::Engine& engine, int left) {
            numbered->number = static_cast<std::uint64_t>(std::max(kSettleFrames - 1 - left, 0));
            engine.getFrameComposer().beginCapture(target);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, place(static_cast<float>(left)));
            engine.getFrameComposer().endCapture();
        };

        // The first frame of a history and the ones after it draw with every program of the view.
        playScene([&draw](core::Engine& engine) { draw(engine, kSettleFrames); }, 2);
        camera.cut();

        // A frame that the engine did not complete draws again from the same place, as the scene counts it.
        playScene([&draw, left = kSettleFrames](core::Engine& engine) mutable {
            const bool repeats = left < kSettleFrames && !engine.isFrameComplete();
            left -= repeats ? 0 : 1;
            draw(engine, left);
        }, kSettleFrames);
        // clang-format on

        const graphics::Image image = readTarget(target);
        float light = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float spark = readLight(image, x, y);
                light += spark * spark;
            }
        }
        return light;
    }

    // A volume texture of a color table of 17 steps that inverts every color, as the asset `colorLut` makes it.
    [[nodiscard]] graphics::Texture makeInvertingTable() {
        constexpr int kSteps = 17;
        const graphics::ColorLut identity = graphics::ColorLut::identity(kSteps);
        std::string text = std::format("LUT_3D_SIZE {}\n", kSteps);
        for (const math::Vec3 color : identity.getColors()) {
            text += std::format("{} {} {}\n", 1.0F - color.x, 1.0F - color.y, 1.0F - color.z);
        }

        const std::vector<std::uint8_t> bytes(text.begin(), text.end());
        const std::vector<std::byte> texels = graphics::ColorLut::parseCube(bytes, "invert.cube").toHalfTexels();
        const std::array<std::span<const std::byte>, 1> levels{std::span<const std::byte>(texels)};
        const graphics::Device::TextureData data{.type = Device::TextureType::Volume, .width = kSteps, .height = kSteps, .depth = kSteps, .format = Device::PixelFormat::Rgba16Float, .levels = levels};
        return fixture->engine().getGraphics().createTexture(data, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    }

    static void expectColor(const graphics::Image& image, int x, int y, math::Color expected) {
        const math::Color actual = image.getPixel(x, y);
        EXPECT_NEAR(actual.r, expected.r, kTolerance) << "at " << x << ", " << y;
        EXPECT_NEAR(actual.g, expected.g, kTolerance) << "at " << x << ", " << y;
        EXPECT_NEAR(actual.b, expected.b, kTolerance) << "at " << x << ", " << y;
    }

    // The frames that a view draws before a test reads the effects whose history gathers samples over the frames.
    static constexpr int kSettleFrames = 24;

    // The least share of the light of still spots that they keep while the view moves.
    // It lies halfway in the ratio between 0.395, the least that these tests keep at any offset of the jitter, and 0.065, the most that a history that stays in its pixel leaves.
    static constexpr float kSharpShare = 0.16F;

    static void expectSharp(float moving, float still) {
        std::cout << "The moving view keeps " << moving / still << " of the light of the still one.\n";
        EXPECT_GT(moving, still * kSharpShare);
    }

    // Offers the ambient occlusion by each of its methods under the names `hemisphere` and `horizons`.
    void addMethods() {
        graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
        graphics::Device& graphics = fixture->engine().getGraphics();
        methods.push_back(renderer.addEffect("hemisphere", std::make_shared<graphics3d::AmbientOcclusion3D>(graphics, graphics3d::AmbientOcclusion3D::Options{.method = graphics3d::AmbientOcclusion3D::Method::Hemisphere})));
        methods.push_back(renderer.addEffect("horizons", std::make_shared<graphics3d::AmbientOcclusion3D>(graphics, graphics3d::AmbientOcclusion3D::Options{.method = graphics3d::AmbientOcclusion3D::Method::Horizons})));
    }

    // The side of the images of the shadow filters, and the difference in 255ths that a channel of their references may take in at most one pixel of a hundred.
    static constexpr int kFilterSide = 128;
    static constexpr test::ImageComparison::Tolerance kFilterTolerance{.channel = 6, .allowedPixels = kFilterSide * kFilterSide / 100};

    // A floor of 40 meters under a cube that floats a meter over it, seen from above and the side.
    void addFilterScene() {
        graphics3d::MeshData3D floorData;
        floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
        addLit(makeCube(1.0F), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
        camera.position = {0.0F, 6.0F, 6.0F};
        camera.lookAt({0.0F, 0.0F, 0.0F});
    }

    // The pixels that take between a tenth and nine tenths of the light they take without shadows, which a softer edge of the shadow widens.
    [[nodiscard]] static int countPenumbra(const graphics::Image& image, const graphics::Image& plain) {
        int count = 0;
        for (int y = 0; y < image.getHeight(); ++y) {
            for (int x = 0; x < image.getWidth(); ++x) {
                const float full = readLight(plain, x, y);
                const float light = readLight(image, x, y);
                count += full > 0.01F && light > full * 0.1F && light < full * 0.9F ? 1 : 0;
            }
        }

        return count;
    }

    // The side of the images of the shadows under a grazing sun, whose pixels cover much less of the ground than the texels of the farthest cascade, so the place of an edge tells of the shadow and not of the pixels, and the height of the wall that casts them.
    static constexpr int kGrazingSide = 2048;
    static constexpr float kWallHeight = 10.0F;

    // The places of the edge across the wall, by the distance along the light from the foot of the wall to where the ground takes half of its light.
    [[nodiscard]] static std::vector<math::Vec2> findShadowEdge(const graphics::Image& image, const graphics3d::Camera3D& camera, math::Vec3 along, math::Vec3 across, float wallTurn, float length) {
        const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kGrazingSide), static_cast<float>(kGrazingSide)};
        // clang-format off
        const auto lightAt = [&](math::Vec3 point) {
            const math::Vec3 pixel = camera.project(point, destination);
            return image.getPixel(static_cast<int>(pixel.x), static_cast<int>(pixel.y)).getLinear().g;
        };
        // clang-format on
        std::vector<math::Vec2> edge;
        for (int step = -12; step <= 12; ++step) {
            const float side = static_cast<float>(step) * 0.5F;
            const math::Vec3 base = across * side - along * (side * std::tan(wallTurn));
            const float lit = lightAt(base + along * (length + 15.0F));
            float found = length + 15.0F;
            for (float distance = length - 12.0F; distance < length + 15.0F; distance += 0.05F) {
                if (lightAt(base + along * distance) > lit * 0.5F) {
                    found = distance;
                    break;
                }
            }

            edge.push_back({side, found});
        }

        return edge;
    }

    // The side of the images of the edge of a shadow, about as many pixels as the cascade that fits the floor under the view has texels, and the steps of a pixel of the walk across the edge.
    static constexpr int kEdgeSide = 1024;
    static constexpr int kEdgeSteps = 4;

    // The light of the floor at a point, in the image that the camera drew.
    [[nodiscard]] float readFloor(const graphics::Image& image, math::Vec3 point) const {
        const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(image.getWidth()), static_cast<float>(image.getHeight())};
        const math::Vec3 pixel = camera.project(point, destination);
        return readLight(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y));
    }

    // The width in pixels of the side edge of the shadow of the wall at a distance from it along the floor, where the floor takes between a tenth and nine tenths of the light that it takes past the edge, seen from a meter above.
    [[nodiscard]] float measureShadowEdge(float distance) {
        camera.position = {distance, 1.0F, 2.01F};
        camera.lookAt({distance, 0.0F, 2.0F});
        const graphics::Image image = readScene();
        const float full = readFloor(image, {distance, 0.0F, 2.3F});
        EXPECT_GT(full, 0.05F) << "The floor past the edge at " << distance << " meters takes no light.";
        EXPECT_LT(readFloor(image, {distance, 0.0F, 1.7F}), full * 0.1F) << "The floor in the shadow at " << distance << " meters takes light.";

        const float pixel = 2.0F * std::tan(camera.fieldOfView * 0.5F) / static_cast<float>(kEdgeSide);
        const float step = pixel / static_cast<float>(kEdgeSteps);
        int count = 0;
        for (float z = 1.8F; z < 2.2F; z += step) {
            const float light = readFloor(image, {distance, 0.0F, z});
            count += light > full * 0.1F && light < full * 0.9F ? 1 : 0;
        }

        return static_cast<float>(count) / static_cast<float>(kEdgeSteps);
    }

    // A floor of 60 meters under a thin wall 6 meters tall and 4 meters long.
    void addEdgeScene() {
        target = fixture->engine().getGraphics().createRenderTarget(kEdgeSide, kEdgeSide);
        graphics3d::MeshData3D floorData;
        floorData.positions = {{-30.0F, 0.0F, 30.0F}, {30.0F, 0.0F, 30.0F}, {30.0F, 0.0F, -30.0F}, {-30.0F, 0.0F, -30.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
        addLit(makeCube(1.0F), math::Mat4::compose({0.0F, 3.0F, 0.0F}, math::Quat::identity(), {0.1F, 6.0F, 4.0F}));
    }

    // The shadow of a slanted bar at 201 steps along it: how far its edge lies from the line of the bar in pixels, and the least light of the floor across it, as a share of the light that the floor takes beside the shadow.
    struct BarShadow {
        std::vector<float> edges{};
        std::vector<float> lights{};
    };

    // Hangs a bar of a thickness aslant over the floor past the shadow of the wall, 0.3 meters high under a sun at 45 degrees, and reads its shadow from a meter above. The edge is where the floor loses half of the most light that the bar takes from it there.
    [[nodiscard]] BarShadow readBarShadow(float thickness) {
        const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), 0.35F);
        const math::Vec3 middle{8.0F, 0.0F, 0.0F};
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
        const graphics3d::MeshInstance3D bar = world->add({.mesh = makeCube(1.0F), .materials = {material}, .transform = math::Mat4::compose(middle + math::Vec3{-0.3F, 0.3F, 0.0F}, turn, {thickness, thickness, 0.8F})});
        camera.position = middle + math::Vec3{0.0F, 1.0F, 0.01F};
        camera.lookAt(middle);
        const graphics::Image image = readScene();
        world->remove(bar);

        const float full = readFloor(image, middle + math::Vec3{0.45F, 0.0F, 0.0F});
        const float pixel = 2.0F * std::tan(camera.fieldOfView * 0.5F) / static_cast<float>(kEdgeSide);
        BarShadow shadow;
        for (int step = -100; step <= 100; ++step) {
            const math::Vec3 along = middle + turn.rotate({0.0F, 0.0F, static_cast<float>(step) * 0.003F});
            std::vector<float> lights;
            for (float side = 0.3F; side >= -0.1F; side -= pixel) {
                lights.push_back(readFloor(image, along + math::Vec3{side, 0.0F, 0.0F}) / full);
            }

            const float least = *std::ranges::min_element(lights);
            const auto edge = std::ranges::find_if(lights, [&](float light) { return light < (1.0F + least) * 0.5F; });
            shadow.edges.push_back(static_cast<float>(edge - lights.begin()));
            shadow.lights.push_back(least);
        }

        return shadow;
    }

    // A bar 0.78 meters wide and 2.2 meters tall, upright in the middle of the view, of five rows of vertices whose weights move from joint 0 at its foot to the joint of its top, with a morph target that pushes its upper rows to the right and leaves its foot alone.
    [[nodiscard]] static graphics3d::MeshData3D makeBar(std::uint16_t top) {
        graphics3d::MeshData3D data;
        graphics3d::MeshData3D::MorphTarget push{.name = "push"};
        for (int row = 0; row < 5; ++row) {
            const float share = static_cast<float>(row) / 4.0F;
            const float y = -1.13F + static_cast<float>(row) * 0.55F;
            for (const float x : {-0.37F, 0.41F}) {
                data.positions.push_back({x, y, 0.0F});
                data.joints.push_back({0, top, 0, 0});
                data.weights.push_back({1.0F - share, share, 0.0F, 0.0F});
                push.positions.push_back({share * share * 0.3F, 0.0F, 0.0F});
            }
        }

        for (std::uint32_t row = 0; row < 4; ++row) {
            const std::uint32_t first = row * 2;
            data.indices.insert(data.indices.end(), {first, first + 1, first + 3, first, first + 3, first + 2});
        }

        data.morphTargets.push_back(std::move(push));
        return data;
    }

    [[nodiscard]] static graphics3d::Material3D makeWhite() {
        return graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    }

    // Draws a world of the one mesh alone, which the function may pose on its instance, and reads it back.
    [[nodiscard]] graphics::Image readMesh(const graphics3d::Mesh3D& mesh, const std::function<void(graphics3d::MeshInstance3D)>& pose = {}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::MeshInstance3D instance = world->add({.mesh = mesh, .materials = {makeWhite()}});
        if (pose) {
            pose(instance);
        }

        return readScene();
    }

    static void expectSameImage(const graphics::Image& actual, const graphics::Image& expected) {
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                expectColor(actual, x, y, expected.getPixel(x, y));
            }
        }
    }

    // The pixels whose green differs by more than half, which tells that a pose moved a shape.
    [[nodiscard]] static int countDifferences(const graphics::Image& first, const graphics::Image& second) {
        int count = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                if (std::abs(first.getPixel(x, y).g - second.getPixel(x, y).g) > 0.5F) {
                    ++count;
                }
            }
        }

        return count;
    }

    // The time of a frame that a display shows, which the orbit control of a test moves the camera by and which varies a little from frame to frame as it does on every device, through steps of the golden ratio that never repeat.
    [[nodiscard]] static float getFrameTime(int frame) {
        const double spread = std::fmod(static_cast<double>(frame) * 0.6180339887498949, 1.0);
        return static_cast<float>((0.9 + 0.2 * spread) / 60.0);
    }

    // The frames after which a still view keeps its image: its effects gather every pattern of their noise, and then its antialiasing gathers the frames of its jitter, as the tiles of a capture wait for at most.
    static constexpr int kKeepFrames = graphics3d::Renderer3D::kMaxTileFrames + 2;

    // The count of the pixels whose color differs between two images of one size.
    [[nodiscard]] static int countChangedPixels(const graphics::Image& first, const graphics::Image& second) {
        const std::span<const std::uint8_t> before = first.getPixels();
        const std::span<const std::uint8_t> after = second.getPixels();
        int changed = 0;
        for (std::size_t pixel = 0; pixel + 4 <= before.size(); pixel += 4) {
            changed += std::equal(before.begin() + static_cast<std::ptrdiff_t>(pixel), before.begin() + static_cast<std::ptrdiff_t>(pixel + 4), after.begin() + static_cast<std::ptrdiff_t>(pixel)) ? 0 : 1;
        }

        return changed;
    }

    // Draws the world in every frame, with the 2D of `overlay` after it, and plays the frames that the view takes to keep its image from a cut of the camera in the first frame that the engine completed.
    void drawUntilKept(std::function<void(graphics2d::Renderer2D&)> overlay = {}) {
        drawScene(std::move(overlay), std::nullopt);
        waitForView();
        camera.cut();
        fixture->frames(kKeepFrames - 1);
    }

    // Draws the world from a cut of the camera in every frame until the view keeps its image, and expects a later frame to hold the same bytes in every pixel, since the view keeps its history only while it draws in every frame.
    void expectStillImage(const std::string& what) {
        drawUntilKept();
        const graphics::Image kept = readTarget(target);
        const graphics::Image next = readTarget(target);
        ASSERT_EQ(kept.getPixels().size(), next.getPixels().size()) << what;
        EXPECT_EQ(countChangedPixels(kept, next), 0) << what;
    }

    // A square sea of water of the engine, `side` meters wide and `cells` cells along each side, double sided, in the world of the test, and its material.
    graphics3d::Material3D addSea(int cells, float side, float transmission = 0.0F) {
        graphics3d::MeshData3D gridData;
        for (int row = 0; row <= cells; ++row) {
            for (int column = 0; column <= cells; ++column) {
                gridData.positions.push_back({static_cast<float>(column) * side / static_cast<float>(cells) - side / 2.0F, 0.0F, static_cast<float>(row) * side / static_cast<float>(cells) - side / 2.0F});
                gridData.normals.push_back({0.0F, 1.0F, 0.0F});
            }
        }

        const auto count = static_cast<std::uint32_t>(cells);
        for (std::uint32_t row = 0; row < count; ++row) {
            for (std::uint32_t column = 0; column < count; ++column) {
                const std::uint32_t corner = row * (count + 1) + column;
                const std::uint32_t below = corner + count + 1;
                gridData.indices.insert(gridData.indices.end(), {corner, below, corner + 1, corner + 1, below, below + 1});
            }
        }

        graphics3d::Material3D::Options options{.transmission = transmission, .doubleSided = true};
        options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("water");
        graphics3d::Material3D sea = graphics3d::Material3D::create(options);
        lastSea = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), gridData), .materials = {sea}});
        return sea;
    }

    // Adds the water that moves the surfaces of the material to the world of the test, whose waves stand at the first second.
    std::shared_ptr<graphics3d::Water3D> addWater(const graphics3d::Material3D& sea, math::GerstnerWaves3D waves = {}) {
        std::shared_ptr<graphics3d::Water3D> water = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = sea, .waves = std::move(waves), .time = 1.0});
        world->addPart(water);
        return water;
    }

    // A room of a white back wall, a red wall on the left and a green one on the right over a polished floor, with a cube under a spot light with shadows and contact shadows, which the camera sees from the front, as the test of the indirect light of the screen shows it.
    void addRoom() {
        const graphics3d::Mesh3D wall = makeWall(true);
        const graphics3d::Material3D white = graphics3d::Material3D::create({.baseColor = {0.85F, 0.85F, 0.82F, 1.0F}, .roughness = 0.9F});
        const graphics3d::Material3D floor = graphics3d::Material3D::create({.baseColor = {0.85F, 0.85F, 0.82F, 1.0F}, .roughness = 0.3F});
        const graphics3d::Material3D red = graphics3d::Material3D::create({.baseColor = {0.85F, 0.15F, 0.12F, 1.0F}, .roughness = 0.9F});
        const graphics3d::Material3D green = graphics3d::Material3D::create({.baseColor = {0.15F, 0.7F, 0.25F, 1.0F}, .roughness = 0.9F});
        const float quarter = math::Math::kPi / 2.0F;
        const math::Vec3 scale{0.2F, 0.2F, 0.2F};
        static_cast<void>(world->add({.mesh = wall, .materials = {floor}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -quarter), scale)}));
        static_cast<void>(world->add({.mesh = wall, .materials = {white}, .transform = math::Mat4::compose({0.0F, 2.0F, -2.0F}, math::Quat::identity(), scale)}));
        static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose({-2.0F, 2.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), quarter), scale)}));
        static_cast<void>(world->add({.mesh = wall, .materials = {green}, .transform = math::Mat4::compose({2.0F, 2.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), -quarter), scale)}));
        addLit(makeCube(0.8F), math::Mat4::compose({0.4F, 0.4F, -0.6F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F), {1.0F, 1.0F, 1.0F}));
        const math::Vec3 spot{0.0F, 3.6F, 0.6F};
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 120.0F, .position = spot, .direction = (math::Vec3{-0.7F, 0.0F, -0.4F} - spot).getNormalized(), .range = 8.0F, .innerConeAngle = 0.4F, .outerConeAngle = 0.7F, .castsShadows = true, .contactShadows = true}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.3F}));
        camera.position = {0.0F, 2.6F, 5.0F};
        camera.lookAt({0.0F, 1.0F, 0.0F});
        camera.samples = 1;
        camera.post.toneMapping = "agx";
    }

    std::shared_ptr<NumberedAntialiasing> numbered;
    std::vector<core::Connection> methods;
    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    graphics::RenderTarget target;
    graphics3d::Camera3D camera;
    graphics3d::Mesh3D triangle;
    std::shared_ptr<graphics3d::RenderWorld3D> world = std::make_shared<graphics3d::RenderWorld3D>();

    // The grid of the sea that a test added last.
    graphics3d::MeshInstance3D lastSea;

    // The orbit control that moves the camera in every frame that draws the scene, as an app moves its camera, when a test makes one, and the frames it moved the camera in.
    std::optional<graphics3d::OrbitControl3D> orbit;
    int orbitFrames = 0;
};

// The near triangle hides the far one whatever order they were added in, with the depth that each graphics API clears and compares.
TEST_P(GpuRenderer3DTest, HidesFarSurfacesBehindNearOnes) {
    triangle = makeTriangle();
    addAt(triangle, -2.0F, math::Color::fromHex(0xFF00FF00U));
    addAt(triangle, 0.0F, math::Color::fromHex(0xFFFF0000U));
    addAt(triangle, -1.0F, math::Color::fromHex(0xFF0000FFU));
    const graphics::Image image = readScene();

    expectColor(image, kSize / 2, kSize / 2, math::Color::fromHex(0xFFFF0000U));
    expectColor(image, 1, 1, math::Color::black());
}

// The fog of a world hides a surface by the share of its light that 4 meters of it take away, and the background by the share that the fog names, with its own light in place of what it hides, while a camera with a fog of its own sees through that one and a material without fog stays as it is.
TEST_P(GpuRenderer3DTest, HidesSurfacesAndTheBackgroundBehindTheFogOfAWorld) {
    const math::Color mist = math::Color::fromLinear({.r = 0.0F, .g = 0.6F, .b = 0.0F, .a = 1.0F});
    world->setFog(lighting3d::Fog3D::create({.color = mist, .density = 0.25F, .maxOpacity = 0.8F, .backgroundOpacity = 0.5F}));
    camera.clearColor = math::Color::fromLinear({.r = 0.5F, .g = 0.0F, .b = 0.0F, .a = 1.0F});
    const math::Color sky = readScene().getPixel(1, 1).getLinear();
    EXPECT_NEAR(sky.r, 0.5F * 0.6F, kLightTolerance);
    EXPECT_NEAR(sky.g, 0.6F * 0.4F, kLightTolerance);

    const graphics3d::Mesh3D wall = makeWall(false);
    addAt(wall, 0.0F, math::Color::fromLinear({.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}));
    const float hidden = (1.0F - std::exp(-1.0F)) * 0.8F;
    const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(seen.g, 0.6F * hidden, kLightTolerance);
    EXPECT_NEAR(seen.b, 1.0F - hidden, kLightTolerance);

    camera.fog = lighting3d::Fog3D::create({.falloff = lighting3d::Fog3D::Falloff::Linear, .color = mist, .startDistance = 2.0F, .endDistance = 10.0F});
    EXPECT_NEAR(readScene().getPixel(kSize / 2, kSize / 2).getLinear().b, 0.75F, kLightTolerance);

    static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white(), .fog = false})}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::white());
}

// A blended surface 2 meters from the eye in front of a wall at 4 meters takes the fog in front of itself alone, whatever its blend is, since the wall behind it holds its own. A pane that only lets the light through leaves the wall as the view shows it without the pane.
TEST_P(GpuRenderer3DTest, LaysTheFogOnceInFrontOfBlendedAndTransmissiveSurfaces) {
    using Material = graphics3d::Material3D;
    constexpr float kFog = 0.2F;
    constexpr float kSurface = 0.6F;
    constexpr float kWall = 0.5F;
    constexpr float kAlpha = 0.5F;
    const float near = std::exp(-0.5F);
    const float far = std::exp(-1.0F);
    const float behind = kWall * far + kFog * (1.0F - far);
    const float mist = kFog * (1.0F - near);
    // clang-format off
    const auto makeGray = [](float light, float alpha) {
        math::Color color = math::Color::fromLinear({.r = light, .g = light, .b = light, .a = 1.0F});
        color.a = alpha;
        return color;
    };
    // clang-format on
    const std::array<std::pair<Material::Blend, float>, 5> cases{{
        {Material::Blend::Normal, (kSurface * near + mist) * kAlpha + behind * (1.0F - kAlpha)},
        {Material::Blend::Premultiplied, kSurface * near + mist * kAlpha + behind * (1.0F - kAlpha)},
        {Material::Blend::Additive, behind + kSurface * near * kAlpha},
        {Material::Blend::Subtractive, std::max(behind - kSurface * near * kAlpha, 0.0F)},
        {Material::Blend::Multiply, behind * (kSurface * kAlpha * near + 1.0F - kAlpha * near)},
    }};

    const graphics3d::Mesh3D wall = makeWall(true);
    for (const auto& [blend, expected] : cases) {
        SCOPED_TRACE(core::EnumNames<Material::Blend>::name(blend));
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setFog(lighting3d::Fog3D::create({.color = makeGray(kFog, 1.0F), .density = 0.25F}));
        addAt(wall, 0.0F, makeGray(kWall, 1.0F));
        const Material blended = Material::create({.model = Material::Model::Unlit, .baseColor = makeGray(kSurface, kAlpha), .alphaMode = Material::AlphaMode::Blend, .blend = blend});
        static_cast<void>(world->add({.mesh = wall, .materials = {blended}, .transform = math::Mat4::compose({0.0F, 0.0F, 2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), expected, kLightTolerance);
    }

    world = std::make_shared<graphics3d::RenderWorld3D>();
    world->setFog(lighting3d::Fog3D::create({.color = makeGray(kFog, 1.0F), .density = 0.25F}));
    addAt(wall, 0.0F, makeGray(kWall, 1.0F));
    const Material pane = Material::create({.baseColor = math::Color::white(), .roughness = 0.0F, .transmission = 1.0F, .ior = 1.0F});
    static_cast<void>(world->add({.mesh = wall, .materials = {pane}, .transform = math::Mat4::compose({0.0F, 0.0F, 2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), behind, kLightTolerance);

    // A volume of values so dense that its front face shows alone takes the fog of that face.
    for (const bool fog : {true, false}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setFog(lighting3d::Fog3D::create({.color = makeGray(kFog, 1.0F), .density = 0.25F}));
        addAt(wall, 0.0F, makeGray(kWall, 1.0F));
        const std::shared_ptr<graphics3d::VolumeData3D> full = graphics3d::VolumeData3D::fromBytes({.width = 4, .height = 4, .depth = 32}, std::vector<std::uint8_t>(std::size_t{4 * 4 * 32}, 255));
        world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createVolume({.data = full, .size = math::Vec3{1.0F, 1.0F, 1.0F}, .transfer = {{.color = makeGray(kSurface, 1.0F)}}, .density = 1000.0F, .lit = false, .fog = fog, .transform = math::Mat4::compose({0.0F, 0.0F, 1.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), fog ? kSurface * near + mist : kSurface, kLightTolerance);
    }

    // An even thin volume from half a meter to three and a half meters before the eye takes the fog of the mean of its places, each weighted by what of it still shows, which lies more than a meter behind its front face, the place that shows the most.
    constexpr float kStart = 0.5F;
    constexpr float kDepth = 3.0F;
    constexpr float kThin = 0.3F;
    world = std::make_shared<graphics3d::RenderWorld3D>();
    world->setFog(lighting3d::Fog3D::create({.color = makeGray(kFog, 1.0F), .density = 0.25F}));
    addAt(wall, 0.0F, makeGray(kWall, 1.0F));
    const std::shared_ptr<graphics3d::VolumeData3D> even = graphics3d::VolumeData3D::fromBytes({.width = 4, .height = 4, .depth = 64}, std::vector<std::uint8_t>(std::size_t{4 * 4 * 64}, 255));
    world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createVolume({.data = even, .size = math::Vec3{1.0F, 1.0F, kDepth}, .transfer = {{.color = makeGray(kSurface, 1.0F)}}, .density = kThin, .lit = false, .transform = math::Mat4::compose({0.0F, 0.0F, 2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const float left = std::exp(-kThin * kDepth);
    const float mean = kStart + 1.0F / kThin - kDepth * left / (1.0F - left);
    const float fade = std::exp(-0.25F * mean);
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), (kSurface * fade + kFog * (1.0F - fade)) * (1.0F - left) + behind * left, kLightTolerance);
}

// A fog that thins out with the height keeps its place in the world while the origin of the world moves with the camera, and glows around the sun.
TEST_P(GpuRenderer3DTest, KeepsTheHeightOfTheFogWhileTheOriginMovesAndGlowsAroundTheSun) {
    constexpr float kAnisotropy = 0.7F;
    constexpr float kSun = 0.2F;
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::black(), .density = 0.2F, .height = 101.0F, .heightFalloff = 0.7F, .scattering = 1.0F, .anisotropy = kAnisotropy}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .intensity = kSun, .direction = {0.0F, 0.0F, 1.0F}}));
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {white}, .transform = math::Mat4::compose({0.0F, 100.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 100.0F, 4.0F};

    // One meter under its height, the fog is e to the 0.7 times as dense, and the sun shines straight into the camera from behind the wall.
    const float passes = std::exp(-0.2F * std::exp(0.7F) * 4.0F);
    const float glow = kSun * (1.0F + kAnisotropy) / (4.0F * math::Math::kPi * (1.0F - kAnisotropy) * (1.0F - kAnisotropy));
    const float expected = passes + glow * (1.0F - passes);
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), expected, kLightTolerance);

    const math::DVec3 origin{0.0, 90.0, 0.0};
    world->setOrigin(origin);
    camera.shiftOrigin(origin);
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), expected, kLightTolerance);
}

// A fog that gathers its light in a grid shows an even fog, a mist and a linear fog under a sun without shadows as the function of the ray does, in front of a wall and of the background, whether the grid ends in front of the wall or behind it.
TEST_P(GpuRenderer3DTest, GathersInItsGridTheFogThatItsFunctionGives) {
    using lighting3d::Fog3D;
    showMiddleOfRows(256);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .intensity = 0.2F, .direction = {0.0F, 0.0F, 1.0F}}));
    const graphics3d::Material3D blue = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {blue}, .transform = math::Mat4::compose({}, math::Quat::identity(), {0.025F, 0.025F, 1.0F})}));
    const math::Color mist = math::Color::fromLinear({.r = 0.3F, .g = 0.1F, .b = 0.0F, .a = 1.0F});
    const std::array<Fog3D::Options, 4> cases{{
        {.color = mist, .density = 0.2F},
        {.color = mist, .density = 0.2F, .height = 0.5F, .heightFalloff = 0.6F, .backgroundOpacity = 0.7F},
        {.falloff = Fog3D::Falloff::ExponentialSquared, .color = mist, .density = 0.2F, .maxOpacity = 0.8F},
        {.falloff = Fog3D::Falloff::Linear, .color = mist, .startDistance = 1.0F, .endDistance = 8.0F},
    }};
    for (Fog3D::Options options : cases) {
        options.scattering = 1.0F;
        world->setFog(Fog3D::create(options));
        const graphics::Image expected = readScene();
        for (const float reach : {3.0F, 12.0F}) {
            SCOPED_TRACE(std::format("A {} fog of a height falloff of {} up to {} meters", core::EnumNames<Fog3D::Falloff>::name(options.falloff), options.heightFalloff, reach));
            options.volumetric = true;
            options.volumetricDistance = reach;
            world->setFog(Fog3D::create(options));
            const graphics::Image gathered = readScene();
            for (const auto& [x, y] : std::to_array<std::pair<int, int>>({{kSize / 2, kSize / 2}, {2, 2}, {kSize - 3, kSize / 2}, {kSize / 2, kSize - 3}})) {
                const math::Color seen = gathered.getPixel(x, y).getLinear();
                const math::Color wanted = expected.getPixel(x, y).getLinear();
                EXPECT_NEAR(seen.r, wanted.r, kLightTolerance) << x << ' ' << y;
                EXPECT_NEAR(seen.g, wanted.g, kLightTolerance) << x << ' ' << y;
                EXPECT_NEAR(seen.b, wanted.b, kLightTolerance) << x << ' ' << y;
            }
        }
    }
}

// The air under a roof stays dark while the sun shines through the fog beside it, and a lamp lights the fog around it by its fog intensity alone.
TEST_P(GpuRenderer3DTest, ShowsShadowsAndLampsInAVolumetricFog) {
    if (!gathersFog()) {
        GTEST_SKIP() << kNoFogGrid;
    }

    constexpr int kLeft = kSize / 4;
    constexpr int kRight = kSize - kSize / 4;
    takeFogCells(8);
    addAt(makeWall(false), 0.0F, math::Color::black());
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::black(), .density = 0.1F, .scattering = 1.0F, .anisotropy = 0.0F, .volumetric = true, .volumetricDistance = 12.0F}));
    if (castsShadows()) {
        constexpr float kSun = 8.0F;
        const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
        const graphics3d::MeshInstance3D roof = world->add({.mesh = box, .materials = {graphics3d::Material3D::create({})}, .transform = math::Mat4::compose({-5.0F, 4.0F, 2.0F}, math::Quat::identity(), {10.0F, 0.2F, 20.0F})});
        const graphics3d::LightInstance3D sun = world->addLight({.type = lighting3d::Light3D::Type::Directional, .intensity = kSun, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true});
        const graphics::Image image = readScene();
        const float open = readLight(image, kRight, kSize / 2);
        EXPECT_NEAR(open, kSun / (4.0F * math::Math::kPi) * (1.0F - std::exp(-0.4F)), 0.04F);
        EXPECT_LT(readLight(image, kLeft, kSize / 2), open * 0.2F);
        world->remove(roof);
        world->removeLight(sun);
    }

    lighting3d::Light3D bulb{.type = lighting3d::Light3D::Type::Point, .intensity = 2.0F, .position = {1.0F, 0.0F, 1.0F}, .range = 10.0F};
    const graphics3d::LightInstance3D lamp = world->addLight(bulb);
    const graphics::Image lit = readScene();
    const float near = readLight(lit, kRight, kSize / 2);
    EXPECT_GT(near, 0.05F);
    EXPECT_GT(near, readLight(lit, kLeft, kSize / 2) * 2.0F);
    bulb.fogIntensity = 0.0F;
    world->setLight(lamp, bulb);
    EXPECT_NEAR(readLight(readScene(), kRight, kSize / 2), 0.0F, kTolerance);
}

// The beam of a spot light keeps its light in a volumetric fog where it is narrower than a cell, all along its way and wherever it lies between the cells, so it never breaks into steps as large as the cells.
TEST_P(GpuRenderer3DTest, KeepsTheLightOfABeamNarrowerThanACellOfTheFog) {
    if (!gathersFog()) {
        GTEST_SKIP() << kNoFogGrid;
    }

    constexpr float kDensity = 0.1F;
    constexpr float kIntensity = 1400.0F;
    constexpr float kOuterAngle = 0.06F;
    constexpr float kInnerAngle = 0.05F;
    constexpr float kMeters = 2.0F;
    constexpr float kCellPixels = 8.0F;
    takeFogCells(8);
    addAt(makeWall(false), 0.0F, math::Color::black());
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::black(), .density = kDensity, .scattering = 1.0F, .anisotropy = 0.0F, .volumetric = true, .volumetricDistance = 12.0F}));

    // The light of the whole cone, which fades with the square of its cosines, crosses each meter of the beam, and the fog scatters its share of it to every side.
    const float angles = 4.0F * (1.0F - std::cos(kInnerAngle)) + 2.0F * (1.0F - std::cos(kOuterAngle));
    const float beam = kIntensity * angles * math::Math::kPi / 3.0F;
    const float expected = beam * kDensity / (4.0F * math::Math::kPi) * std::exp(-kDensity * kMeters);
    const float pixel = 2.0F * std::tan(camera.fieldOfView * 0.5F) * kMeters / static_cast<float>(kSize);
    for (const float place : {0.0F, 0.25F, 0.5F, 0.75F}) {
        const math::Vec3 position{-1.5F, place * kCellPixels * pixel, camera.position.z - kMeters};
        const graphics3d::LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = kIntensity, .position = position, .direction = {1.0F, 0.0F, 0.0F}, .range = 10.0F, .innerConeAngle = kInnerAngle, .outerConeAngle = kOuterAngle});
        const graphics::Image image = readScene();
        for (int x = kSize / 4; x < kSize - kSize / 4; x += 4) {
            float light = 0.0F;
            for (int y = 0; y < kSize; ++y) {
                light += readLight(image, x, y) * pixel;
            }

            EXPECT_NEAR(light, expected, expected * 0.1F) << place << ' ' << x;
        }
        world->removeLight(lamp);
    }
}

// The share of its environment that a volumetric fog takes comes from the light probes around each place, green under a red sky, and from the sky outside their grid. The two shares add up to the whole light everywhere, so no line shows at the faces of the grid, and a grid that leaves out the first layer leaves the fog to the sky.
TEST_P(GpuRenderer3DTest, LightsAVolumetricFogByTheLightProbesAroundIt) {
    if (!gathersFog() || !bakesEnvironments()) {
        GTEST_SKIP() << (gathersFog() ? kNoEnvironments : kNoFogGrid);
    }

    constexpr float kDensity = 0.2F;
    addAt(makeWall(false), 0.0F, math::Color::black());
    world->setEnvironment(lighting3d::Environment3D::create({.color = math::Color::fromHex(0xFFFF0000U), .resolution = 16}));
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::white(), .environment = 1.0F, .density = kDensity, .volumetric = true, .volumetricDistance = 12.0F}));

    lighting3d::LightHarmonics3D green;
    green.colors[0] = {0.0F, std::sqrt(4.0F * math::Math::kPi), 0.0F};
    const lighting3d::LightProbes3D probes({.counts = {2, 2, 2}, .harmonics = std::vector<lighting3d::LightHarmonics3D>(8, green)});
    lighting3d::LightProbeGrid3D options{.position = {-10.0F, 0.0F, 0.0F}, .size = {20.0F, 20.0F, 20.0F}, .blendDistance = 1.0F, .probes = probes};
    const graphics3d::LightProbeGridInstance3D grid = world->addLightProbeGrid(options);
    const float hidden = 1.0F - std::exp(-kDensity * camera.position.z);
    const graphics::Image shared = readScene();
    float before = 1.0F;
    for (const int x : {2, kSize / 4, kSize / 2, kSize - kSize / 4, kSize - 3}) {
        const math::Color light = shared.getPixel(x, kSize / 2).getLinear();
        const float toward = (static_cast<float>(x) + 0.5F) / static_cast<float>(kSize) * 2.0F - 1.0F;
        const float across = std::tan(camera.fieldOfView * 0.5F) * toward;
        const float reached = 1.0F - std::exp(-kDensity * camera.position.z * std::sqrt(1.0F + across * across));
        EXPECT_NEAR(light.r + light.g, reached, kLightTolerance) << x;
        EXPECT_LE(light.g, before + kLightTolerance) << x;
        before = light.g;
    }
    EXPECT_NEAR(shared.getPixel(2, kSize / 2).getLinear().r, 0.0F, kLightTolerance);
    EXPECT_GT(shared.getPixel(kSize - 3, kSize / 2).getLinear().r, kLightTolerance * 2.0F);

    options.layers = 2;
    world->setLightProbeGrid(grid, options);
    const math::Color sky = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(sky.r, hidden, kLightTolerance);
    EXPECT_NEAR(sky.g, 0.0F, kLightTolerance);
}

// A volume of fog takes away the light of the wall behind it by the meters of the ray that lie in it, whole or in its fade, and gives its own light in place of it, whether a view gathers it in a grid or works it out for each ray, and one behind the wall shows nothing.
TEST_P(GpuRenderer3DTest, HidesWhatLiesBehindAVolumeOfFogByItsMeters) {
    using lighting3d::FogVolume3D;
    struct Case {
        FogVolume3D volume;
        float meters = 0.0F;
    };

    showMiddleOfRows(1080);
    addAt(makeWall(false), 0.0F, math::Color::white());
    const math::Quat quarter = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi * 0.25F);
    const std::array<Case, 5> cases{{
        {.volume = {.position = {0.0F, 0.0F, 2.0F}, .size = {3.0F, 3.0F, 2.0F}, .fadeDistance = 0.0F}, .meters = 2.0F},
        {.volume = {.position = {0.0F, 0.0F, 2.0F}, .size = {4.0F, 4.0F, 2.0F}, .fadeDistance = 0.5F}, .meters = 1.5F},
        {.volume = {.shape = FogVolume3D::Shape::Ellipsoid, .position = {0.0F, 0.0F, 2.0F}, .size = {4.0F, 2.0F, 3.0F}, .fadeDistance = 0.0F}, .meters = 3.0F},
        {.volume = {.position = {0.0F, 0.0F, 2.0F}, .rotation = quarter, .size = {2.0F, 3.0F, 2.0F}, .fadeDistance = 0.0F}, .meters = 2.0F * std::sqrt(2.0F)},
        {.volume = {.position = {0.0F, 0.0F, -3.0F}, .size = {3.0F, 3.0F, 2.0F}}, .meters = 0.0F},
    }};
    constexpr float kDensity = 0.4F;
    constexpr float kOwn = 0.3F;
    for (std::size_t index = 0; index < cases.size(); ++index) {
        // A volume that scatters fills the grid of a device that runs it, where no light shines in this world.
        for (const float scattering : {0.0F, 1.0F}) {
            FogVolume3D volume = cases[index].volume;
            volume.density = kDensity;
            volume.color = math::Color::fromLinear({.r = kOwn, .g = kOwn, .b = kOwn, .a = 1.0F});
            volume.scattering = scattering;
            const graphics3d::FogVolumeInstance3D added = world->addFogVolume(volume);
            const float passes = std::exp(-kDensity * cases[index].meters);
            EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), passes + kOwn * (1.0F - passes), kLightTolerance) << index << ' ' << scattering;
            world->removeFogVolume(added);
        }
    }
}

// Volumes that overlap add up their densities and share their light by them, in any order, and lie over the background of a view whose fog leaves it clear.
TEST_P(GpuRenderer3DTest, AddsUpVolumesOfFogInAnyOrder) {
    using lighting3d::FogVolume3D;
    const FogVolume3D dark{.position = {0.0F, 0.0F, 1.0F}, .size = {4.0F, 4.0F, 2.0F}, .density = 0.5F, .fadeDistance = 0.0F, .color = math::Color::black()};
    const FogVolume3D bright{.position = {0.0F, 0.0F, 1.0F}, .size = {4.0F, 4.0F, 2.0F}, .density = 0.25F, .fadeDistance = 0.0F, .color = math::Color::white()};
    FogVolume3D aside = bright;
    aside.shape = FogVolume3D::Shape::Ellipsoid;
    aside.position = {0.5F, 0.5F, 2.0F};
    aside.fadeDistance = 0.5F;
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::white(), .density = 0.5F, .backgroundOpacity = 0.0F}));
    camera.clearColor = math::Color::black();

    const graphics3d::FogVolumeInstance3D first = world->addFogVolume(dark);
    const graphics3d::FogVolumeInstance3D second = world->addFogVolume(bright);
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), (1.0F - std::exp(-0.75F * 2.0F)) / 3.0F, kLightTolerance);

    const graphics3d::FogVolumeInstance3D third = world->addFogVolume(aside);
    const graphics::Image one = readScene();
    world->setFogVolume(first, aside);
    world->setFogVolume(second, bright);
    world->setFogVolume(third, dark);
    const graphics::Image other = readScene();
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            ASSERT_NEAR(readLight(one, x, y), readLight(other, x, y), kTolerance) << x << ' ' << y;
        }
    }
}

// A volume of fog in the upper right part of an orthographic view covers the background there alone, since its rays run side by side, whether the fog fills a grid or not.
TEST_P(GpuRenderer3DTest, ShowsAVolumeOfFogAtItsPlaceInAnOrthographicView) {
    constexpr float kDensity = 0.5F;
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    camera.position = {0.0F, 0.0F, 4.0F};
    camera.lookAt({});
    camera.clearColor = math::Color::black();
    const float expected = 1.0F - std::exp(-kDensity * 2.0F);
    takeFogCells(16);

    // The fog of a grid blends between the middles of its cells of 16 pixels, a meter wide here, and the cells go on past the edges of the view. The volume covers the cells around the corner of the view, so the bright point blends only cells that it fills, and every dark point only cells that it leaves empty.
    for (const float scattering : {0.0F, 1.0F}) {
        SCOPED_TRACE(scattering);
        const graphics3d::FogVolumeInstance3D volume = world->addFogVolume({.position = {1.875F, 1.875F, 0.0F}, .size = {2.25F, 2.25F, 2.0F}, .density = kDensity, .fadeDistance = 0.0F, .color = math::Color::white(), .scattering = scattering});
        const graphics::Image image = readScene();
        EXPECT_NEAR(readLight(image, kSize * 7 / 8, kSize / 8 - 1), expected, kLightTolerance);
        EXPECT_NEAR(readLight(image, kSize / 4, kSize / 4), 0.0F, kTolerance);
        EXPECT_NEAR(readLight(image, kSize * 3 / 4, kSize * 3 / 4), 0.0F, kTolerance);
        EXPECT_NEAR(readLight(image, kSize / 2, kSize / 2), 0.0F, kTolerance);
        world->removeFogVolume(volume);
    }
}

// A volume that crosses the end of the grid of a view goes on behind it with the same light, so the end shows no line.
TEST_P(GpuRenderer3DTest, CarriesAVolumeOfFogPastTheEndOfTheGrid) {
    if (!gathersFog()) {
        GTEST_SKIP() << kNoFogGrid;
    }

    constexpr float kSun = 8.0F;
    constexpr float kDensity = 0.3F;
    addAt(makeWall(false), 0.0F, math::Color::black());
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .intensity = kSun, .direction = {0.0F, 0.0F, 1.0F}}));
    static_cast<void>(world->addFogVolume({.position = {0.0F, 0.0F, 1.0F}, .size = {8.0F, 8.0F, 4.0F}, .density = kDensity, .fadeDistance = 0.0F, .color = math::Color::black(), .scattering = 1.0F}));

    // The volume starts 1 meter in front of the camera and passes the wall, 4 meters away.
    const float expected = kSun / (4.0F * math::Math::kPi) * (1.0F - std::exp(-kDensity * 3.0F));
    for (const float reach : {1.5F, 2.5F, 3.9F, 12.0F}) {
        SCOPED_TRACE(reach);
        world->setFog(lighting3d::Fog3D::create({.color = math::Color::black(), .density = 0.0F, .scattering = 1.0F, .volumetric = true, .volumetricDistance = reach}));
        const graphics::Image image = readScene();
        EXPECT_NEAR(readLight(image, kSize / 2, kSize / 2), expected, kLightTolerance);
        for (int x = 1; x < kSize; ++x) {
            ASSERT_NEAR(readLight(image, x, kSize / 2), readLight(image, x - 1, kSize / 2), kLightTolerance) << x;
        }
    }
}

// A lamp lights the volume around it and leaves the clear air beside it dark, in a world without a fog of its own.
TEST_P(GpuRenderer3DTest, ShowsLampsInAVolumeOfFogAlone) {
    if (!gathersFog()) {
        GTEST_SKIP() << kNoFogGrid;
    }

    takeFogCells(8);
    addAt(makeWall(false), 0.0F, math::Color::black());
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 2.0F, .position = {0.0F, 0.0F, 1.0F}, .range = 10.0F}));
    static_cast<void>(world->addFogVolume({.position = {-1.5F, 0.0F, 1.0F}, .size = {2.0F, 3.0F, 2.0F}, .density = 0.3F, .fadeDistance = 0.0F, .color = math::Color::black(), .scattering = 1.0F, .tint = math::Color::fromLinear({.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F})}));
    const graphics::Image image = readScene();
    const math::Color smoke = image.getPixel(kSize / 4, kSize / 2).getLinear();
    EXPECT_GT(smoke.g, 0.03F);
    EXPECT_NEAR(smoke.r, 0.0F, kTolerance);
    EXPECT_NEAR(readLight(image, kSize - kSize / 4, kSize / 2), 0.0F, kTolerance);
}

// A still view of a lamp in a volumetric fog keeps its image to the bit without an antialiasing that jitters, and with one it neither darkens nor moves the light of the fog as the view changes its resolution or the fog the size of its grid. The lamp stands beside the view, where cells of both sizes show its glow alike.
TEST_P(GpuRenderer3DTest, KeepsAVolumetricFogStillAndFreeOfFlashes) {
    if (!gathersFog()) {
        GTEST_SKIP() << kNoFogGrid;
    }

    constexpr float kFlash = 0.04F;
    addAt(makeWall(false), 0.0F, math::Color::black());
    world->setFog(lighting3d::Fog3D::create({.density = 0.1F, .scattering = 1.0F, .volumetric = true, .volumetricDistance = 12.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 8.0F, .position = {3.0F, 0.5F, 1.0F}, .range = 10.0F}));
    camera.samples = 1;
    expectStillImage("A volumetric fog without an antialiasing that jitters kept changing.");

    camera.antialiasing = "temporal";
    drawUntilKept();
    const graphics::Image kept = readTarget(target);
    // clang-format off
    const auto expectKept = [&](const std::string& what) {
        const graphics::Image image = readTarget(target);
        float largest = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                largest = std::max(largest, std::abs(readLight(image, x, y) - readLight(kept, x, y)));
            }
        }

        EXPECT_LT(largest, kFlash) << what;
    };
    // clang-format on
    expectKept("The fog moved between two frames of a still view.");
    camera.resolutionScale = 0.5F;
    expectKept("The fog flashed as the resolution of the view changed.");
    camera.resolutionScale = 1.0F;
    haylen::graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    haylen::graphics3d::Quality3D quality = renderer.getQuality();
    quality.fog = {.resolution = 0.125F, .slices = 128};
    renderer.setQuality(quality);
    expectKept("The fog flashed as the size of its grid changed.");
}

// The bytes of a vertex buffer that holds the attributes of each vertex side by side draw as the mesh of the same attributes apart, with indices of either size, with the vertices of the GPU interleaved and with the positions in a buffer of their own.
TEST_P(GpuRenderer3DTest, DrawsInterleavedVerticesWithIndicesOf16And32BitsAlike) {
    static constexpr std::array<float, 24> kVertices{-2.0F, -2.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 2.0F, -2.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F, 0.0F, 2.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.5F, 0.0F};
    static constexpr std::array<graphics3d::MeshData3D::VertexStream, 3> kStreams{{{.semantic = graphics3d::MeshData3D::Semantic::Position, .offset = 0}, {.semantic = graphics3d::MeshData3D::Semantic::Normal, .offset = 12}, {.semantic = graphics3d::MeshData3D::Semantic::Uv0, .offset = 24}}};
    static constexpr std::array<std::uint16_t, 3> kNarrow{0, 1, 2};
    static constexpr std::array<std::uint32_t, 3> kWide{0, 1, 2};
    const math::Color color = math::Color::fromHex(0xFFE8A33DU);
    addAt(makeTriangle(), 0.0F, color);
    const graphics::Image apart = readScene();
    expectColor(apart, kSize / 2, kSize / 2, color);

    for (const Device::IndexType type : {Device::IndexType::Uint16, Device::IndexType::Uint32}) {
        graphics3d::MeshData3D data;
        data.readVertices(std::as_bytes(std::span(kVertices)), 32, kStreams);
        const std::span<const std::byte> indices = type == Device::IndexType::Uint16 ? std::span<const std::byte>(std::as_bytes(std::span(kNarrow))) : std::span<const std::byte>(std::as_bytes(std::span(kWide)));
        data.readIndices(indices, type);
        for (const graphics3d::Mesh3D::Layout layout : {graphics3d::Mesh3D::Layout::Interleaved, graphics3d::Mesh3D::Layout::SeparatePositions}) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            addAt(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data, {.layout = layout, .indexType = type}), 0.0F, color);
            const graphics::Image image = readScene();
            for (int y = 0; y < kSize; y += 3) {
                for (int x = 0; x < kSize; x += 3) {
                    expectColor(image, x, y, apart.getPixel(x, y));
                }
            }
        }
    }
}

// The meshes of a pool, whose draws of one material join into one where the device takes indirect draws, show the image of meshes with buffers of their own, also the ones whose place another mesh gave back and those that lay in the buffers before they grew.
TEST_P(GpuRenderer3DTest, DrawsTheMeshesOfAPoolAsMeshesOfTheirOwn) {
    static constexpr int kSides = 6;
    graphics::Device& device = fixture->engine().getGraphics();
    const std::array colors{math::Color::fromHex(0xFFE8A33DU), math::Color::fromHex(0xFF3D7BE8U)};

    // clang-format off
    const auto fill = [&](const graphics3d::MeshPool3D* pool) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::array materials{graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = colors[0]}), graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = colors[1]})};
        std::vector<graphics3d::Mesh3D> dropped;
        for (int index = 0; index < kSides * kSides; ++index) {
            const float size = 0.15F + 0.01F * static_cast<float>(index % 7);
            graphics3d::MeshData3D data;
            data.positions = {{-size, -size, 0.0F}, {size, -size, 0.0F}, {size, size, 0.0F}, {-size, size, 0.0F}};
            data.indices = {0, 1, 2, 0, 2, 3};
            if (index % 5 == 0) {
                dropped.push_back(graphics3d::Mesh3D::create(device, data, {.pool = pool}));
            }

            if (index % 5 == 3) {
                dropped.clear();
            }

            const math::Vec3 place{static_cast<float>(index % kSides) * 0.5F - 1.25F, static_cast<float>(index / kSides) * 0.5F - 1.25F, 0.01F * static_cast<float>(index % 3)};
            const math::Mat4 transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
            static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(device, data, {.pool = pool}), .materials = {materials[static_cast<std::size_t>(index % 2)]}, .transform = transform}));
        }
    };
    // clang-format on
    fill(nullptr);
    const graphics::Image apart = readScene();
    const std::size_t apartDraws = readStats().drawCalls;

    const graphics3d::MeshPool3D pool = graphics3d::MeshPool3D::create(device, {.attributes = {graphics3d::MeshData3D::Semantic::Position}, .vertices = 16, .indices = 24});
    fill(&pool);
    expectSameImage(readScene(), apart);

    const Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    const std::size_t pooledDraws = readStats().drawCalls;
    if (capabilities.indirectBuffers && capabilities.indirectFirstInstance) {
        EXPECT_LT(pooledDraws, apartDraws);
    } else {
        EXPECT_EQ(pooledDraws, apartDraws);
    }
}

// The copies that the GPU culls leave no pixel out: a hundred thousand squares in eight batches around the camera, behind a wall with a gap and in front of it, show the image that every copy drawn shows, in one draw for each batch, from every place that the camera jumps to in its first frame there.
TEST_P(GpuRenderer3DTest, ShowsTheSameImageWithTheCopiesCulledOnTheGpu) {
    static constexpr int kBatches = 8;
    static constexpr int kCopies = 12'500;
    const graphics3d::Mesh3D square = makeWall(false);
    const graphics3d::Material3D bricks = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF804020U), .doubleSided = true});
    for (const float side : {-1.0F, 1.0F}) {
        static_cast<void>(world->add({.mesh = square, .materials = {bricks}, .transform = math::Mat4::compose({side * 1.1F, 0.0F, 0.0F}, math::Quat::identity(), {0.4F, 0.4F, 1.0F})}));
    }

    std::vector<graphics3d::MeshInstance3D> batches;
    for (int batch = 0; batch < kBatches; ++batch) {
        const auto shade = static_cast<float>(batch + 1) / static_cast<float>(kBatches);
        const graphics3d::Material3D paint = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {shade, 1.0F - shade, 0.5F, 1.0F}, .doubleSided = true});
        std::vector<math::Mat4> copies;
        copies.reserve(kCopies);
        for (int copy = 0; copy < kCopies; ++copy) {
            const int cell = copy * kBatches + batch;
            const math::Vec3 place{static_cast<float>(cell % 50) * 0.4F - 10.0F, static_cast<float>(cell / 50 % 50) * 0.4F - 10.0F, 3.0F - static_cast<float>(cell / 2500) * 0.5F};
            copies.push_back(math::Mat4::compose(place, math::Quat::identity(), {0.01F, 0.01F, 1.0F}));
        }

        batches.push_back(world->add({.mesh = square, .materials = {paint}}));
        world->setBatch(batches.back(), copies);
    }

    const Device::Capabilities& capabilities = fixture->engine().getGraphics().getGpu().getCapabilities();
    const bool culls = capabilities.compute && capabilities.hasStorageBuffers() && capabilities.indirectBuffers && capabilities.maxComputeStorageBuffers >= 4;
    for (const math::Vec3 position : {math::Vec3{0.0F, 0.0F, 4.0F}, math::Vec3{0.3F, 0.1F, 1.2F}, math::Vec3{-6.0F, 3.0F, -5.0F}}) {
        camera.position = position;
        for (const graphics3d::MeshInstance3D batch : batches) {
            world->setCulled(batch, true);
        }

        const graphics::Image culled = readScene();
        EXPECT_EQ(readStats().testedCopies, culls ? static_cast<std::size_t>(kBatches * kCopies) : 0U);

        // A device that culls the copies on the CPU draws the blocks of neighbors in sight of a batch by up to 16 ranges.
        EXPECT_LE(readStats().drawCalls, culls ? 16U : 16U * (kBatches + 1));
        for (const graphics3d::MeshInstance3D batch : batches) {
            world->setCulled(batch, false);
        }

        expectSameImage(culled, readScene());
    }
}

// Materials of one surface shader share the layout of their resources, so a view that draws a thousand instances, each with a material of its own, changes its pipeline as often as a view of one instance, never once for each material, and the nearest instance shows its own color.
TEST_P(GpuRenderer3DTest, DrawsAThousandMaterialsWithThePipelinesOfOne) {
    static constexpr int kMaterials = 1000;
    const math::Color nearest = math::Color::fromHex(0xFFE8A33DU);
    triangle = makeTriangle();
    addAt(triangle, 0.0F, nearest);
    const graphics3d::Renderer3D::Stats single = readStats();

    for (int index = 1; index < kMaterials; ++index) {
        const float shade = static_cast<float>(index) / static_cast<float>(kMaterials);
        addAt(triangle, -0.001F * static_cast<float>(index), {.r = shade, .g = 0.25F, .b = 1.0F - shade, .a = 1.0F});
    }

    const graphics3d::Renderer3D::Stats thousand = readStats();
    EXPECT_EQ(thousand.instances, single.instances * static_cast<std::size_t>(kMaterials));
    EXPECT_EQ(thousand.pipelineChanges, single.pipelineChanges);
    expectColor(readScene(), kSize / 2, kSize / 2, nearest);
}

// The clear color and the base colors are sRGB, which a view draws in linear light and its output turns back, so they reach the target as they were, and a blended surface mixes in linear light.
TEST_P(GpuRenderer3DTest, KeepsTheColorsOfTheAppThroughLinearLight) {
    camera.clearColor = math::Color::fromHex(0xFF336699U);
    triangle = makeTriangle();
    addAt(triangle, -1.0F, math::Color::fromHex(0xFFFF0000U));
    addAt(triangle, 0.0F, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    const graphics::Image image = readScene();

    expectColor(image, 1, 1, math::Color::fromHex(0xFF336699U));
    const math::Color mixed = math::Color::fromLinear({.r = 0.5F, .g = 0.0F, .b = 0.5F, .a = 1.0F});
    expectColor(image, kSize / 2, kSize / 2, mixed);
}

// A red wall that covers the view keeps the quarters that its clip planes keep and shows a blue one behind the others, with one sample and with several, and the plane of the camera cuts what the intersection of the material kept.
TEST_P(GpuRenderer3DTest, KeepsTheQuartersOfAWallThatItsClipPlanesKeep) {
    struct Case {
        graphics3d::ClipPlanes3D::Mode mode;
        bool camera;
        std::array<bool, 4> kept;
    };

    // The quarters stand from the top left one along each row.
    using Mode = graphics3d::ClipPlanes3D::Mode;
    constexpr std::array<Case, 3> kCases{{
        {Mode::Union, false, {false, true, false, false}},
        {Mode::Intersection, false, {true, true, false, true}},
        {Mode::Intersection, true, {false, true, false, true}},
    }};
    const math::Plane3D right{.normal = {1.0F, 0.0F, 0.0F}};
    const math::Plane3D top{.normal = {0.0F, 1.0F, 0.0F}};
    const math::Color red = math::Color::fromHex(0xFFFF0000U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    const graphics3d::Mesh3D wall = makeWall(false);
    addAt(wall, -1.0F, blue);
    for (const graphics3d::Material3D::AlphaMode alpha : {graphics3d::Material3D::AlphaMode::Opaque, graphics3d::Material3D::AlphaMode::Blend}) {
        for (const Case& cut : kCases) {
            const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = red, .alphaMode = alpha, .clipPlanes = {right, top}, .clipMode = cut.mode});
            const graphics3d::MeshInstance3D placed = world->add({.mesh = wall, .materials = {material}});

            // The plane of the camera also cuts the blue wall, behind which the view is black.
            camera.clipPlanes = cut.camera ? std::vector{right} : std::vector<math::Plane3D>{};
            for (const std::optional<int> samples : {std::optional(1), std::optional<int>()}) {
                camera.samples = samples;
                const graphics::Image image = readScene();
                for (std::size_t quarter = 0; quarter < cut.kept.size(); ++quarter) {
                    const bool left = quarter % 2 == 0;
                    const math::Color behind = cut.camera && left ? math::Color::black() : blue;
                    expectColor(image, left ? kSize / 4 : kSize * 3 / 4, quarter < 2 ? kSize / 4 : kSize * 3 / 4, cut.kept[quarter] ? red : behind);
                }
            }

            world->remove(placed);
        }
    }
}

// A red box that planes open toward the camera shows the blue cap of its cut: in a union the half that both planes keep, and in an intersection the half that lies behind both, beside the front of the box, which goes on. The cap stands at its plane, so what lies in front of the plane hides it and what lies inside the box stays hidden.
TEST_P(GpuRenderer3DTest, ClosesTheCutsOfABodyWithItsCap) {
    struct Case {
        graphics3d::ClipPlanes3D::Mode mode;
        math::Color left;
        math::Color right;
    };

    const math::Color red = math::Color::fromHex(0xFFFF0000U);
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    const auto unlit = [](math::Color color) { return graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color}); };
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}}));
    const math::Plane3D front{.normal = {0.0F, 0.0F, -1.0F}};
    const math::Plane3D right{.normal = {1.0F, 0.0F, 0.0F}};
    addAt(makeWall(false), -3.0F, green);
    for (const Case& cut : {Case{graphics3d::ClipPlanes3D::Mode::Union, green, blue}, Case{graphics3d::ClipPlanes3D::Mode::Intersection, blue, red}}) {
        const graphics3d::Material3D body = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = red, .clipPlanes = {front, right}, .clipMode = cut.mode, .clipCap = graphics3d::Material3D::ClipCap::of(unlit(blue))});
        const graphics3d::MeshInstance3D opened = world->add({.mesh = box, .materials = {body}});
        for (const std::optional<int> samples : {std::optional(1), std::optional<int>()}) {
            camera.samples = samples;
            const graphics::Image image = readScene();
            expectColor(image, kSize * 3 / 8, kSize / 2, cut.left);
            expectColor(image, kSize * 5 / 8, kSize / 2, cut.right);
            expectColor(image, 1, 1, green);
        }

        world->remove(opened);
    }

    const graphics3d::Material3D body = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = red, .clipPlanes = {front}, .clipCap = graphics3d::Material3D::ClipCap::of(unlit(blue))});
    static_cast<void>(world->add({.mesh = box, .materials = {body}}));
    for (const float side : {-1.0F, 1.0F}) {
        static_cast<void>(world->add({.mesh = box, .materials = {unlit(green)}, .transform = math::Mat4::compose({side * 0.5F, 0.0F, side * 0.4F}, math::Quat::identity(), {0.2F, 0.2F, 0.05F})}));
    }

    const graphics::Image held = readScene();
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 inside = camera.project({-0.5F, 0.0F, -0.4F}, destination);
    const math::Vec3 before = camera.project({0.5F, 0.0F, 0.4F}, destination);
    expectColor(held, static_cast<int>(inside.x), static_cast<int>(inside.y), blue);
    expectColor(held, static_cast<int>(before.x), static_cast<int>(before.y), green);
}

// A box that a plane opens toward the camera shows a cap of green and blue halves of a meter. The halves stay on the box as it moves with the frame of its group, and on the world as the box moves alone, also after the origin of the world moved.
TEST_P(GpuRenderer3DTest, KeepsThePatternOfACapInTheFrameOfItsGroup) {
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    graphics::Image halves(2, 1);
    halves.setPixel(0, 0, green);
    halves.setPixel(1, 0, blue);
    const graphics::Texture pattern = fixture->engine().getGraphics().createTexture(halves, {.filter = graphics::Texture::Filter::Nearest, .wrapU = graphics::Texture::Wrap::Repeat, .wrapV = graphics::Texture::Wrap::Repeat, .mipmaps = false});
    const graphics3d::Material3D cap = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = pattern});
    graphics3d::ClipGroups3D::Options options{.planes = {{.normal = {0.0F, 0.0F, -1.0F}}}, .cap = cap};
    const graphics3d::ClipGroup3D group = world->addClipGroup(options);
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    const graphics3d::MeshInstance3D body = world->add({.mesh = box, .materials = {graphics3d::Material3D::create({})}, .clipGroup = group});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    // clang-format off
    const auto expectHalves = [&](float middle, math::Color left, math::Color right) {
        const graphics::Image image = readScene();
        for (const float side : {-0.25F, 0.25F}) {
            const math::Vec3 place = camera.project({middle + side, 0.1F, 0.0F}, destination);
            expectColor(image, static_cast<int>(place.x), static_cast<int>(place.y), side < 0.0F ? left : right);
        }
    };
    // clang-format on
    expectHalves(0.0F, blue, green);

    options.frame = math::Mat4::compose({0.5F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    world->setTransform(body, options.frame);
    expectHalves(0.5F, green, blue);
    world->setClipGroup(group, options);
    expectHalves(0.5F, blue, green);

    const math::DVec3 offset{0.5, 0.0, 0.0};
    world->setOrigin(offset);
    camera.shiftOrigin(offset);
    expectHalves(0.0F, blue, green);
}

// One cap closes the cut of all the copies of a batch, also where two of them overlap, and leaves the view between the others open.
TEST_P(GpuRenderer3DTest, ClosesTheCutsOfOverlappingCopies) {
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    const graphics3d::Material3D cap = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = blue});
    const graphics3d::Material3D body = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFFFF0000U), .clipPlanes = {{.normal = {0.0F, 0.0F, -1.0F}}}, .clipCap = graphics3d::Material3D::ClipCap::of(cap)});
    addAt(makeWall(false), -3.0F, green);
    const graphics3d::MeshInstance3D boxes = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({})), .materials = {body}});
    std::vector<math::Mat4> copies;
    for (const float x : {-1.0F, -0.6F, 1.0F}) {
        copies.push_back(math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    }

    world->setBatch(boxes, copies);
    const graphics::Image image = readScene();
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const float x : {-1.35F, -0.8F, -0.25F, 0.2F, 1.0F}) {
        const math::Vec3 place = camera.project({x, 0.0F, 0.0F}, destination);
        expectColor(image, static_cast<int>(place.x), static_cast<int>(place.y), x == 0.2F ? green : blue);
    }
}

// The cap of a body whose morph target moves its vertices stands where the body went, not where the mesh rests.
TEST_P(GpuRenderer3DTest, ClosesTheCutWhereTheVerticesOfTheBodyMoved) {
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    const graphics3d::Material3D cap = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = blue});
    const graphics3d::Material3D body = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFFFF0000U), .clipPlanes = {{.normal = {0.0F, 0.0F, -1.0F}}}, .clipCap = graphics3d::Material3D::ClipCap::of(cap)});
    graphics3d::MeshData3D data = graphics3d::Primitives3D::box({});
    data.morphTargets.push_back({.name = "aside", .positions = std::vector<math::Vec3>(data.positions.size(), {1.2F, 0.0F, 0.0F})});
    addAt(makeWall(false), -3.0F, green);
    const graphics3d::MeshInstance3D moved = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {body}});
    world->setMorphWeights(moved, std::array{1.0F});

    const graphics::Image image = readScene();
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const float x : {-0.3F, 1.2F}) {
        const math::Vec3 place = camera.project({x, 0.0F, 0.0F}, destination);
        expectColor(image, static_cast<int>(place.x), static_cast<int>(place.y), x > 0.0F ? blue : green);
    }
}

// A canvas of 2D with a higher order than a view lands over it, and one with a lower order lies under the view, which covers its area.
TEST_P(GpuRenderer3DTest, OrdersTwoDimensionsWithThree) {
    triangle = makeTriangle();
    addAt(triangle, 0.0F, math::Color::fromHex(0xFFFF0000U));
    for (const int order : {1, -1}) {
        // clang-format off
        const graphics::Image image = readScene([order](graphics2d::Renderer2D& renderer) {
            renderer.beginScreen({.order = order});
            renderer.drawRect({-10000.0F, -10000.0F, 20000.0F, 20000.0F}, math::Color::white());
        });
        // clang-format on
        expectColor(image, kSize / 2, kSize / 2, order > 0 ? math::Color::white() : math::Color::fromHex(0xFFFF0000U));
    }
}

// A view with a translucent surface and a light that adds to what lies behind it looks the same drawn over a 2D background, through a render target that a sprite shows, and through one that an image of the UI shows, with square and with rounded corners.
TEST_P(GpuRenderer3DTest, BlendsAViewOverTwoDimensionsAsItsRenderTargetDoes) {
    using Material = graphics3d::Material3D;
    graphics3d::MeshData3D half;
    half.positions = {{0.0F, -10.0F, 0.0F}, {10.0F, -10.0F, 0.0F}, {10.0F, 10.0F, 0.0F}, {0.0F, 10.0F, 0.0F}};
    half.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D side = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), half);
    const Material pane = Material::create({.model = Material::Model::Unlit, .baseColor = {1.0F, 0.2F, 0.0F, 0.5F}, .alphaMode = Material::AlphaMode::Blend});
    const Material glow = Material::create({.model = Material::Model::Unlit, .baseColor = {0.0F, 0.8F, 0.2F, 0.5F}, .alphaMode = Material::AlphaMode::Blend, .blend = Material::Blend::Additive});
    static_cast<void>(world->add({.mesh = side, .materials = {pane}, .transform = math::Mat4::compose({-10.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = side, .materials = {glow}}));
    camera.clear = graphics3d::Camera3D::Clear::Depth;

    const math::Color background{0.1F, 0.2F, 0.5F, 1.0F};
    // clang-format off
    playScene([this, &background](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target, background);
        engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        engine.getFrameComposer().endCapture();
    }, 2);
    // clang-format on
    const graphics::Image direct = readTarget(target);
    const math::Color paned = direct.getPixel(kSize / 4, kSize / 2);
    const math::Color glowing = direct.getPixel(3 * kSize / 4, kSize / 2);
    ASSERT_GT(paned.r, background.r + 0.2F);
    ASSERT_GT(glowing.g, background.g + 0.1F);

    const graphics::RenderTarget view = fixture->engine().getGraphics().createRenderTarget(kSize, kSize);
    const math::Rect2D whole{-kSize / 2.0F, -kSize / 2.0F, kSize, kSize};
    ui::DrawList square;
    ui::Painter(square).drawImage(view.getTexture(), whole);
    ui::DrawList rounded;
    ui::Painter(rounded).drawImage(view.getTexture(), whole, math::Color::white(), {}, 8.0F);

    // clang-format off
    const std::array<std::pair<std::string_view, std::function<void(graphics2d::Renderer2D&)>>, 3> shown{{
        {"sprite", [&view](graphics2d::Renderer2D& renderer) { renderer.draw({.texture = view.getTexture(), .order = {.blend = graphics::BlendMode::Type::Premultiplied}}); }},
        {"image of the UI", [&square](graphics2d::Renderer2D& renderer) { renderer.drawList(square.getDraws()); }},
        {"rounded image of the UI", [&rounded](graphics2d::Renderer2D& renderer) { renderer.drawList(rounded.getDraws()); }},
    }};
    // clang-format on
    for (const auto& [name, draw] : shown) {
        SCOPED_TRACE(name);
        // clang-format off
        playScene([this, &background, &view, &draw](core::Engine& engine) {
            engine.getFrameComposer().beginCapture(view);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            engine.getFrameComposer().endCapture();
            graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginTarget(target, {}, {.clear = background});
            draw(renderer);
        }, 2);
        // clang-format on
        const graphics::Image image = readTarget(target);
        expectColor(image, kSize / 4, kSize / 2, paned);
        expectColor(image, 3 * kSize / 4, kSize / 2, glowing);
    }
}

// A rough gray wall under a sun of pi lux sends its base color times the share that the Fresnel reflection leaves, plus a faint specular share: about 0.216 in linear light when the sun shines straight at it, about 0.109 when it shines at 60 degrees from its normal, and nothing from behind.
TEST_P(GpuRenderer3DTest, LightsASurfaceByItsAngleToTheSun) {
    const graphics3d::Mesh3D wall = makeWall(true);
    addLit(wall, math::Mat4::identity());
    const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}});
    const graphics::Image straight = readScene();

    world->setLight(sun, {.intensity = math::Math::kPi, .direction = {0.0F, -std::sin(math::Math::kPi / 3.0F), -0.5F}});
    const graphics::Image slanted = readScene();

    world->setLight(sun, {.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, 1.0F}});
    const graphics::Image behind = readScene();

    EXPECT_NEAR(readLight(straight, kSize / 2, kSize / 2), 0.216F, kLightTolerance);
    EXPECT_NEAR(readLight(slanted, kSize / 2, kSize / 2), 0.109F, kLightTolerance);
    expectColor(behind, kSize / 2, kSize / 2, math::Color::black());
}

// A point light at twice the distance gives a quarter of the light, and a wall without normals takes the normal of its face.
TEST_P(GpuRenderer3DTest, FadesPointLightsWithTheSquareOfTheirDistance) {
    const graphics3d::Mesh3D wall = makeWall(false);
    addLit(wall, math::Mat4::identity());
    const graphics3d::LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 4.0F, .position = {0.0F, 0.0F, 1.0F}, .range = 1000.0F});
    const float near = readLight(readScene(), kSize / 2, kSize / 2);

    world->setLight(lamp, {.type = lighting3d::Light3D::Type::Point, .intensity = 4.0F, .position = {0.0F, 0.0F, 2.0F}, .range = 1000.0F});
    const float far = readLight(readScene(), kSize / 2, kSize / 2);

    EXPECT_GT(far, 0.02F);
    EXPECT_NEAR(near / far, 4.0F, 0.3F);
}

// The compute programs of the clusters list the same lights in the same order as the clusters of the CPU, for lights that reach a few clusters, lights that reach the near plane and lights that the view does not reach.
TEST_P(GpuRenderer3DTest, ListsTheLightsOfClustersOnTheGpuAsTheCpuDoes) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    if (!graphics.getGpu().getCapabilities().compute || !graphics.getGpu().getCapabilities().hasStorageBuffers()) {
        GTEST_SKIP() << "The device runs no compute programs, so its views list the lights of their clusters on the CPU.";
    }

    graphics3d::Camera3D eye;
    eye.position = {0.0F, 2.0F, 8.0F};
    eye.lookAt({0.0F, 0.0F, 0.0F});
    constexpr int kWidth = 640;
    constexpr int kHeight = 360;
    const graphics3d::LightClusters3D::Frame frame{.view = eye.getViewMatrix(), .projection = eye.getProjectionMatrix({static_cast<float>(kWidth), static_cast<float>(kHeight)}, graphics.getGpu().getCapabilities().depthRange, true), .nearPlane = eye.nearPlane, .width = kWidth, .height = kHeight};
    std::vector<graphics3d::LightClusters3D::Light> lights;
    for (int index = 0; index < 600; ++index) {
        const math::Vec3 place{static_cast<float>(index % 25) * 0.7F - 8.4F, static_cast<float>(index % 7) * 0.5F - 1.5F, 9.0F - static_cast<float>(index / 25) * 1.2F};
        lights.push_back({.position = place, .range = 0.3F + static_cast<float>(index % 11) * 0.35F, .index = static_cast<std::uint16_t>(index)});
    }

    graphics3d::LightClusters3D cpu;
    cpu.build(frame, lights);
    graphics3d::LightClusters3D planned;
    planned.plan(frame, lights);
    ASSERT_EQ(planned.getRows(), cpu.getRows());

    const std::size_t bytes = static_cast<std::size_t>(planned.getRows()) * graphics3d::LightClusters3D::kWidth * sizeof(std::uint32_t);
    const graphics::Buffer words = graphics.createBuffer(bytes, {.usage = {.storage = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "clusters"});
    const graphics3d::Shaders3D& shaders = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    graphics3d::LightCulling3D culling(graphics, shaders.get("clusters3d"), static_cast<std::uint32_t>(lights.size()));
    culling.dispatch(fixture->engine().getFrameComposer(), planned, words);
    fixture->frames(1);

    std::optional<std::vector<std::uint8_t>> read;
    std::string failure;
    bool done = false;
    const std::size_t listed = static_cast<std::size_t>(graphics3d::LightClusters3D::kTableWords + planned.getListWords()) * sizeof(std::uint32_t);
    // The read ends with this test, so a read that the wait gave up on never writes into it later.
    const core::LifetimeSource reading;
    // clang-format off
    graphics.readBuffer(words, 0, listed, [&](core::Result<std::vector<std::uint8_t>> result) {
        if (result.isOk()) {
            read = std::move(result).getValue();
        } else {
            failure = result.getFailure().message;
        }

        done = true;
    }, reading.getLifetime());
    // clang-format on
    ASSERT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the words never finished.";
    ASSERT_TRUE(read.has_value()) << failure;

    const std::span<const std::byte> expected = cpu.getWords().first(listed);
    EXPECT_TRUE(std::ranges::equal(std::as_bytes(std::span(*read)), expected)) << "The words that the GPU listed differ from those of the CPU.";
}

// A spot light lights the middle of its cone and leaves the wall outside its outer angle dark.
TEST_P(GpuRenderer3DTest, ShinesSpotLightsOnlyInsideTheirCone) {
    const graphics3d::Mesh3D wall = makeWall(true);
    addLit(wall, math::Mat4::identity());
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 16.0F, .position = {0.0F, 0.0F, 2.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 1000.0F, .innerConeAngle = 0.1F, .outerConeAngle = 0.2F}));
    const graphics::Image image = readScene();

    EXPECT_GT(readLight(image, kSize / 2, kSize / 2), 0.1F);
    expectColor(image, 2, 2, math::Color::black());
    expectColor(image, kSize - 3, kSize - 3, math::Color::black());
}

// The sun keeps lighting the view when more weak lamps than a view takes shine on the wall, since a view takes the lights without a position first.
TEST_P(GpuRenderer3DTest, KeepsTheSunWhenAViewCutsLights) {
    const graphics3d::Mesh3D wall = makeWall(true);
    addLit(wall, math::Mat4::identity());
    for (int index = 0; index < 24; ++index) {
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 0.001F, .position = {static_cast<float>(index % 6) - 2.5F, static_cast<float>(index / 6) - 1.5F, 1.0F}}));
    }

    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    const graphics::Image image = readScene();

    EXPECT_NEAR(readLight(image, kSize / 2, kSize / 2), 0.216F, kLightTolerance);
}

// A sphere and a cube lit by a sun from the right and the front, under a HUD of 2D: the side of the sphere that faces the sun is brighter than the side away from it, the face of the cube that faces the sun is lit while the face away from it stays dark, and the HUD covers its corner.
TEST_P(GpuRenderer3DTest, LightsACubeAndASphereUnderA2DHud) {
    addLit(makeSphere(0.8F), math::Mat4::compose({-1.1F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    addLit(makeCube(1.6F), math::Mat4::compose({1.1F, 0.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 6.0F), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-1.0F, 0.0F, -1.0F}.getNormalized()}));
    // The HUD covers a tenth of each side of the visible area of the screen from its top left corner, which the capture takes whole.
    const math::Rect2D visible = fixture->engine().getService<graphics::Viewport>().getVisibleRect();
    const math::Rect2D corner{visible.x, visible.y, visible.width * 0.1F, visible.height * 0.1F};
    // clang-format off
    const graphics::Image image = readScene([corner](graphics2d::Renderer2D& renderer) {
        renderer.beginScreen({.order = 1});
        renderer.drawRect(corner, math::Color::white());
    });
    // clang-format on

    const int sphere = 17;
    const int cube = 47;
    EXPECT_GT(readLight(image, sphere + 5, kSize / 2), readLight(image, sphere - 5, kSize / 2) + 0.05F);
    EXPECT_GT(readLight(image, cube + 5, kSize / 2), 0.1F);
    EXPECT_LT(readLight(image, cube - 9, kSize / 2), 0.01F);
    expectColor(image, 2, 2, math::Color::white());
}

// A normal texture that tilts the normal 30 degrees toward the right of the texture turns the wall toward a sun from the right and away from a sun from the left, and one that tilts it toward the top turns it toward a sun from above, along the tangents of the mesh and along the directions of its texture coordinates on the screen alike, on every graphics API whatever side its rows run from.
TEST_P(GpuRenderer3DTest, TiltsTheSurfaceByItsNormalTexture) {
    const graphics::Texture tilted = makeFlat({.r = 0.75F, .g = 0.5F, .b = 0.933F, .a = 1.0F});
    const math::Vec3 fromRight{-std::sin(math::Math::kPi / 3.0F), 0.0F, -0.5F};
    const math::Vec3 fromLeft{std::sin(math::Math::kPi / 3.0F), 0.0F, -0.5F};
    for (const bool tangents : {false, true}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addWall(makeWall(true, tangents), {.normalTexture = tilted});
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = fromRight});
        const float right = readLight(readScene(), kSize / 2, kSize / 2);
        world->setLight(sun, {.intensity = math::Math::kPi, .direction = fromLeft});
        const float left = readLight(readScene(), kSize / 2, kSize / 2);

        // The tilted normal meets the sun from the right at 30 degrees instead of 60, and the sun from the left at a right angle.
        EXPECT_NEAR(right, 0.216F * 0.866F, 0.02F) << (tangents ? "with tangents" : "without tangents");
        EXPECT_LT(left, 0.01F) << (tangents ? "with tangents" : "without tangents");
    }

    // A mirrored wall tilts the other way, toward the sun from the left, and keeps the tilt up of the green channel, since its tangents turn over with it.
    const math::Mat4 mirrored = math::Mat4::compose({}, math::Quat::identity(), {-1.0F, 1.0F, 1.0F});
    for (const bool tangents : {false, true}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = makeWall(true, tangents), .materials = {graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .normalTexture = tilted})}, .transform = mirrored}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = fromLeft}));
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F * 0.866F, 0.02F) << (tangents ? "with tangents" : "without tangents");
    }

    // The green channel tilts the normal up the image, which the second texture coordinate runs down.
    const graphics::Texture raised = makeFlat({.r = 0.5F, .g = 0.75F, .b = 0.933F, .a = 1.0F});
    const math::Vec3 fromAbove{0.0F, -std::sin(math::Math::kPi / 3.0F), -0.5F};
    for (const bool tangents : {false, true}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addWall(makeWall(true, tangents), {.normalTexture = raised});
        static_cast<void>(world->add({.mesh = makeWall(true, tangents), .materials = {graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .normalTexture = raised})}, .transform = math::Mat4::compose({10.0F, 0.0F, 0.01F}, math::Quat::identity(), {-1.0F, 1.0F, 1.0F})}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = fromAbove}));
        const graphics::Image image = readScene();
        for (const int x : {kSize / 4, kSize * 3 / 4}) {
            EXPECT_NEAR(readLight(image, x, kSize / 2), 0.216F * 0.866F, 0.02F) << (tangents ? "with tangents" : "without tangents") << " at " << x;
        }
    }
}

// The back of a surface that draws both its sides shows the relief of its textures from behind, where what leans out in front leans in, as the normals of glTF ask, with and without tangents.
TEST_P(GpuRenderer3DTest, TurnsTheReliefOfASurfaceOverOnItsBack) {
    constexpr int kSteps = 256;
    graphics::Image ramp(kSteps, 1);
    for (int x = 0; x < kSteps; ++x) {
        const float height = static_cast<float>(x) / static_cast<float>(kSteps - 1);
        ramp.setPixel(x, 0, {.r = height, .g = height, .b = height, .a = 1.0F});
    }

    // The wall turns its back to the camera, so its first texture coordinate runs to the left there.
    struct Relief {
        std::string_view name;
        graphics3d::Material3D::Options material;
        math::Vec3 toward;
    };

    const std::array<const graphics::Image*, 1> images{&ramp};
    const graphics::Texture layers = graphics3d::MapTexture3D::create(fixture->engine().getGraphics(), images);
    const float lean = std::sin(math::Math::kPi / 3.0F);
    const std::array<Relief, 3> reliefs{{
        {"The normals that lean along the image", {.normalTexture = makeFlat({.r = 0.75F, .g = 0.5F, .b = 0.933F, .a = 1.0F})}, {lean, 0.0F, 0.5F}},
        {"The normals that lean up the image", {.normalTexture = makeFlat({.r = 0.5F, .g = 0.75F, .b = 0.933F, .a = 1.0F})}, {0.0F, -lean, 0.5F}},
        {"The bumps that rise along the image", {.bumpScale = 20.0F * std::tan(math::Math::kPi / 6.0F), .mapTexture = layers, .bumpMap = {.layer = 0}}, {-lean, 0.0F, 0.5F}},
    }};
    for (const Relief& relief : reliefs) {
        for (const bool tangents : {false, true}) {
            SCOPED_TRACE(std::string(relief.name) + (tangents ? " with tangents" : " without tangents"));
            graphics3d::Material3D::Options material = relief.material;
            material.baseColor = kGray;
            material.roughness = 1.0F;
            material.doubleSided = true;
            world = std::make_shared<graphics3d::RenderWorld3D>();
            static_cast<void>(world->add({.mesh = makeWall(true, tangents), .materials = {graphics3d::Material3D::create(material)}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi), {1.0F, 1.0F, 1.0F})}));
            const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = relief.toward * -1.0F});
            EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F * 0.866F, 0.02F);
            world->setLight(sun, {.intensity = math::Math::kPi, .direction = {relief.toward.x, relief.toward.y, -relief.toward.z}});
            EXPECT_LT(readLight(readScene(), kSize / 2, kSize / 2), 0.01F);
        }
    }
}

// A normal texture whose transform turns it by a right angle shows its image turned, so the normals that it tilts across the image tilt down the wall, toward the sun from below and away from the one from above.
TEST_P(GpuRenderer3DTest, TurnsTheNormalsOfATextureWithItsTransform) {
    const graphics::Texture tilted = makeFlat({.r = 0.75F, .g = 0.5F, .b = 0.933F, .a = 1.0F});
    for (const bool tangents : {false, true}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addWall(makeWall(true, tangents), {.normalTexture = tilted, .normalTransform = {.rotation = math::Math::kPi / 2.0F}});
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, std::sin(math::Math::kPi / 3.0F), -0.5F}});
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F * 0.866F, 0.02F) << (tangents ? "with tangents" : "without tangents");
        world->setLight(sun, {.intensity = math::Math::kPi, .direction = {0.0F, -std::sin(math::Math::kPi / 3.0F), -0.5F}});
        EXPECT_LT(readLight(readScene(), kSize / 2, kSize / 2), 0.01F) << (tangents ? "with tangents" : "without tangents");
    }
}

// A normal of a texture in the space of the mesh keeps its side where the texture coordinates run mirrored, which turns the normal of the same texture in tangent space to the other side.
TEST_P(GpuRenderer3DTest, KeepsTheNormalsOfAnObjectSpaceTextureWhereItsCoordinatesRunMirrored) {
    graphics3d::MeshData3D data;
    data.positions = {{-10.0F, -10.0F, 0.0F}, {10.0F, -10.0F, 0.0F}, {10.0F, 10.0F, 0.0F}, {-10.0F, 10.0F, 0.0F}};
    data.normals.assign(4, {0.0F, 0.0F, 1.0F});
    data.uv0 = {{1.0F, 1.0F}, {0.0F, 1.0F}, {0.0F, 0.0F}, {1.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D mirrored = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    const graphics::Texture tilted = makeFlat({.r = 0.75F, .g = 0.5F, .b = 0.933F, .a = 1.0F});
    using Space = graphics3d::Material3D::NormalSpace;
    for (const Space space : {Space::Tangent, Space::Object}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addWall(mirrored, {.normalTexture = tilted, .normalSpace = space});
        const float side = space == Space::Object ? -1.0F : 1.0F;
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = {side * std::sin(math::Math::kPi / 3.0F), 0.0F, -0.5F}});
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F * 0.866F, 0.02F) << core::EnumNames<Space>::name(space);
        world->setLight(sun, {.intensity = math::Math::kPi, .direction = {-side * std::sin(math::Math::kPi / 3.0F), 0.0F, -0.5F}});
        EXPECT_LT(readLight(readScene(), kSize / 2, kSize / 2), 0.01F) << core::EnumNames<Space>::name(space);
    }
}

// A height that rises to the right by the tangent of 30 degrees tilts the normal 30 degrees to the left, so the sun from the left at 60 degrees meets it at 30 and the sun from the right not at all, and the opposite scale turns it to the right.
TEST_P(GpuRenderer3DTest, TiltsTheSurfaceAlongTheSlopeOfItsBumpMap) {
    constexpr int kSteps = 256;
    graphics::Image ramp(kSteps, 1);
    for (int x = 0; x < kSteps; ++x) {
        const float height = static_cast<float>(x) / static_cast<float>(kSteps - 1);
        ramp.setPixel(x, 0, {.r = height, .g = height, .b = height, .a = 1.0F});
    }

    const std::array<const graphics::Image*, 1> images{&ramp};
    const graphics::Texture layers = graphics3d::MapTexture3D::create(fixture->engine().getGraphics(), images);
    const graphics3d::Mesh3D wall = makeWall(true);
    for (const float side : {1.0F, -1.0F}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addWall(wall, {.bumpScale = side * 20.0F * std::tan(math::Math::kPi / 6.0F), .mapTexture = layers, .bumpMap = {.layer = 0}});
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = {side * std::sin(math::Math::kPi / 3.0F), 0.0F, -0.5F}});
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F * 0.866F, 0.02F) << side;
        world->setLight(sun, {.intensity = math::Math::kPi, .direction = {-side * std::sin(math::Math::kPi / 3.0F), 0.0F, -0.5F}});
        EXPECT_LT(readLight(readScene(), kSize / 2, kSize / 2), 0.01F) << side;
    }
}

// A sphere of half a meter whose displacement map moves its vertices half a meter outward shows the outline and the light of a sphere of one meter and casts its shadow.
TEST_P(GpuRenderer3DTest, DisplacesASphereIntoALargerOneWithItsShadow) {
    const graphics::Image white(1, 1, math::Color::white());
    const std::array<const graphics::Image*, 1> images{&white};
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture layers = graphics3d::MapTexture3D::create(graphics, images);
    const graphics3d::Mesh3D large = graphics3d::Mesh3D::create(graphics, graphics3d::Primitives3D::sphere({.radius = 1.0F}));
    graphics3d::Mesh3D small = graphics3d::Mesh3D::create(graphics, graphics3d::Primitives3D::sphere({.radius = 0.5F}));
    small.setBounds({{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}});

    // clang-format off
    const auto readSphere = [&](const graphics3d::Mesh3D& mesh, const graphics3d::Material3D::Options& options) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addLit(makeWall(true), math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
        static_cast<void>(world->add({.mesh = mesh, .materials = {graphics3d::Material3D::create(options)}}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.6F, -0.2F, -1.0F}.getNormalized(), .castsShadows = castsShadows()}));
        return readScene();
    };
    // clang-format on
    camera.position = {0.0F, 0.0F, 6.0F};
    const graphics::Image expected = readSphere(large, {.baseColor = math::Color::white(), .roughness = 1.0F});
    const graphics::Image displaced = readSphere(small, {.baseColor = math::Color::white(), .roughness = 1.0F, .displacementScale = 0.75F, .displacementBias = -0.25F, .mapTexture = layers, .displacementMap = {.layer = 0}});

    float largest = 0.0F;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            largest = std::max(largest, std::abs(expected.getPixel(x, y).g - displaced.getPixel(x, y).g));
        }
    }

    EXPECT_LE(largest, kTolerance);
}

// A clear coat of roughness 0.7 over a rough black plastic adds the 0.0417 that GGX reflects of a sun straight above at the 4 percent of its varnish, and takes that 4 percent from the 0.01 of the plastic.
TEST_P(GpuRenderer3DTest, LaysAClearCoatOverTheReflectionOfItsBase) {
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .clearcoat = 1.0F, .clearcoatRoughness = 0.7F})}}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.0417F + 0.01F * 0.96F, 0.006F);
}

// The highlight of a sun straight above a brushed metal stretches along its tangents, to the right of the wall, and up it once its rotation or the transform of the map of its direction turns by a right angle.
TEST_P(GpuRenderer3DTest, StretchesTheHighlightOfABrushedMetalAlongItsTangents) {
    struct Case {
        std::string_view name;
        float rotation = 0.0F;
        graphics3d::Material3D::Map map{};
        bool up = false;
    };

    // The map holds the direction across its image at full strength.
    graphics::Image across(1, 1);
    across.setPixel(0, 0, {.r = 1.0F, .g = 0.5F, .b = 1.0F, .a = 1.0F});
    const std::array<const graphics::Image*, 1> images{&across};
    const graphics::Texture layers = graphics3d::MapTexture3D::create(fixture->engine().getGraphics(), images);
    const graphics3d::Mesh3D wall = makeWall(true, true);
    constexpr int kAway = 16;
    constexpr float kRightAngle = math::Math::kPi * 0.5F;
    for (const Case& brushed : {Case{.name = "along the tangents"}, Case{.name = "turned", .rotation = kRightAngle, .up = true}, Case{.name = "along its map", .map = {.layer = 0}}, Case{.name = "along its turned map", .map = {.layer = 0, .transform = {.rotation = kRightAngle}}, .up = true}}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.baseColor = math::Color::white(), .metallic = 1.0F, .roughness = 0.35F, .anisotropy = 1.0F, .anisotropyRotation = brushed.rotation, .mapTexture = layers, .anisotropyMap = brushed.map})}}));
        static_cast<void>(world->addLight({.intensity = 0.5F, .direction = {0.0F, 0.0F, -1.0F}}));
        const graphics::Image image = readScene();
        const float right = readLight(image, kSize / 2 + kAway, kSize / 2);
        const float above = readLight(image, kSize / 2, kSize / 2 - kAway);
        EXPECT_GT(brushed.up ? above : right, 2.0F * (brushed.up ? right : above)) << brushed.name;
    }
}

// The fibers of a cloth glow in the color of its sheen where the eye grazes it, and leave the black surface that faces the eye nearly dark.
TEST_P(GpuRenderer3DTest, GlowsTheSheenOfAClothAtGrazingAngles) {
    const graphics3d::Material3D cloth = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .specular = 0.0F, .sheenColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}, .sheenRoughness = 0.3F});
    static_cast<void>(world->add({.mesh = makeSphere(1.0F), .materials = {cloth}}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    const graphics::Image image = readScene();

    // The sphere ends 0.968 meters from the middle of the view, seen from 4 meters.
    const math::Vec3 rim = camera.project({0.93F, 0.0F, 0.25F}, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    const math::Color grazed = image.getPixel(static_cast<int>(rim.x), static_cast<int>(rim.y)).getLinear();
    const math::Color faced = image.getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_GT(grazed.r, faced.r * 4.0F + 0.01F);
    EXPECT_NEAR(grazed.g, 0.0F, kLightTolerance);
}

// The thin film of a metal turns the color of its reflection with its thickness, as a soap bubble does.
TEST_P(GpuRenderer3DTest, TurnsTheColorOfAThinFilmWithItsThickness) {
    const graphics3d::Mesh3D wall = makeWall(true);
    std::vector<math::Color> colors;
    for (const float thickness : {250.0F, 400.0F}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.baseColor = kGray, .metallic = 1.0F, .roughness = 0.5F, .iridescence = 1.0F, .iridescenceThicknessMinimum = thickness, .iridescenceThicknessMaximum = thickness})}}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
        const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
        const float brightest = std::max({seen.r, seen.g, seen.b, 0.001F});
        colors.push_back({.r = seen.r / brightest, .g = seen.g / brightest, .b = seen.b / brightest, .a = 1.0F});
    }

    const float turned = std::max({std::abs(colors[0].r - colors[1].r), std::abs(colors[0].g - colors[1].g), std::abs(colors[0].b - colors[1].b)});
    EXPECT_GT(turned, 0.1F);
}

// The back of a wall with two sides takes the light that reaches it from the side the camera sees, as its front does.
TEST_P(GpuRenderer3DTest, LightsTheBackOfASurfaceOfTwoSidesAsItsFront) {
    const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .doubleSided = true});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {material}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F, kLightTolerance);
}

// The blue channel of the metallic and roughness texture scales the metallic share, the occlusion texture darkens the light that comes from every side, its diffuse light and the 1.23 percent of the sky that a rough plastic facing the eye reflects, and the emissive color shines without any light.
TEST_P(GpuRenderer3DTest, ReadsTheMetallicOcclusionAndEmissiveTexturesOfAMaterial) {
    const graphics3d::Mesh3D wall = makeWall(true);
    addWall(wall, {.metallic = 1.0F, .metallicRoughnessTexture = makeFlat({.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F})});
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F, kLightTolerance);

    world = std::make_shared<graphics3d::RenderWorld3D>();
    addWall(wall, {.occlusionTexture = makeFlat({.r = 0.5F, .g = 0.5F, .b = 0.5F, .a = 1.0F})});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), (0.214F + 0.0123F) * 0.5F, kLightTolerance);

    world = std::make_shared<graphics3d::RenderWorld3D>();
    addWall(wall, {.emissiveColor = kGray, .emissiveTexture = makeFlat(math::Color::white()), .emissiveStrength = 2.0F});
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.428F, kLightTolerance);
}

// A decal over the whole of a wall gives it the look of a wall whose own material holds the options and the textures of the decal, in its color, its metallic share, its roughness, its normals, its occlusion and its emission, and one that covers no color changes only the rest.
TEST_P(GpuRenderer3DTest, LaysADecalOverASurfaceAsTheMaterialOfTheSurfaceDoes) {
    using Decal = graphics3d::RenderWorld3D::DecalOptions;
    using Options = graphics3d::Material3D::Options;
    const math::Vec3 size{20.0F, 20.0F, 1.0F};
    const math::Color green{0.2F, 0.8F, 0.4F, 1.0F};
    const graphics::Texture painted = fixture->engine().getGraphics().createTexture(1, 1, green);
    const graphics::Texture tilted = makeFlat({.r = 0.75F, .g = 0.35F, .b = 0.9F, .a = 1.0F});
    const graphics::Texture orm = makeFlat({.r = 0.5F, .g = 0.4F, .b = 1.0F, .a = 1.0F});

    struct Case {
        std::string_view name;
        Decal decal;
        Options material;
    };

    const std::array<Case, 5> cases{{
        {"color and shares", {.size = size, .color = green, .metallic = 1.0F, .roughness = 0.4F}, {.baseColor = green, .metallic = 1.0F, .roughness = 0.4F}},
        {"base color texture", {.size = size, .baseColorTexture = painted}, {.baseColorTexture = painted, .roughness = 1.0F}},
        {"normal texture", {.size = size, .color = kGray, .normalTexture = tilted, .normalScale = 0.8F}, {.baseColor = kGray, .roughness = 1.0F, .normalTexture = tilted, .normalScale = 0.8F}},
        {"orm texture without color", {.size = size, .coversColor = false, .ormTexture = orm}, {.baseColor = kGray, .metallic = 1.0F, .roughness = 1.0F, .metallicRoughnessTexture = orm, .occlusionTexture = orm}},
        {"emission", {.size = size, .color = math::Color::black(), .emissiveColor = kGray, .emissiveStrength = 2.0F, .emissiveTexture = painted}, {.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = kGray, .emissiveTexture = painted, .emissiveStrength = 2.0F}},
    }};
    const graphics3d::Mesh3D wall = makeWall(true, true);
    // clang-format off
    const auto light = [this] {
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-0.4F, -0.3F, -1.0F}.getNormalized()}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 1.0F}));
    };
    // clang-format on
    for (const Case& each : cases) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create(each.material)}}));
        light();
        const graphics::Image expected = readScene();

        world = std::make_shared<graphics3d::RenderWorld3D>();
        addWall(wall, {});
        static_cast<void>(world->addDecal(each.decal));
        light();
        const test::ImageComparison::Result result = test::ImageComparison::compare(readScene(), expected, 3);
        EXPECT_EQ(result.differing, 0) << each.name << ", by " << result.largest;
    }
}

// A decal reaches the lit surfaces inside its box that face it, near enough to the camera and in one of its layers, by the share of its alpha and of its fades, and never an unlit surface.
TEST_P(GpuRenderer3DTest, ReachesOnlyTheLitSurfacesInsideTheBoxOfADecal) {
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const graphics3d::Material3D rough = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(true), .materials = {rough}});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    const graphics3d::DecalInstance3D decal = world->addDecal({});
    // clang-format off
    const auto readMiddle = [&](const graphics3d::RenderWorld3D::DecalOptions& options) {
        world->setDecal(decal, options);
        return readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    };
    const auto turned = [](float angle) { return math::Quat::fromAxisAngle(math::Vec3::up(), angle); };
    // clang-format on

    // The rough wall reflects 1.23 percent of the sky besides the light of its base color.
    const float sky = 0.0123F;
    const float gray = kGray.getLinear().r;
    world->setDecal(decal, {.color = green});
    const graphics::Image inside = readScene();
    EXPECT_NEAR(inside.getPixel(kSize / 2, kSize / 2).getLinear().r, sky, kLightTolerance);
    EXPECT_NEAR(inside.getPixel(2, 2).getLinear().r, gray + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.position = {0.0F, 0.0F, 2.0F}, .color = green}).r, gray + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.rotation = turned(math::Math::kPi), .color = green}).r, gray + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.rotation = turned(1.2F), .color = green, .maxAngle = 1.0F}).r, gray + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.rotation = turned(1.2F), .color = green, .maxAngle = 1.3F, .fadeAngle = 0.0F}).r, sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.color = green, .maxDistance = 3.0F}).r, gray + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.color = green, .maxDistance = 4.5F}).r, gray * 0.5F + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.color = {0.0F, 1.0F, 0.0F, 0.25F}}).r, gray * 0.75F + sky, kLightTolerance);

    world->setLayers(wall, 1);
    EXPECT_NEAR(readMiddle({.color = green, .layers = 2}).r, gray + sky, kLightTolerance);
    EXPECT_NEAR(readMiddle({.color = green, .layers = 0x80000001U}).r, sky, kLightTolerance);

    world = std::make_shared<graphics3d::RenderWorld3D>();
    addAt(makeWall(true), 0.0F, kGray);
    static_cast<void>(world->addDecal({.color = green}));
    EXPECT_NEAR(readScene().getPixel(kSize / 2, kSize / 2).getLinear().r, gray, kLightTolerance);
}

// The width of a decal runs along its x axis and its height along its y axis with the top of its textures up, its region picks one picture of a sheet without the colors of the pictures next to it, a decal of a higher order lies over the others and among decals of one order the last one does.
TEST_P(GpuRenderer3DTest, PlacesThePictureOfADecalAndStacksDecalsByTheirOrder) {
    addWall(makeWall(true), {});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    graphics::Image sheet(2, 2, math::Color{1.0F, 0.0F, 0.0F, 1.0F});
    sheet.setPixel(1, 0, {0.0F, 1.0F, 0.0F, 1.0F});
    sheet.setPixel(0, 1, {0.0F, 0.0F, 1.0F, 1.0F});
    sheet.setPixel(1, 1, {1.0F, 1.0F, 1.0F, 1.0F});
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(sheet, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    // clang-format off
    const auto readAt = [this, destination](const graphics::Image& image, float x, float y) {
        const math::Vec3 place = camera.project({x, y, 0.0F}, destination);
        return image.getPixel(static_cast<int>(place.x), static_cast<int>(place.y)).getLinear();
    };
    // clang-format on

    const graphics3d::DecalInstance3D whole = world->addDecal({.size = {2.0F, 2.0F, 1.0F}, .baseColorTexture = texture});
    const graphics::Image pictures = readScene();
    const math::Color topLeft = readAt(pictures, -0.6F, 0.6F);
    EXPECT_GT(topLeft.r, 0.9F);
    EXPECT_LT(topLeft.g, 0.05F);
    const math::Color topRight = readAt(pictures, 0.6F, 0.6F);
    EXPECT_GT(topRight.g, 0.9F);
    EXPECT_LT(topRight.r, 0.05F);
    const math::Color bottomLeft = readAt(pictures, -0.6F, -0.6F);
    EXPECT_GT(bottomLeft.b, 0.9F);
    EXPECT_LT(bottomLeft.g, 0.05F);

    world->setDecal(whole, {.size = {2.0F, 2.0F, 1.0F}, .baseColorTexture = texture, .region = {0.5F, 0.0F, 0.5F, 0.5F}, .order = 1});
    const graphics::Image picked = readScene();
    for (const math::Vec2 place : {math::Vec2{-0.9F, 0.9F}, math::Vec2{0.0F, 0.0F}, math::Vec2{0.9F, -0.9F}}) {
        const math::Color color = readAt(picked, place.x, place.y);
        EXPECT_GT(color.g, 0.9F) << place.x;
        EXPECT_LT(color.r, 0.05F) << place.x;
        EXPECT_LT(color.b, 0.05F) << place.x;
    }

    // The decals added later lie below the first one while its order is higher, and over it once the orders are the same.
    static_cast<void>(world->addDecal({.color = {0.0F, 0.0F, 1.0F, 1.0F}}));
    EXPECT_GT(readAt(readScene(), 0.0F, 0.0F).g, 0.9F);
    world->setDecal(whole, {.size = {2.0F, 2.0F, 1.0F}, .baseColorTexture = texture, .region = {0.5F, 0.0F, 0.5F, 0.5F}});
    const math::Color over = readAt(readScene(), 0.0F, 0.0F);
    EXPECT_GT(over.b, 0.9F);
    EXPECT_LT(over.g, 0.05F);
}

// A smooth metal reflects the ambient and hemisphere lights as a sky of their colors, which gives a surface that faces it their illuminance, so a gray metal facing the eye reflects the 0.216 of a sky of radiance 1 that the reflection of GGX gives it, integrated over the hemisphere, and a floor of it seen from above reflects the sky of a hemisphere light and none of its ground.
TEST_P(GpuRenderer3DTest, ReflectsTheAmbientAndHemisphereLightsAsASkyOfTheirColors) {
    const graphics3d::Mesh3D wall = makeWall(true);
    const graphics3d::Material3D metal = graphics3d::Material3D::create({.baseColor = kGray, .metallic = 1.0F, .roughness = 0.0F});
    static_cast<void>(world->add({.mesh = wall, .materials = {metal}}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 0.216F, kLightTolerance);

    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->add({.mesh = wall, .materials = {metal}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}, .groundColor = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}, .intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}}));
    camera.position = {0.0F, 4.0F, 0.001F};
    camera.fieldOfView = 0.2F;
    camera.lookAt({});
    const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(seen.r, 0.216F, kLightTolerance);
    EXPECT_NEAR(seen.b, 0.0F, kLightTolerance);
}

// A white metal under a sky of radiance 0.5 reflects all of it at every roughness, since its reflection gives back the light that one bounce between its microfacets loses, and the occlusion of 0.5 of a point holds back half of the reflection of a rough metal and only 27.5 percent of the reflection of a mirror, which takes the sky from one direction.
TEST_P(GpuRenderer3DTest, KeepsTheEnergyOfRoughReflectionsAndOccludesTheReflectionOfAMirrorLess) {
    const graphics3d::Mesh3D wall = makeWall(true);
    // clang-format off
    const auto readMetal = [&](float roughness, float occlusion) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Material3D metal = graphics3d::Material3D::create({.baseColor = math::Color::white(), .metallic = 1.0F, .roughness = roughness, .occlusionTexture = makeFlat({.r = occlusion, .g = occlusion, .b = occlusion, .a = 1.0F})});
        static_cast<void>(world->add({.mesh = wall, .materials = {metal}}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi * 0.5F}));
        return readLight(readScene(), kSize / 2, kSize / 2);
    };
    // clang-format on

    EXPECT_NEAR(readMetal(0.0F, 1.0F), 0.5F, kLightTolerance);
    EXPECT_NEAR(readMetal(0.5F, 1.0F), 0.5F, kLightTolerance);
    EXPECT_NEAR(readMetal(1.0F, 1.0F), 0.5F, kLightTolerance);
    EXPECT_NEAR(readMetal(1.0F, 0.5F), 0.25F, kLightTolerance);
    EXPECT_NEAR(readMetal(0.0F, 0.5F), 0.5F * (std::sqrt(1.5F) - 0.5F), kLightTolerance);
}

// A white wall that the sun lights from behind stays dark in front without subsurface scattering, and with it the light passes through its thickness of 5 millimeters toward the eye, red the most and blue the least, since red light wanders farthest under the surface.
TEST_P(GpuRenderer3DTest, LetsTheLightBehindASurfacePassThroughItsSubsurface) {
    const graphics3d::Mesh3D wall = makeWall(true);
    // clang-format off
    const auto readWall = [&](float subsurface) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = math::Color::white(), .roughness = 1.0F, .thickness = 0.005F, .subsurface = subsurface, .subsurfaceRadius = 0.01F});
        static_cast<void>(world->add({.mesh = wall, .materials = {material}}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, 1.0F}}));
        return readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    };
    // clang-format on

    const math::Color plain = readWall(0.0F);
    EXPECT_NEAR(plain.r, 0.0F, kLightTolerance);
    EXPECT_NEAR(plain.b, 0.0F, kLightTolerance);

    const math::Color scattered = readWall(1.0F);
    EXPECT_GT(scattered.r, 0.05F);
    EXPECT_GT(scattered.r, scattered.g);
    EXPECT_GT(scattered.g, scattered.b);
}

// A smooth metal reflects the environment of its material in place of the environment of its world, so a gray metal facing the eye reflects the 0.216 of the blue sky of radiance 1 of its material and nothing of the red sky of its world.
TEST_P(GpuRenderer3DTest, ReflectsTheEnvironmentOfItsMaterialInPlaceOfTheEnvironmentOfItsWorld) {
    const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.filter || !halves.mipmaps) {
        GTEST_SKIP() << "The device draws, filters or makes the mip levels of no images of half floats, so it bakes no environments.";
    }

    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}, .resolution = 16}));
    const lighting3d::Environment3D blue = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}, .resolution = 16});
    const graphics3d::Material3D metal = graphics3d::Material3D::create({.baseColor = kGray, .metallic = 1.0F, .roughness = 0.0F, .reflectionEnvironment = blue});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {metal}}));
    const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(seen.b, 0.216F, kLightTolerance);
    EXPECT_NEAR(seen.r, 0.0F, kLightTolerance);
}

// A mirror inside a room shows the wall where the box of its probe says that it stands, which moves with the eye along the mirror, while a probe without the box projection shows what its capture saw along the same direction. The mirror lies in a layer that the capture leaves out.
TEST_P(GpuRenderer3DTest, MirrorsTheWallsOfARoomWhereTheBoxOfItsProbePutsThem) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    // The wall behind the camera is red up to 1.4 meters from its middle and green past them, so the ray of a point of the mirror 0.8 meters from its middle, which leaves along (0.8, 0, 3), meets it 1.87 meters from its middle, and the same direction from the middle of the room meets it at 1.07 meters.
    const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi);
    for (const auto& [x, color] : {std::pair{-8.6F, math::Color::fromHex(0xFFFF0000U)}, std::pair{11.4F, math::Color::fromHex(0xFF00FF00U)}}) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color});
        static_cast<void>(world->add({.mesh = makeWall(false), .materials = {material}, .transform = math::Mat4::compose({x, 0.0F, 4.0F}, turned, {1.0F, 1.0F, 1.0F})}));
    }

    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.metallic = 1.0F, .roughness = 0.0F})}, .layers = 2}));
    camera.position = {0.0F, 0.0F, 3.0F};
    const math::Vec3 place = camera.project({0.8F, 0.0F, 0.0F}, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});

    lighting3d::ReflectionProbe3D options{.size = {8.0F, 8.0F, 8.0F}, .blendDistance = 0.5F, .captureLayers = 1};
    const graphics3d::ReflectionProbeInstance3D probe = world->addReflectionProbe(options);
    const graphics::Image boxed = readScene();
    const math::Color middle = boxed.getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_GT(middle.r, 0.95F);
    EXPECT_LT(middle.g, 0.05F);
    const math::Color side = boxed.getPixel(static_cast<int>(place.x), static_cast<int>(place.y)).getLinear();
    EXPECT_GT(side.g, 0.95F);
    EXPECT_LT(side.r, 0.05F);

    options.boxProjection = false;
    world->setReflectionProbe(probe, options);
    const math::Color distant = readScene().getPixel(static_cast<int>(place.x), static_cast<int>(place.y)).getLinear();
    EXPECT_GT(distant.r, 0.95F);
    EXPECT_LT(distant.g, 0.05F);
}

// The share of a probe is whole inside its box, shrinks to nothing over its blend distance outside it and leaves the rest to the sky, a probe of a higher priority comes before the others, its intensity scales it, and only the instances of its layers take it.
TEST_P(GpuRenderer3DTest, BlendsReflectionProbesIntoEachOtherAndIntoTheSky) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    // clang-format off
    const auto makeSky = [](const math::Color& color) {
        return lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = color, .resolution = 16});
    };
    // clang-format on
    world->setEnvironment(makeSky({.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}));
    const graphics3d::MeshInstance3D mirror = world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.metallic = 1.0F, .roughness = 0.0F})}});
    lighting3d::ReflectionProbe3D options{.size = {1.4F, 2.0F, 2.0F}, .blendDistance = 0.5F, .environment = makeSky({.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F})};
    const graphics3d::ReflectionProbeInstance3D red = world->addReflectionProbe(options);
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const float step = 1.0F / (camera.project({1.0F, 0.0F, 0.0F}, destination).x - camera.project({0.0F, 0.0F, 0.0F}, destination).x);
    // clang-format off
    const auto readAt = [](const graphics::Image& image, int pixels) { return image.getPixel(kSize / 2 + pixels, kSize / 2).getLinear(); };
    // clang-format on

    const graphics::Image blended = readScene();
    EXPECT_NEAR(readAt(blended, 0).r, 1.0F, 0.03F);
    EXPECT_NEAR(readAt(blended, 0).b, 0.0F, 0.03F);
    const int halfway = static_cast<int>(0.95F / step);
    const float share = 1.0F - ((static_cast<float>(halfway) + 0.5F) * step - 0.7F) / 0.5F;
    EXPECT_NEAR(readAt(blended, static_cast<int>(0.65F / step)).r, 1.0F, 0.03F);
    EXPECT_NEAR(readAt(blended, halfway).r, share, 0.04F);
    EXPECT_NEAR(readAt(blended, halfway).b, 1.0F - share, 0.04F);
    EXPECT_NEAR(readAt(blended, static_cast<int>(1.3F / step)).b, 1.0F, 0.03F);

    // A larger probe gives its share after the smaller one, until its priority puts it first.
    lighting3d::ReflectionProbe3D wide{.size = {6.0F, 6.0F, 6.0F}, .blendDistance = 0.5F, .intensity = 0.5F, .environment = makeSky({.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F})};
    const graphics3d::ReflectionProbeInstance3D green = world->addReflectionProbe(wide);
    const graphics::Image behind = readScene();
    EXPECT_NEAR(readAt(behind, 0).r, 1.0F, 0.03F);
    EXPECT_NEAR(readAt(behind, static_cast<int>(1.3F / step)).g, 0.5F, 0.03F);
    wide.priority = 1;
    world->setReflectionProbe(green, wide);
    EXPECT_NEAR(readAt(readScene(), 0).g, 0.5F, 0.03F);

    world->removeReflectionProbe(green);
    world->setLayers(mirror, 1);
    options.layers = 0x80000002U;
    world->setReflectionProbe(red, options);
    EXPECT_NEAR(readAt(readScene(), 0).b, 1.0F, 0.03F);
    options.layers = 0x80000001U;
    world->setReflectionProbe(red, options);
    EXPECT_NEAR(readAt(readScene(), 0).r, 1.0F, 0.03F);
}

// A probe around everything that shows the sky of the world, turned and dimmed as the world shows it, gives spheres of every roughness the reflections that the sky itself gives them.
TEST_P(GpuRenderer3DTest, MirrorsAnEnvironmentThroughAProbeAsTheWorldDoes) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    for (const auto& [x, y, roughness] : {std::tuple{-0.8F, 0.8F, 0.0F}, std::tuple{0.8F, 0.8F, 0.3F}, std::tuple{-0.8F, -0.8F, 0.6F}, std::tuple{0.8F, -0.8F, 1.0F}}) {
        const graphics3d::Material3D metal = graphics3d::Material3D::create({.metallic = 1.0F, .roughness = roughness});
        static_cast<void>(world->add({.mesh = makeSphere(0.7F), .materials = {metal}, .transform = math::Mat4::compose({x, y, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    lighting3d::Environment3D::Options sky{.sky = lighting3d::Environment3D::Sky::Studio, .resolution = 128};
    sky.rotation = math::Quat::fromAxisAngle(math::Vec3{1.0F, 1.0F, 0.0F}.getNormalized(), 0.8F);
    sky.reflectionIntensity = 0.5F;
    world->setEnvironment(lighting3d::Environment3D::create(sky));
    const graphics::Image expected = readScene();

    static_cast<void>(world->addReflectionProbe({.size = {40.0F, 40.0F, 40.0F}, .boxProjection = false, .environment = lighting3d::Environment3D::create(sky)}));
    sky.reflectionIntensity = 0.0F;
    world->setEnvironment(lighting3d::Environment3D::create(sky));
    const test::ImageComparison::Result result = test::ImageComparison::compare(readScene(), expected, 12);
    EXPECT_LE(result.differing, kSize * kSize / 100) << "by " << result.largest;
}

// A smooth metal mirrors the sky of the moment after the world took another one and after its options changed, by the sky itself and through a probe that captured the sky before, and still water mirrors it through a view of its own.
TEST_P(GpuRenderer3DTest, MirrorsTheSkyThatTookThePlaceOfAnother) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    enum class Mirror : std::uint8_t { Sky, Probe, Water };
    // clang-format off
    const auto makeSky = [](const math::Color& color) {
        return lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = color, .resolution = 16});
    };
    // clang-format on
    const math::Color red{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    const math::Color green{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    const math::Color blue{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F};
    for (const auto& [mirror, name] : {std::pair{Mirror::Sky, "the sky itself"}, std::pair{Mirror::Probe, "a probe"}, std::pair{Mirror::Water, "water"}}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setEnvironment(makeSky(red));
        if (mirror == Mirror::Water) {
            graphics3d::Material3D sea = addSea(4, 40.0F);
            sea.set("water_color", std::array{0.0F, 0.0F, 0.0F, 1.0F});
            sea.set("water_foam", std::array{1.0F, 1.0F, 1.0F, 10.0F});
            sea.set("water_surface", std::array{0.0F, 0.0F, 1.0F, 0.0F});
            const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
            water->setReflections(graphics3d::Water3D::Reflections::Planar);
            camera.clear = graphics3d::Camera3D::Clear::Environment;
            camera.position = {0.0F, 1.0F, 6.0F};
            camera.lookAt({0.0F, 0.0F, 0.0F});
        } else {
            static_cast<void>(world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.metallic = 1.0F, .roughness = 0.0F})}, .layers = 2}));
        }

        if (mirror == Mirror::Probe) {
            static_cast<void>(world->addReflectionProbe({.size = {40.0F, 40.0F, 40.0F}, .boxProjection = false, .resolution = 16, .facesPerFrame = 6, .captureLayers = 1}));
        }

        // The faces of a probe draw after the views of a frame, and their light lands in the next one.
        const int frames = mirror == Mirror::Probe ? 3 : 1;
        const math::Color before = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
        EXPECT_GT(before.r, 0.05F) << name;

        lighting3d::Environment3D next = makeSky(green);
        world->setEnvironment(next);
        const math::Color swapped = readScene({}, frames).getPixel(kSize / 2, kSize / 2).getLinear();
        EXPECT_NEAR(swapped.g, before.r, kLightTolerance) << name;
        EXPECT_NEAR(swapped.r, 0.0F, kLightTolerance) << name;

        lighting3d::Environment3D::Options options = next.getOptions();
        options.color = blue;
        next.setOptions(options);
        const math::Color changed = readScene({}, frames).getPixel(kSize / 2, kSize / 2).getLinear();
        EXPECT_NEAR(changed.b, before.r, kLightTolerance) << name;
        EXPECT_NEAR(changed.g, 0.0F, kLightTolerance) << name;
    }
}

// The reflection of a sky that its shader turns with the time turns with it, and stands still under a light interval of 0.
TEST_P(GpuRenderer3DTest, MirrorsTheSkyOfAShaderAsTheTimeTurnsIt) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    std::array<float, 24> colors{};
    for (std::size_t face = 0; face < lighting3d::Environment3D::kDebugColors.size(); ++face) {
        const math::Color color = math::Color::fromHex(lighting3d::Environment3D::kDebugColors[face]).getLinear();
        std::ranges::copy(std::array<float, 4>{color.r, color.g, color.b, 1.0F}, colors.begin() + static_cast<std::ptrdiff_t>(face * 4));
    }

    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getSkyFacesShader());
    lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Shader, .shader = shader, .resolution = 64});
    sky.set("face_colors", colors);
    sky.set("brightness", std::array<float, 4>{1.0F, 0.0F, 0.0F, 0.0F});
    sky.set("spin", std::array<float, 1>{1.0F});
    static_cast<void>(world->add({.mesh = makeSphere(1.2F), .materials = {graphics3d::Material3D::create({.metallic = 1.0F, .roughness = 0.0F})}}));
    world->setEnvironment(sky);
    const graphics::Image start = readScene();
    EXPECT_GT(countDiffering(start, readScene({}, 90)), kSize * kSize / 20);

    lighting3d::Environment3D::Options options = sky.getOptions();
    options.lightInterval = 0.0F;
    sky.setOptions(options);
    const graphics::Image still = readScene({}, 40);
    EXPECT_EQ(countDiffering(still, readScene({}, 90)), 0);
}

// A grid of light probes between a wall of green light on its right and a red sky on its left gives a ball inside its box the light of both, from the side each comes from, although the box is turned. Each half of the surroundings gives a surface that faces it all of its light, one that turns away none, and one between them its share by the sine of the angle.
TEST_P(GpuRenderer3DTest, LightsABallByTheWallsThatAGridOfLightProbesCaptured) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    lighting3d::Environment3D::Options sky{.color = math::Color::fromHex(0xFFFF0000U), .resolution = 16};
    sky.reflectionIntensity = 0.0F;
    world->setEnvironment(lighting3d::Environment3D::create(sky));

    // The wall is wide enough to fill the half of the surroundings on its side, and only the captures see it from inside the grid.
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF00FF00U)});
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {glow}, .transform = math::Mat4::compose({4.0F, 0.0F, 0.0F}, math::Quat::identity(), {0.1F, 400.0F, 400.0F})}));
    const graphics3d::Material3D matte = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .specular = 0.0F});
    static_cast<void>(world->add({.mesh = makeSphere(0.7F), .materials = {matte}, .layers = 2}));

    const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3{1.0F, 2.0F, 0.5F}.getNormalized(), 0.7F);
    static_cast<void>(world->addLightProbeGrid({.rotation = turned, .size = {2.0F, 2.0F, 2.0F}, .counts = {2, 2, 2}, .resolution = 16, .bounces = 1, .captureLayers = 1, .farPlane = 1000.0F}));
    const graphics::Image image = readScene();

    const float albedo = kGray.getLinear().r;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const float side : {-0.6F, 0.0F, 0.6F}) {
        const math::Vec3 normal{side, 0.0F, std::sqrt(1.0F - side * side)};
        const math::Vec3 place = camera.project(normal * 0.7F, destination);
        const math::Color light = image.getPixel(static_cast<int>(place.x), static_cast<int>(place.y)).getLinear();
        EXPECT_NEAR(light.r, albedo * (1.0F - side) * 0.5F, kLightTolerance) << "facing " << side;
        EXPECT_NEAR(light.g, albedo * (1.0F + side) * 0.5F, kLightTolerance) << "facing " << side;
    }
}

// Baked probes, red on the left of a box and green on its right, light a wall through the box with the blend of the probes around each place, share the wall with the blue sky over the blend distance outside the box, leave it to the sky past that distance, and reach no surface of other layers.
TEST_P(GpuRenderer3DTest, BlendsTheLightOfBakedProbesAcrossTheirGridAndIntoTheSky) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    lighting3d::Environment3D::Options sky{.color = math::Color::fromHex(0xFF0000FFU), .resolution = 16};
    sky.reflectionIntensity = 0.0F;
    world->setEnvironment(lighting3d::Environment3D::create(sky));
    const graphics3d::Material3D matte = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .specular = 0.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {matte}, .layers = 1}));

    // The harmonics of light of radiance 1 from every side hold it in the first of them alone.
    const float even = std::sqrt(4.0F * math::Math::kPi);
    lighting3d::LightProbes3D::Options baked{.counts = {2, 2, 2}};
    for (int probe = 0; probe < 8; ++probe) {
        lighting3d::LightHarmonics3D harmonics;
        harmonics.colors[0] = probe % 2 == 0 ? math::Vec3{even, 0.0F, 0.0F} : math::Vec3{0.0F, even, 0.0F};
        baked.harmonics.push_back(harmonics);
    }

    lighting3d::LightProbeGrid3D options{.size = {2.0F, 2.0F, 2.0F}, .blendDistance = 0.5F, .probes = lighting3d::LightProbes3D(baked)};
    const graphics3d::LightProbeGridInstance3D grid = world->addLightProbeGrid(options);
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    // clang-format off
    const auto expectLight = [&](const graphics::Image& image, float across, math::Vec3 expected) {
        const math::Vec3 place = camera.project({across, 0.0F, 0.0F}, destination);
        const math::Color light = image.getPixel(static_cast<int>(place.x), static_cast<int>(place.y)).getLinear();
        const float albedo = kGray.getLinear().r;
        EXPECT_NEAR(light.r, expected.x * albedo, kLightTolerance) << "at " << across;
        EXPECT_NEAR(light.g, expected.y * albedo, kLightTolerance) << "at " << across;
        EXPECT_NEAR(light.b, expected.z * albedo, kLightTolerance) << "at " << across;
    };
    // clang-format on

    const graphics::Image blended = readScene();
    expectLight(blended, -0.5F, {0.75F, 0.25F, 0.0F});
    expectLight(blended, 0.0F, {0.5F, 0.5F, 0.0F});
    expectLight(blended, 0.5F, {0.25F, 0.75F, 0.0F});
    expectLight(blended, 1.25F, {0.0F, 0.5F, 0.5F});
    expectLight(blended, 1.8F, {0.0F, 0.0F, 1.0F});

    options.layers = 2;
    world->setLightProbeGrid(grid, options);
    expectLight(readScene(), 0.0F, {0.0F, 0.0F, 1.0F});
}

// A floor seen from above and the side, under a cube that floats a meter over it: the sun straight above, through each count of cascades, a spot light straight above and a point light straight above leave the floor under the cube dark and light the floor beside it as fully as a floor without the cube, so no surface shadows itself.
TEST_P(GpuRenderer3DTest, CastsTheShadowsOfTheSunAndOfSpotLights) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D floor = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData);
    addLit(floor, math::Mat4::identity());
    addLit(makeCube(1.0F), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({-2.0F, 0.0F, 1.5F}, destination);
    const auto readAt = [](const graphics::Image& image, math::Vec3 point) { return readLight(image, static_cast<int>(point.x), static_cast<int>(point.y)); };

    for (const int cascades : {1, 4}) {
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = cascades});
        const graphics::Image image = readScene();
        EXPECT_LT(readAt(image, under), 0.01F) << cascades << " cascades";
        EXPECT_NEAR(readAt(image, beside), 0.216F, kLightTolerance) << cascades << " cascades";
        world->removeLight(sun);
    }

    for (const lighting3d::Light3D::Type type : {lighting3d::Light3D::Type::Spot, lighting3d::Light3D::Type::Point}) {
        const graphics3d::LightInstance3D lamp = world->addLight({.type = type, .intensity = 32.0F * math::Math::kPi, .position = {0.0F, 4.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F, .castsShadows = true});
        const graphics::Image image = readScene();
        EXPECT_LT(readAt(image, under), 0.01F) << static_cast<int>(type);
        EXPECT_GT(readAt(image, beside), 0.05F) << static_cast<int>(type);
        world->removeLight(lamp);
    }
}

// The floor under a cube that floats over it, under the sun straight above and a spot light straight above: a shadow of intensity 1 keeps the floor dark, one of 0.5 lets half of the light that reaches the floor without the shadow through, and one of 0 lets all of it through.
TEST_P(GpuRenderer3DTest, HoldsBackTheLightOfEachShadowByItsIntensity) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    addLit(makeCube(1.0F), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const auto readUnder = [&]() { return readLight(readScene(), static_cast<int>(under.x), static_cast<int>(under.y)); };

    const std::array<lighting3d::Light3D, 2> lights{{
        {.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}},
        {.type = lighting3d::Light3D::Type::Spot, .intensity = 32.0F * math::Math::kPi, .position = {0.0F, 4.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F},
    }};
    for (const lighting3d::Light3D& options : lights) {
        const graphics3d::LightInstance3D light = world->addLight(options);
        const float unshadowed = readUnder();
        ASSERT_GT(unshadowed, 0.05F) << static_cast<int>(options.type);
        lighting3d::Light3D casting = options;
        casting.castsShadows = true;
        world->setLight(light, casting);
        EXPECT_LT(readUnder(), 0.01F) << static_cast<int>(options.type);
        for (const float intensity : {0.5F, 0.0F}) {
            lighting3d::Light3D softened = world->getLight(light);
            softened.shadowIntensity = intensity;
            world->setLight(light, softened);
            EXPECT_NEAR(readUnder(), unshadowed * (1.0F - intensity), kLightTolerance + 0.03F * unshadowed) << static_cast<int>(options.type) << " at " << intensity;
        }

        world->removeLight(light);
    }
}

// A floor that receives no shadows takes the whole light of the sun under a cube that floats over it, whichever way the sun casts its shadows, and turns dark there once it receives them.
TEST_P(GpuRenderer3DTest, KeepsShadowsOffAnInstanceThatReceivesNone) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::MeshInstance3D floor = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), .materials = {graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F})}});
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}), {.shadowVolume = true}), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    const auto readUnder = [&]() { return readLight(readScene(), static_cast<int>(under.x), static_cast<int>(under.y)); };

    lighting3d::Light3D sun{.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}};
    const graphics3d::LightInstance3D light = world->addLight(sun);
    const float unshadowed = readUnder();
    ASSERT_GT(unshadowed, 0.05F);
    sun.castsShadows = true;
    for (const lighting3d::Light3D::ShadowMethod method : {lighting3d::Light3D::ShadowMethod::Map, lighting3d::Light3D::ShadowMethod::Volume, lighting3d::Light3D::ShadowMethod::Planar}) {
        sun.shadowMethod = method;
        world->setLight(light, sun);
        const std::string_view name = core::EnumNames<lighting3d::Light3D::ShadowMethod>::name(method);
        world->setReceivesShadows(floor, false);
        EXPECT_NEAR(readUnder(), unshadowed, kLightTolerance) << name;
        world->setReceivesShadows(floor, true);
        EXPECT_LT(readUnder(), 0.01F) << name;
    }
}

// The sun straight above throws the shadow of a long beam along the view, through the three cascades of its shadows. The ground under the beam stays dark and the ground beside it lit at every distance, in the middle of each cascade and where it blends into the next one, whether a small share of it blends or half of it.
TEST_P(GpuRenderer3DTest, BlendsThreeCascadesWithoutAGapInAShadow) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    graphics3d::MeshData3D floorData;
    floorData.positions = {{-60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, -60.0F}, {-60.0F, 0.0F, -60.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {graphics3d::Material3D::create()}, .transform = math::Mat4::compose({0.0F, 1.0F, -20.0F}, math::Quat::identity(), {2.0F, 0.2F, 60.0F}), .shadowOnly = true}));
    camera.position = {0.0F, 6.0F, 8.0F};
    camera.lookAt({0.0F, 0.0F, -12.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const graphics3d::LightInstance3D light = world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}});
    const graphics::Image plain = readScene();
    for (const float blend : {0.0F, 0.1F, 0.5F}) {
        world->setLight(light, {.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = 3, .shadowDistance = 45.0F, .shadowCascadeSplit = 0.25F, .shadowCascadeBlend = blend});
        const graphics::Image image = readScene();
        for (float ahead = 0.0F; ahead > -26.0F; ahead -= 0.5F) {
            const math::Vec3 under = camera.project({0.0F, 0.0F, ahead}, destination);
            const math::Vec3 beside = camera.project({2.5F, 0.0F, ahead}, destination);
            EXPECT_LT(readLight(image, static_cast<int>(under.x), static_cast<int>(under.y)), 0.02F) << "under the beam at " << ahead << " with a blend of " << blend;
            EXPECT_NEAR(readLight(image, static_cast<int>(beside.x), static_cast<int>(beside.y)), readLight(plain, static_cast<int>(beside.x), static_cast<int>(beside.y)), kLightTolerance) << "beside the beam at " << ahead << " with a blend of " << blend;
        }
    }
}

// A low plate keeps the whole middle of a floor from the sun straight above, and a high plate covers half of it, so the texels at the edge of the high plate mix two depths, whose spread lets some light leak through the variance filter onto the floor. The leak shrinks as its reduction grows and is gone at the strongest one.
TEST_P(GpuRenderer3DTest, CutsTheLightThatLeaksBehindStackedCasters) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    for (const math::Vec3 place : {math::Vec3{0.0F, 0.5F, 0.0F}, math::Vec3{3.0F, 4.0F, 0.0F}}) {
        static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {graphics3d::Material3D::create()}, .transform = math::Mat4::compose(place, math::Quat::identity(), {6.0F, 0.1F, 6.0F}), .shadowOnly = true}));
    }

    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    target = fixture->engine().getGraphics().createRenderTarget(kFilterSide, kFilterSide);
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kFilterSide), static_cast<float>(kFilterSide)};
    const math::Vec3 left = camera.project({-1.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 right = camera.project({1.0F, 0.0F, 0.0F}, destination);
    lighting3d::Light3D sun{.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = 1, .shadowFilter = lighting3d::Light3D::ShadowFilter::Vsm, .shadowBlur = lighting3d::Light3D::kMaxShadowBlur};
    const graphics3d::LightInstance3D light = world->addLight(sun);
    // clang-format off
    const auto findLeak = [&](float reduction) {
        sun.shadowLeakReduction = reduction;
        world->setLight(light, sun);
        const graphics::Image image = readScene();
        float most = 0.0F;
        for (int x = static_cast<int>(left.x); x <= static_cast<int>(right.x); ++x) {
            most = std::max(most, readLight(image, x, static_cast<int>(left.y)));
        }
        return most;
    };
    // clang-format on

    const float whole = findLeak(0.0F);
    const float cut = findLeak(1.0F);
    EXPECT_GT(whole, cut + 0.02F);
    EXPECT_LT(findLeak(lighting3d::Light3D::kMaxShadowLeakReduction), 0.01F);
}

// A plate over a floor under the sun straight above, through the variance filter: a plate close to the floor keeps the whole light from the floor under it, and across the edge of the shadow of a higher one the light only grows, though the tile of the sun reaches over a hundred times as far as the plates stand.
TEST_P(GpuRenderer3DTest, KeepsTheVarianceFilterDarkUnderLowCastersAndSteadyAcrossEdges) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = 1, .shadowFilter = lighting3d::Light3D::ShadowFilter::Vsm, .shadowBlur = lighting3d::Light3D::kMaxShadowBlur}));

    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    target = fixture->engine().getGraphics().createRenderTarget(kFilterSide, kFilterSide);
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kFilterSide), static_cast<float>(kFilterSide)};
    const math::Vec3 middle = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 outside = camera.project({4.0F, 0.0F, 0.0F}, destination);
    const float lit = readLight(readScene(), static_cast<int>(middle.x), static_cast<int>(middle.y));

    for (const float height : {0.4F, 0.8F}) {
        const graphics3d::MeshInstance3D plate = world->add({.mesh = makeCube(1.0F), .materials = {graphics3d::Material3D::create()}, .transform = math::Mat4::compose({0.0F, height, 0.0F}, math::Quat::identity(), {4.0F, 0.05F, 4.0F}), .shadowOnly = true});
        const graphics::Image image = readScene();
        EXPECT_LT(readLight(image, static_cast<int>(middle.x), static_cast<int>(middle.y)), lit * 0.02F) << "under a plate " << height << " meters over the floor";

        float most = 0.0F;
        for (int x = static_cast<int>(middle.x); x <= static_cast<int>(outside.x); ++x) {
            const float light = readLight(image, x, static_cast<int>(middle.y));
            EXPECT_GT(light, most - lit * 0.05F) << "at the pixel " << x << " beside a plate " << height << " meters over the floor";
            most = std::max(most, light);
        }
        EXPECT_NEAR(most, lit, lit * 0.05F);
        world->remove(plate);
    }
}

// A square that faces down floats over a lit floor under the sun straight above, which sees only its back face: the faces that its material draws and its front faces cast nothing, while its back faces and both faces keep the floor under it dark.
TEST_P(GpuRenderer3DTest, CastsShadowsFromTheFacesThatTheMaterialNames) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    graphics3d::MeshData3D squareData;
    squareData.positions = {{-1.0F, 1.5F, -1.0F}, {1.0F, 1.5F, -1.0F}, {1.0F, 1.5F, 1.0F}, {-1.0F, 1.5F, 1.0F}};
    squareData.normals.assign(4, {0.0F, -1.0F, 0.0F});
    squareData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D square = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), squareData);
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);

    using Faces = graphics3d::Material3D::ShadowFaces;
    for (const Faces faces : {Faces::Auto, Faces::Front, Faces::Back, Faces::Both}) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .shadowFaces = faces});
        const graphics3d::MeshInstance3D placed = world->add({.mesh = square, .materials = {material}});
        const float seen = readLight(readScene(), static_cast<int>(under.x), static_cast<int>(under.y));
        if (faces == Faces::Back || faces == Faces::Both) {
            EXPECT_LT(seen, 0.01F) << static_cast<int>(faces);
        } else {
            EXPECT_NEAR(seen, 0.216F, kLightTolerance) << static_cast<int>(faces);
        }

        world->remove(placed);
    }
}

// A cube that is shadow only floats over a lit floor under the sun straight above: it keeps the floor under it dark, while no view draws it, so the floor behind where it would stand shows as lit as the floor beside it.
TEST_P(GpuRenderer3DTest, CastsTheShadowOfAShadowOnlyInstanceWithoutDrawingIt) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {red}, .transform = math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .shadowOnly = true}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 cube = camera.project({0.0F, 2.0F, 0.0F}, destination);
    const graphics::Image image = readScene();
    EXPECT_LT(readLight(image, static_cast<int>(under.x), static_cast<int>(under.y)), 0.01F);
    const math::Color behind = image.getPixel(static_cast<int>(cube.x), static_cast<int>(cube.y)).getLinear();
    EXPECT_NEAR(behind.g, 0.216F, kLightTolerance);
    EXPECT_NEAR(behind.r, behind.g, kLightTolerance);
}

// A closed cube that keeps a shadow volume floats over a lit floor under the sun straight above and under a spot light above it. Cast as a stencil volume and flattened onto the plane of the floor, its shadow keeps the floor under it dark and the floor beside it as lit as without the shadow, and half its intensity lets half the light through.
TEST_P(GpuRenderer3DTest, CastsHardShadowsThroughStencilVolumesAndOntoAPlane) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}), {.shadowVolume = true}), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({2.0F, 0.0F, 0.0F}, destination);
    const auto read = [&](math::Vec3 pixel) { return readLight(readScene(), static_cast<int>(pixel.x), static_cast<int>(pixel.y)); };

    using Method = lighting3d::Light3D::ShadowMethod;
    const std::array<lighting3d::Light3D, 2> lights{{
        {.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}},
        {.type = lighting3d::Light3D::Type::Spot, .intensity = 32.0F * math::Math::kPi, .position = {0.0F, 4.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F},
    }};
    for (const lighting3d::Light3D& options : lights) {
        const graphics3d::LightInstance3D light = world->addLight(options);
        const float unshadowed = read(under);
        const float aside = read(beside);
        ASSERT_GT(unshadowed, 0.05F) << static_cast<int>(options.type);
        for (const Method method : {Method::Volume, Method::Planar}) {
            lighting3d::Light3D casting = options;
            casting.castsShadows = true;
            casting.shadowMethod = method;
            world->setLight(light, casting);
            EXPECT_LT(read(under), 0.01F) << static_cast<int>(options.type) << " by " << static_cast<int>(method);
            EXPECT_NEAR(read(beside), aside, kLightTolerance) << static_cast<int>(options.type) << " by " << static_cast<int>(method);
            casting.shadowIntensity = 0.5F;
            world->setLight(light, casting);
            EXPECT_NEAR(read(under), unshadowed * 0.5F, kLightTolerance + 0.03F * unshadowed) << static_cast<int>(options.type) << " by " << static_cast<int>(method);
        }

        world->removeLight(light);
    }
}

// The light of a lamp behind a scattering body shines through it whatever shadow the body casts on its own front, by the volumes of the stencil as well.
TEST_P(GpuRenderer3DTest, LetsALampShineThroughABodyThatCastsAShadowVolume) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    const graphics3d::Mesh3D slab = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({.size = {6.0F, 6.0F, 0.2F}}), {.shadowVolume = true});
    static_cast<void>(world->add({.mesh = slab, .materials = {graphics3d::Material3D::create({.roughness = 1.0F, .specular = 0.0F, .subsurface = 1.0F, .subsurfaceRadius = 1.0F})}}));
    lighting3d::Light3D lamp{.type = lighting3d::Light3D::Type::Point, .intensity = 4.0F, .position = {0.0F, 0.0F, -2.0F}, .range = 100.0F};
    const graphics3d::LightInstance3D light = world->addLight(lamp);
    const float open = readLight(readScene(), kSize / 2, kSize / 2);
    ASSERT_GT(open, 0.05F);

    lamp.castsShadows = true;
    lamp.shadowMethod = lighting3d::Light3D::ShadowMethod::Volume;
    world->setLight(light, lamp);
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), open, kLightTolerance + 0.03F * open);
}

// A blended pane between the camera and a wall in the shadow of a volume shows its own light, as it does with nothing behind it, since the images of the shadows of the screen tell of the wall alone.
TEST_P(GpuRenderer3DTest, LightsABlendedSurfaceApartFromTheShadowBehindIt) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}, .castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Volume}));
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.baseColor = {.r = 0.5F, .g = 0.5F, .b = 0.5F, .a = 0.5F}, .roughness = 1.0F, .alphaMode = graphics3d::Material3D::AlphaMode::Blend});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glass}, .transform = math::Mat4::compose({0.0F, 0.0F, 2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const float alone = readLight(readScene(), kSize / 2, kSize / 2);
    ASSERT_GT(alone, 0.05F);

    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}), {.shadowVolume = true});
    static_cast<void>(world->add({.mesh = box, .materials = {graphics3d::Material3D::create({})}, .shadowOnly = true}));
    addLit(makeWall(true), math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    const graphics::Image image = readScene();
    EXPECT_NEAR(readLight(image, kSize / 2, kSize / 2), alone, kLightTolerance);
    EXPECT_GT(readLight(image, 2, kSize / 2), alone + 0.05F);
}

// A ball of clear glass floats over a lit floor under the sun straight above, with its focus at the floor. Without caustics its shadow is a little darker than the floor beside it, and with them the ball gathers the light it lets through into a spot under it brighter than the floor beside it, on the modern tier, while the portable tier keeps the plain shadow.
TEST_P(GpuRenderer3DTest, FocusesTheLightThatAGlassBallLetsThroughIntoACaustic) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    const graphics3d::Mesh3D ball = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::sphere({.radius = 0.8F, .widthSegments = 64, .heightSegments = 32}));
    graphics3d::Material3D::Options glass{.roughness = 0.0F, .transmission = 1.0F, .refraction = graphics3d::Material3D::Refraction::Sphere, .thickness = 1.6F};
    const graphics3d::MeshInstance3D placed = world->add({.mesh = ball, .materials = {graphics3d::Material3D::create(glass)}, .transform = math::Mat4::compose({0.0F, 1.6F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({3.0F, 0.0F, 0.0F}, destination);
    const auto read = [&](math::Vec3 pixel) { return readLight(readScene(), static_cast<int>(pixel.x), static_cast<int>(pixel.y)); };

    const float aside = read(beside);
    const float plain = read(under);
    ASSERT_GT(aside, 0.05F);
    EXPECT_LT(plain, aside);

    glass.caustics = true;
    world->setMaterials(placed, {graphics3d::Material3D::create(glass)});
    const float focused = read(under);
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (renderer.getTier() != graphics3d::Tier3D::Modern) {
        EXPECT_NEAR(focused, plain, kLightTolerance);
        return;
    }

    EXPECT_GT(focused, aside * 1.5F);
    EXPECT_NEAR(read(beside), aside, kLightTolerance);
}

// An opaque cube and a cube of red glass over a lit floor, under the sun with one and four cascades and under a spot light: the opaque cube keeps the floor under it dark, while the glass lets the light through its two faces, tinted by its base color, so the floor under it takes the red of the light it lets through and almost none of the green.
TEST_P(GpuRenderer3DTest, TintsTheShadowOfColoredGlassAndKeepsItLighterThanAnOpaqueOne) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D floor = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData);
    addLit(floor, math::Mat4::identity());
    addLit(makeCube(1.0F), math::Mat4::compose({-1.5F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.baseColor = {1.0F, 0.2F, 0.2F, 1.0F}, .roughness = 0.0F, .transmission = 1.0F});
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {glass}, .transform = math::Mat4::compose({1.5F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 underOpaque = camera.project({-1.5F, 0.0F, 0.0F}, destination);
    const math::Vec3 underGlass = camera.project({1.5F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({0.0F, 0.0F, 1.5F}, destination);
    const auto readAt = [](const graphics::Image& image, math::Vec3 point) { return image.getPixel(static_cast<int>(point.x), static_cast<int>(point.y)).getLinear(); };
    const float passed = 0.96F * math::Color{1.0F, 0.2F, 0.2F, 1.0F}.getLinear().g;

    std::vector<lighting3d::Light3D> lights;
    for (const int cascades : {1, 4}) {
        lights.push_back({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = cascades});
    }

    lights.push_back({.type = lighting3d::Light3D::Type::Spot, .intensity = 32.0F * math::Math::kPi, .position = {0.0F, 4.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F, .castsShadows = true});
    for (std::size_t index = 0; index < lights.size(); ++index) {
        const graphics3d::LightInstance3D light = world->addLight(lights[index]);
        const graphics::Image image = readScene();
        const math::Color lit = readAt(image, beside);
        const math::Color opaque = readAt(image, underOpaque);
        const math::Color tinted = readAt(image, underGlass);
        EXPECT_LT(opaque.r, 0.01F) << "Light " << index;
        EXPECT_GT(tinted.r, 0.5F * lit.r) << "Light " << index;
        EXPECT_GT(tinted.r, opaque.r + 0.04F) << "Light " << index;
        EXPECT_LT(tinted.g, std::max(passed * 4.0F, 0.1F) * lit.g) << "Light " << index;
        EXPECT_LT(tinted.g, 0.5F * tinted.r) << "Light " << index;
        world->removeLight(light);
    }
}

// An opaque cube and a cube of red glass over a lit floor, under the sun and under a spot light, as the texels of the shadow maps change from frame to frame: the first frame of every size keeps the floor under the opaque cube dark and the floor under the glass red, with the percentage-closer filter and with the variance filter, so no frame shows the light through a shadow that waits for its map.
TEST_P(GpuRenderer3DTest, KeepsTheShadowsWhileTheTexelsOfTheirMapsChange) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    addLit(makeCube(1.0F), math::Mat4::compose({-1.5F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.baseColor = {1.0F, 0.2F, 0.2F, 1.0F}, .roughness = 0.0F, .transmission = 1.0F});
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {glass}, .transform = math::Mat4::compose({1.5F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 underOpaque = camera.project({-1.5F, 0.0F, 0.0F}, destination);
    const math::Vec3 underGlass = camera.project({1.5F, 0.0F, 0.0F}, destination);
    const auto readAt = [](const graphics::Image& image, math::Vec3 point) { return image.getPixel(static_cast<int>(point.x), static_cast<int>(point.y)).getLinear(); };

    auto& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    const std::array<lighting3d::Light3D, 2> lights{{
        {.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true},
        {.type = lighting3d::Light3D::Type::Spot, .intensity = 32.0F * math::Math::kPi, .position = {0.0F, 4.0F, 0.0F}, .range = 100.0F, .outerConeAngle = 1.2F, .castsShadows = true},
    }};
    for (const lighting3d::Light3D::ShadowFilter filter : {lighting3d::Light3D::ShadowFilter::Pcf, lighting3d::Light3D::ShadowFilter::Vsm}) {
        for (const lighting3d::Light3D& options : lights) {
            lighting3d::Light3D filtered = options;
            filtered.shadowFilter = filter;
            const graphics3d::LightInstance3D light = world->addLight(filtered);
            static_cast<void>(readScene());
            for (const int size : {2048, 512, 256, 1024}) {
                graphics3d::Quality3D quality = renderer.getQuality();
                quality.shadows.mapSize = size;
                renderer.setQuality(quality);
                const graphics::Image image = readScene({}, 1);
                const math::Color opaque = readAt(image, underOpaque);
                const math::Color tinted = readAt(image, underGlass);
                const std::string subject = std::format("Light {} with the filter {} and maps of {} texels", static_cast<int>(options.type), static_cast<int>(filter), size);
                ASSERT_EQ(renderer.getQuality().shadows.mapSize, size) << subject;
                EXPECT_LT(opaque.r, 0.01F) << subject;
                EXPECT_GT(tinted.r, opaque.r + 0.04F) << subject;
                EXPECT_LT(tinted.g, 0.5F * tinted.r) << subject;
            }

            world->removeLight(light);
        }
    }
}

// A pane of stained glass that lies over a floor, red on its left half and blue on its right one, colors the light of each half of its shadow, and once its texture cuts the right half away, the floor under that half takes the whole light, with the programs of the standard surface and with those of a material that holds a map texture.
TEST_P(GpuRenderer3DTest, ColorsAndCutsTheShadowOfGlassByItsTexture) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D data;
    data.positions = {{-1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, -1.0F}};
    data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    data.normals.assign(4, {0.0F, 1.0F, 0.0F});
    data.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D quad = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    addLit(quad, math::Mat4::compose({}, math::Quat::identity(), {20.0F, 1.0F, 20.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = 1}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    // clang-format off
    const auto readAt = [this, destination](const graphics::Image& image, math::Vec3 point) {
        const math::Vec3 place = camera.project(point, destination);
        return image.getPixel(static_cast<int>(place.x), static_cast<int>(place.y)).getLinear();
    };
    // clang-format on

    const graphics::Image white(1, 1, math::Color::white());
    const std::array<const graphics::Image*, 1> images{&white};
    const graphics::Texture layers = graphics3d::MapTexture3D::create(fixture->engine().getGraphics(), images);
    graphics::Image halves(2, 1, math::Color{1.0F, 0.0F, 0.0F, 1.0F});
    std::optional<graphics3d::MeshInstance3D> pane;
    for (const bool cuts : {false, true}) {
        halves.setPixel(1, 0, {0.0F, 0.0F, 1.0F, cuts ? 0.0F : 1.0F});
        const graphics::Texture texture = fixture->engine().getGraphics().createTexture(halves, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
        for (const bool layered : {false, true}) {
            const auto mode = cuts ? graphics3d::Material3D::AlphaMode::Mask : graphics3d::Material3D::AlphaMode::Opaque;
            const graphics3d::Material3D glass = graphics3d::Material3D::create({.baseColorTexture = texture, .roughness = 0.0F, .alphaMode = mode, .transmission = 1.0F, .mapTexture = layered ? layers : graphics::Texture{}, .doubleSided = true});
            if (pane) {
                world->setMaterials(*pane, {glass});
            } else {
                pane = world->add({.mesh = quad, .materials = {glass}, .transform = math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {2.0F, 1.0F, 0.5F})});
            }

            const graphics::Image image = readScene();
            const math::Color lit = readAt(image, {0.0F, 0.0F, 1.5F});
            const math::Color left = readAt(image, {-1.0F, 0.0F, 0.0F});
            const math::Color right = readAt(image, {1.0F, 0.0F, 0.0F});
            const std::string where = std::string(cuts ? "cut" : "whole") + (layered ? " with a map texture" : "");
            EXPECT_GT(left.r, 0.5F * lit.r) << where;
            EXPECT_LT(left.b, 0.1F * lit.b) << where;
            EXPECT_GT(right.b, 0.5F * lit.b) << where;
            if (cuts) {
                EXPECT_NEAR(right.r, lit.r, 0.03F) << where;
            } else {
                EXPECT_LT(right.r, 0.1F * lit.r) << where;
            }
        }
    }
}

// A white triangle on black with a sloped edge: one sample leaves every pixel white or black, and the samples of the view cover the pixels along the edge in steps of linear light, each a whole count of samples, so the edge resolves in linear light before the output turns it into sRGB. Where the device reads the samples one by one, each white sample weighs 1 / (1 + 1) against 1 for black, so k white samples of n give k / (2n - k), and elsewhere the plain average gives k / n.
TEST_P(GpuRenderer3DTest, SmoothsTheEdgesOfSurfacesWithTheSamplesOfTheView) {
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const int samples = renderer.getDefaultSamples();
    if (samples == 1) {
        GTEST_SKIP() << "The device draws no several samples in the formats of the 3D views.";
    }

    const Device::Capabilities& capabilities = fixture->engine().getGraphics().getGpu().getCapabilities();
    const bool weighted = capabilities.multisampledTextures && (capabilities.getFormat(renderer.getColorFormat()).sampledCounts & static_cast<unsigned>(samples)) != 0;

    graphics3d::MeshData3D data;
    data.positions = {{-1.7F, -2.0F, 0.0F}, {2.0F, -1.3F, 0.0F}, {-0.6F, 2.0F, 0.0F}};
    data.indices = {0, 1, 2};
    triangle = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    addAt(triangle, 0.0F, math::Color::white());
    // clang-format off
    const auto countPartial = [](const graphics::Image& image) {
        int partial = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float light = image.getPixel(x, y).getLinear().g;
                partial += light > 0.02F && light < 0.98F ? 1 : 0;
            }
        }
        return partial;
    };
    // clang-format on

    camera.samples = 1;
    const graphics::Image single = readScene();
    camera.samples.reset();
    const graphics::Image smooth = readScene();

    EXPECT_EQ(countPartial(single), 0);
    EXPECT_GT(countPartial(smooth), kSize);
    const auto count = static_cast<float>(samples);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = smooth.getPixel(x, y).getLinear().g;
            const float covered = weighted ? 2.0F * count * light / (1.0F + light) : light * count;
            EXPECT_NEAR(covered, std::round(covered), 0.03F * count) << "at " << x << ", " << y;
        }
    }
}

// A surface far brighter than white on black keeps a smooth edge where the device weighs the samples of the view, since a bright sample weighs little against the dark ones of its pixel, while their plain average would turn every pixel it touches white.
TEST_P(GpuRenderer3DTest, KeepsTheEdgesOfVeryBrightSurfacesSmooth) {
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const int samples = renderer.getDefaultSamples();
    const Device::Capabilities& capabilities = fixture->engine().getGraphics().getGpu().getCapabilities();
    if (samples == 1 || !capabilities.multisampledTextures || (capabilities.getFormat(renderer.getColorFormat()).sampledCounts & static_cast<unsigned>(samples)) == 0) {
        GTEST_SKIP() << "The device reads no samples of the 3D views one by one, so it resolves them by their plain average.";
    }

    graphics3d::MeshData3D data;
    data.positions = {{-1.7F, -2.0F, 0.0F}, {2.0F, -1.3F, 0.0F}, {-0.6F, 2.0F, 0.0F}};
    data.normals.assign(3, {0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    triangle = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    addLit(triangle, math::Mat4::identity());
    static_cast<void>(world->addLight({.intensity = 100.0F * math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    const graphics::Image image = readScene();

    int partial = 0;
    int white = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = image.getPixel(x, y).getLinear().g;
            partial += light > 0.02F && light < 0.9F ? 1 : 0;
            white += light >= 0.9F ? 1 : 0;
        }
    }

    EXPECT_GT(white, kSize * kSize / 8);
    EXPECT_GT(partial, kSize / 2) << "The edge of the bright triangle shows steps.";
}

// A sphere and a wall that the sun reaches at 80 degrees from its normal, the angles where a surface most easily shadows itself, take the same light with and without the shadows of the sun, through one cascade and four, so no lit pixel shows acne.
TEST_P(GpuRenderer3DTest, KeepsLitSurfacesFreeOfAcneAtGrazingAngles) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    const float grazing = math::Math::kPi * 80.0F / 180.0F;
    const math::Vec3 direction{-std::sin(grazing), 0.0F, -std::cos(grazing)};
    const std::array<graphics3d::Mesh3D, 2> subjects{makeWall(true), makeSphere(1.2F)};
    for (std::size_t subject = 0; subject < subjects.size() * 2; ++subject) {
        const int cascades = subject % 2 == 0 ? 1 : 4;
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addLit(subjects[subject / 2], math::Mat4::identity());
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = math::Math::kPi, .direction = direction, .shadowCascades = cascades});
        const graphics::Image plain = readScene();
        lighting3d::Light3D casting = world->getLight(sun);
        casting.castsShadows = true;
        world->setLight(sun, casting);
        const graphics::Image shadowed = readScene();
        world->removeLight(sun);

        int lit = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float expected = readLight(plain, x, y);
                if (expected > 0.03F) {
                    ++lit;
                    EXPECT_NEAR(readLight(shadowed, x, y), expected, 0.02F) << "at " << x << ", " << y << " with " << cascades << " cascades";
                }
            }
        }

        EXPECT_GT(lit, kSize * kSize / 10);
    }
}

// A sphere that a lamp lights from close by, from directions where the borders of the faces of the cube of its shadows cross the lit side, takes the same light with and without the shadows of the lamp, so no face of the cube shadows the surface that it sees.
TEST_P(GpuRenderer3DTest, KeepsSurfacesNearALampFreeOfTheBordersOfItsCube) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    const graphics3d::Mesh3D sphere = makeSphere(0.45F);
    const std::array<math::Vec3, 4> sides{math::Vec3{-0.23F, 0.45F, -0.425F}, math::Vec3{0.4F, 0.4F, 0.3F}, math::Vec3{0.5F, -0.2F, 0.5F}, math::Vec3{-0.3F, 0.55F, 0.25F}};
    for (const math::Vec3 side : sides) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addLit(sphere, math::Mat4::identity());
        camera.position = side.getNormalized() * 2.0F;
        camera.lookAt({0.0F, 0.0F, 0.0F});
        const graphics3d::LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 2.0F, .position = side, .range = 6.0F});
        const graphics::Image plain = readScene();
        lighting3d::Light3D casting = world->getLight(lamp);
        casting.castsShadows = true;
        world->setLight(lamp, casting);
        const graphics::Image shadowed = readScene();

        int lit = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float expected = readLight(plain, x, y);
                if (expected > 0.03F) {
                    ++lit;
                    EXPECT_NEAR(readLight(shadowed, x, y), expected, 0.02F) << "at " << x << ", " << y << " with the lamp at " << side.x << ", " << side.y << ", " << side.z;
                }
            }
        }

        EXPECT_GT(lit, kSize * kSize / 20);
    }
}

// A red sphere that the sun lights to 8 times white, side on to the camera, clips most of its lit half to one flat red without tone mapping, a plateau of one brightness that ends in a hard edge just before its terminator, while each curve of the camera keeps the brightness changing across the lit half, from a paler middle to the red near the terminator, so the plateau shrinks to a few pixels at most. The curve of Reinhard reaches white at its white point and clips the light above it, so the camera takes a white point above the brightest light of the sphere, about 12 times white.
TEST_P(GpuRenderer3DTest, FadesTheSaturatedLightOfASurfaceAcrossItsTerminator) {
    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.baseColor = {0.75F, 0.18F, 0.16F, 1.0F}, .roughness = 0.4F});
    static_cast<void>(world->add({.mesh = makeSphere(1.0F), .materials = {red}}));
    static_cast<void>(world->addLight({.intensity = 48.0F, .direction = {-1.0F, 0.0F, 0.0F}}));

    // The pixels of the middle row whose brightness lies within 2 percent of the brightest one.
    // clang-format off
    const auto countPlateau = [](const graphics::Image& image) {
        std::array<float, kSide> brightness{};
        for (int x = 0; x < kSide; ++x) {
            brightness[static_cast<std::size_t>(x)] = image.getPixel(x, kSide / 2).getLinear().getLuminance();
        }

        const float top = *std::ranges::max_element(brightness);
        return std::ranges::count_if(brightness, [top](float value) { return value >= top * 0.98F; });
    };
    // clang-format on
    const auto plateau = countPlateau(readScene());
    EXPECT_GT(plateau, kSide / 16);

    camera.post.whitePoint = 16.0F;
    for (const std::string_view curve : {"agx", "aces", "reinhard", "cineon", "neutral"}) {
        camera.post.toneMapping = std::string(curve);
        const auto mapped = countPlateau(readScene());
        EXPECT_LT(mapped, plateau / 4) << curve << " keeps a plateau of " << mapped << " pixels, and the clipped light one of " << plateau;
    }
}

// A wall 10 meters tall casts the shadow of a sun 14.5 degrees above the horizon into the farthest cascade of a camera about 140 meters away, from a height of 50 meters as a view over a town takes it. Its top edge throws the far edge of the shadow onto the ground, which the test finds along the light at each place across the wall, where the ground takes half of its light.
TEST_P(GpuRenderer3DTest, EndsTheShadowOfAWallUnderAGrazingSunWhereItsTopEdgeThrowsIt) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    // A sun of 14.5 degrees, as the town of the showcase has it, whose light crosses a wall that stands across it, or turned from across it by the angle.
    const math::Vec3 travel = math::Vec3{0.8F, -0.25F, -0.55F}.getNormalized();
    const math::Vec3 along = math::Vec3{travel.x, 0.0F, travel.z}.getNormalized();
    const math::Vec3 across{-along.z, 0.0F, along.x};
    const float length = kWallHeight / std::tan(std::asin(-travel.y));
    for (const float wallTurn : {0.0F, 0.5F}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        target = fixture->engine().getGraphics().createRenderTarget(kGrazingSide, kGrazingSide);
        graphics3d::MeshData3D floorData;
        floorData.positions = {{-200.0F, 0.0F, 200.0F}, {200.0F, 0.0F, 200.0F}, {200.0F, 0.0F, -200.0F}, {-200.0F, 0.0F, -200.0F}};
        floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
        floorData.indices = {0, 1, 2, 0, 2, 3};
        addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());

        // The wall is thin, so its top throws the edge from the foot of the wall along the light, and a turned wall throws an edge that runs diagonal to the texels of the light.
        const float turn = std::atan2(-across.z, across.x) - wallTurn;
        addLit(makeCube(1.0F), math::Mat4::compose({0.0F, kWallHeight * 0.5F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), turn), {16.0F / std::cos(wallTurn), kWallHeight, 0.1F}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = travel, .castsShadows = true, .shadowCascades = 4, .shadowDistance = 170.0F}));
        camera.position = {90.0F, 50.0F, 100.0F};
        camera.lookAt({20.0F, 0.0F, -15.0F});
        const std::vector<math::Vec2> edge = findShadowEdge(readScene(), camera, along, across, wallTurn, length);

        // The edge of a straight wall is the straight line that the top of the wall throws, at the length that the height of the sun gives it, within the texels of the farthest cascade stretched along the ground by the low sun.
        float sum = 0.0F;
        for (const math::Vec2 point : edge) {
            sum += point.y - length;
        }

        const float mean = sum / static_cast<float>(edge.size());
        float worst = 0.0F;
        for (const math::Vec2 point : edge) {
            worst = std::max(worst, std::abs(point.y - length - mean));
        }

        EXPECT_NEAR(mean, 0.0F, 0.75F) << "The shadow of a wall turned by " << wallTurn << " radians ends " << mean << " meters from where its top throws it.";
        EXPECT_LT(worst, 0.5F) << "The edge of the shadow of a wall turned by " << wallTurn << " radians strays " << worst << " meters from a straight line.";
    }
}

// The four shadow filters of a light, each with the lights of every kind: under a cube that floats a meter over a floor, the floor stays dark, beside it the floor takes the light that it takes without shadows, and the soft filters, with a large source and a blur of 4 texels, leave more pixels between light and shadow than the percentage-closer filter, whose penumbra stops at the reach of its tent.
TEST_P(GpuRenderer3DTest, FiltersTheShadowsOfEachLightThroughItsFilter) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    using ShadowFilter = lighting3d::Light3D::ShadowFilter;
    using Type = lighting3d::Light3D::Type;
    target = fixture->engine().getGraphics().createRenderTarget(kFilterSide, kFilterSide);
    addFilterScene();
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kFilterSide), static_cast<float>(kFilterSide)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({-2.5F, 0.0F, 1.5F}, destination);
    const auto readAt = [](const graphics::Image& image, math::Vec3 point) { return readLight(image, static_cast<int>(point.x), static_cast<int>(point.y)); };

    for (const Type type : {Type::Directional, Type::Spot, Type::Point}) {
        lighting3d::Light3D options{.type = type, .intensity = math::Math::kPi, .position = {0.0F, 4.0F, 0.0F}, .range = 20.0F, .outerConeAngle = 1.2F, .shadowCascades = 1, .sourceRadius = 1.0F, .sourceAngle = 0.25F, .shadowBlur = 4.0F};
        options.intensity = type == Type::Directional ? math::Math::kPi : 32.0F * math::Math::kPi;
        const graphics3d::LightInstance3D light = world->addLight(options);
        const graphics::Image plain = readScene();
        std::map<ShadowFilter, int> softened;
        for (const ShadowFilter filter : {ShadowFilter::Pcf, ShadowFilter::Pcss, ShadowFilter::Vsm, ShadowFilter::Evsm}) {
            options.castsShadows = true;
            options.shadowFilter = filter;
            world->setLight(light, options);
            const graphics::Image image = readScene();
            const std::string_view name = core::EnumNames<ShadowFilter>::name(filter);
            EXPECT_LT(readAt(image, under), 0.02F) << name << " with a light of type " << static_cast<int>(type);
            EXPECT_NEAR(readAt(image, beside), readAt(plain, beside), kLightTolerance) << name << " with a light of type " << static_cast<int>(type);
            softened[filter] = countPenumbra(image, plain);
        }

        EXPECT_GT(softened[ShadowFilter::Pcss], softened[ShadowFilter::Pcf]) << "with a light of type " << static_cast<int>(type);
        EXPECT_GT(softened[ShadowFilter::Vsm], softened[ShadowFilter::Pcf]) << "with a light of type " << static_cast<int>(type);
        EXPECT_GT(softened[ShadowFilter::Evsm], softened[ShadowFilter::Pcf]) << "with a light of type " << static_cast<int>(type);
        world->removeLight(light);
    }
}

// A hundred spot lights in a grid over a floor, each above a small cube that floats beside the point straight under it, cast the shadow of each cube from tiles of one atlas onto the floor past the cube, where a camera straight above sees it: the floor in every shadow stays dark and the floor on the other side of every spot takes its light, whether the tiles drew in the frame or the atlas kept them from the frame before.
TEST_P(GpuRenderer3DTest, CastsTheShadowsOfAHundredSpotLights) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    constexpr int kSide = 256;
    constexpr int kGrid = 10;
    constexpr float kSpacing = 3.5F;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    graphics3d::MeshData3D floorData;
    floorData.positions = {{-30.0F, 0.0F, 30.0F}, {30.0F, 0.0F, 30.0F}, {30.0F, 0.0F, -30.0F}, {-30.0F, 0.0F, -30.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    const graphics3d::Mesh3D cube = makeCube(0.4F);
    std::vector<math::Vec3> places;
    for (int row = 0; row < kGrid; ++row) {
        for (int column = 0; column < kGrid; ++column) {
            const math::Vec3 place{(static_cast<float>(column) - 4.5F) * kSpacing, 0.0F, (static_cast<float>(row) - 4.5F) * kSpacing};
            places.push_back(place);
            addLit(cube, math::Mat4::compose(place + math::Vec3{0.5F, 1.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
            static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 4.0F * math::Math::kPi, .position = place + math::Vec3{0.0F, 2.0F, 0.0F}, .range = 4.0F, .innerConeAngle = 0.35F, .outerConeAngle = 0.7F, .castsShadows = true}));
        }
    }

    // The cube throws its shadow from 0.5 to 1.75 meters past the point under its spot, and its neighbors lie past the cones of the other spots.
    camera.position = {0.0F, 45.0F, 0.01F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    for (int pass = 0; pass < 2; ++pass) {
        const graphics::Image image = readScene({}, 1);
        const graphics3d::Renderer3D::Stats stats = readStats();
        EXPECT_EQ(stats.shadowTiles + stats.shadowTilesCached, 100U);
        for (const math::Vec3 place : places) {
            const math::Vec3 shadowed = camera.project(place + math::Vec3{1.2F, 0.0F, 0.0F}, destination);
            const math::Vec3 beside = camera.project(place + math::Vec3{-0.6F, 0.0F, 0.0F}, destination);
            const float lit = readLight(image, static_cast<int>(beside.x), static_cast<int>(beside.y));
            EXPECT_GT(lit, 0.05F) << "beside the spot at " << place.x << ", " << place.z;
            EXPECT_LT(readLight(image, static_cast<int>(shadowed.x), static_cast<int>(shadowed.y)), lit * 0.1F) << "in the shadow of the cube at " << place.x << ", " << place.z;
        }
    }
}

// The cube over the floor under a sun from the side and a lamp above, both through one filter, matches the reference image of the filter.
TEST_P(GpuRenderer3DTest, MatchesTheReferenceImageOfEachShadowFilter) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    using ShadowFilter = lighting3d::Light3D::ShadowFilter;
    target = fixture->engine().getGraphics().createRenderTarget(kFilterSide, kFilterSide);
    addFilterScene();
    for (const ShadowFilter filter : {ShadowFilter::Pcf, ShadowFilter::Pcss, ShadowFilter::Vsm, ShadowFilter::Evsm}) {
        const graphics3d::LightInstance3D sun = world->addLight({.intensity = 2.0F, .direction = math::Vec3{0.5F, -1.0F, -0.3F}.getNormalized(), .castsShadows = true, .shadowCascades = 1, .shadowFilter = filter, .sourceAngle = 0.08F});
        const graphics3d::LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 20.0F * math::Math::kPi, .position = {-1.0F, 4.0F, 1.0F}, .direction = math::Vec3{0.25F, -1.0F, -0.25F}.getNormalized(), .range = 20.0F, .outerConeAngle = 1.0F, .castsShadows = true, .shadowFilter = filter, .sourceRadius = 0.3F});
        test::ImageComparison::expectReference(readScene(), std::format("3d/shadows-{}", core::EnumNames<ShadowFilter>::name(filter)), kFilterTolerance);
        world->removeLight(sun);
        world->removeLight(lamp);
    }
}

// A thin wall stands on a floor under a sun that travels across it at 45 degrees, so the end of the wall throws a side edge of the shadow that starts at the foot of the wall and runs away from it, where the end of the wall stands higher and higher over the floor. Seen from right above, the edge of the percentage-closer filter is about 1.4 texels wide at the foot and widens to the tent far from it with the size of the sun, while a sun without a size keeps the edge as sharp far away as at the foot.
TEST_P(GpuRenderer3DTest, HardensTheShadowOfAnEdgeWhereItsCasterMeetsItsReceiver) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    addEdgeScene();

    // The one cascade fits the floor that the view sees, so its texels are about as large as the pixels of the view, and 5 meters from the wall the end of the wall stands 5 meters over the floor, past where the penumbra of the sun widens to the tent.
    lighting3d::Light3D sun{.intensity = math::Math::kPi, .direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true, .shadowCascades = 1, .shadowDistance = 40.0F, .sourceAngle = 0.05F};
    const graphics3d::LightInstance3D light = world->addLight(sun);
    // The edges that the test measures lie inside the floor, where the samples of a pixel all take the light of its center, so the view draws one sample in each pixel.
    camera.samples = 1;
    const float contact = measureShadowEdge(0.2F);
    const float away = measureShadowEdge(5.0F);
    EXPECT_GT(away, contact * 2.0F) << "The edge is " << contact << " pixels wide at the foot of the wall and " << away << " pixels wide 5 meters from it.";

    sun.sourceAngle = 0.0F;
    world->setLight(light, sun);
    const float hardContact = measureShadowEdge(0.2F);
    const float hardAway = measureShadowEdge(5.0F);
    EXPECT_LT(hardAway, hardContact + 1.0F) << "The edge of a sun without a size is " << hardContact << " pixels wide at the foot of the wall and " << hardAway << " pixels wide 5 meters from it.";
    EXPECT_LT(hardAway * 2.0F, away) << "The edge of a sun without a size is " << hardAway << " pixels wide 5 meters from the wall, against " << away << " pixels for a sun of 0.05 radians.";
}

// A bar hangs aslant over the floor under a sun without a size. The edge of the shadow of a thick bar runs straight instead of along the sides of the texels, and the shadow of a bar as thick as a texel is one line of an even shade.
TEST_P(GpuRenderer3DTest, ThrowsTheShadowOfASlantedBarWithoutTheStepsOfTheTexels) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    addEdgeScene();
    world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true, .shadowCascades = 1, .shadowDistance = 40.0F, .sourceAngle = 0.0F});
    camera.samples = 1;

    // The edge along the wall is about 1.4 texels wide, which tells the size of a texel, and a bar is wider across the light than thick by the square root of 2.
    const float edge = measureShadowEdge(5.0F);
    const float pixel = 2.0F * std::tan(camera.fieldOfView * 0.5F) / static_cast<float>(kEdgeSide);
    const BarShadow thick = readBarShadow(0.2F);
    const auto [nearest, farthest] = std::ranges::minmax(thick.edges);
    EXPECT_LT(farthest - nearest, edge * 0.45F) << "The edge of the shadow of the thick bar steps by " << farthest - nearest << " pixels, where a sharp edge is " << edge << " pixels wide.";

    const BarShadow thin = readBarShadow(edge * pixel * 0.5F);
    const auto [darkest, brightest] = std::ranges::minmax(thin.lights);
    EXPECT_LT(brightest, 0.75F) << "The shadow of the thin bar breaks where the floor takes " << brightest << " of its light.";
    EXPECT_LT(brightest - darkest, 0.3F) << "The shadow of the thin bar changes between " << darkest << " and " << brightest << " of the light of the floor.";
}

// A slab ends straight above the middle of a floor, under a sun and under a spot with a source of a medium and of a large size, and an orthographic view looks at the floor from under the slab. The penumbra runs evenly along the edge without grain, rises across it from full shadow to full light, and is as wide as the size of the source throws it from the height of the slab.
TEST_P(GpuRenderer3DTest, SpreadsAWidePenumbraWithoutGrain) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float).render) {
        GTEST_SKIP() << "The device draws no half floats, which keep the light of the penumbra finer than its grain.";
    }

    using Type = lighting3d::Light3D::Type;
    constexpr int kSide = 256;
    constexpr float kView = 10.0F;
    constexpr float kSlab = 4.0F;

    // The light of a spot falls across the rows, and the steps of a target of 8 bits would read as grain of 3 percent.
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide, {}, {.colorFormats = {gpu::Device::PixelFormat::Rgba16Float}});
    camera.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    camera.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    // clang-format off
    const auto readFloor = [this] {
        test::ViewCapture3D::draw(*fixture, target, world, camera, 2, test::EngineFixture::kCompileTimeout);
        return test::ViewCapture3D::readLight(*fixture, target);
    };
    // clang-format on
    graphics3d::MeshData3D floorData;
    floorData.positions = {{-30.0F, 0.0F, 30.0F}, {30.0F, 0.0F, 30.0F}, {30.0F, 0.0F, -30.0F}, {-30.0F, 0.0F, -30.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    addLit(makeCube(1.0F), math::Mat4::compose({-15.0F, kSlab, 0.0F}, math::Quat::identity(), {30.0F, 0.1F, 40.0F}));
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = kView;
    camera.position = {0.0F, 3.0F, 0.01F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    camera.samples = 1;

    for (const Type type : {Type::Directional, Type::Spot}) {
        for (const float radius : {0.3F, 0.6F}) {
            // The spot hangs as far over the slab as the slab over the floor, so its source throws a penumbra of its own size.
            lighting3d::Light3D options{.type = type, .intensity = math::Math::kPi, .position = {0.0F, 2.0F * kSlab, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .range = 30.0F, .outerConeAngle = 0.9F, .shadowCascades = 1, .shadowDistance = 10.0F, .shadowFilter = lighting3d::Light3D::ShadowFilter::Pcss, .sourceRadius = radius, .sourceAngle = 2.0F * std::atan(radius / kSlab)};
            options.intensity = type == Type::Directional ? math::Math::kPi : 60.0F * math::Math::kPi;
            const graphics3d::LightInstance3D light = world->addLight(options);
            const graphics::Device::TargetLight plain = readFloor();
            options.castsShadows = true;
            world->setLight(light, options);
            const graphics::Device::TargetLight shaded = readFloor();
            world->removeLight(light);
            ASSERT_EQ(plain.values.size(), static_cast<std::size_t>(kSide * kSide * 4));
            ASSERT_EQ(shaded.values.size(), plain.values.size());

            const std::string name = std::format("a source of {} meters of a light of type {}", radius, static_cast<int>(type));
            std::vector<float> means;
            float grain = 0.0F;
            for (int x = kSide / 4; x < kSide * 3 / 4; ++x) {
                float least = 2.0F;
                float most = 0.0F;
                float sum = 0.0F;
                for (int y = kSide / 4; y < kSide * 3 / 4; ++y) {
                    const auto green = static_cast<std::size_t>((y * kSide + x) * 4 + 1);
                    const float share = shaded.values[green] / plain.values[green];
                    least = std::min(least, share);
                    most = std::max(most, share);
                    sum += share;
                }

                means.push_back(sum / static_cast<float>(kSide / 2));
                grain = std::max(grain, most - least);
            }

            EXPECT_LT(grain, 0.03F) << name;
            EXPECT_LT(means.front(), 0.01F) << name;
            EXPECT_GT(means.back(), 0.99F) << name;
            for (std::size_t column = 1; column < means.size(); ++column) {
                EXPECT_GE(means[column], means[column - 1] - 0.01F) << name << " at column " << column;
            }

            // The light of a disk rises from a tenth to nine tenths over 1.37 times its radius.
            // clang-format off
            const auto count = std::ranges::count_if(means, [](float mean) { return mean > 0.1F && mean < 0.9F; });
            // clang-format on
            const float width = static_cast<float>(count) * kView / static_cast<float>(kSide);
            EXPECT_NEAR(width, 1.37F * radius, 0.25F * radius) << name;
        }
    }
}

// A floor without a caster under a sun of the largest size takes all of its light, however low the sun stands: the wide blocks of the soft shadows hold the slope of the floor, which never shadows itself.
TEST_P(GpuRenderer3DTest, KeepsAFloorUnderALowWideSunInFullLight) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    graphics3d::MeshData3D floorData;
    floorData.positions = {{-60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, 60.0F}, {60.0F, 0.0F, -60.0F}, {-60.0F, 0.0F, -60.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());
    camera.position = {0.0F, 6.0F, 10.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    camera.samples = 1;

    for (const float height : {0.05F, 0.15F, 0.5F}) {
        lighting3d::Light3D sun{.intensity = 0.8F * math::Math::kPi / std::sin(height), .direction = {std::cos(height) * 0.8F, -std::sin(height), std::cos(height) * 0.6F}, .shadowCascades = 2, .shadowDistance = 40.0F, .shadowFilter = lighting3d::Light3D::ShadowFilter::Pcss, .sourceAngle = lighting3d::Light3D::kMaxSourceAngle};
        const graphics3d::LightInstance3D light = world->addLight(sun);
        const graphics::Image plain = readScene();
        sun.castsShadows = true;
        world->setLight(light, sun);
        const graphics::Image image = readScene();
        world->removeLight(light);

        float least = 2.0F;
        for (int y = kSide / 2; y < kSide; ++y) {
            for (int x = 0; x < kSide; ++x) {
                least = std::min(least, readLight(image, x, y) / readLight(plain, x, y));
            }
        }

        EXPECT_GT(least, 0.98F) << "under a sun " << height << " radians over the horizon";
    }
}

// A wall in an orthographic view takes the light of 128 small lamps, each 10 centimeters in front of the center of a pixel with a range of 20 centimeters and the intensity that gives that pixel the light of a sun of pi lux, so every lamp lights its pixel through the clusters of the view as it would alone, and the pixels between the lamps stay dark.
TEST_P(GpuRenderer3DTest, LightsEveryPixelWithEveryLampOfItsCluster) {
    constexpr int kSide = 256;
    constexpr float kPixel = 0.036F;
    constexpr float kDistance = 0.1F;
    constexpr float kRange = 0.2F;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    addLit(makeWall(true), math::Mat4::identity());
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = kPixel * static_cast<float>(kSide);

    // The window of the range at the lamp's distance holds back part of its light, which the intensity gives back.
    const float ratio = kDistance / kRange;
    const float window = (1.0F - ratio * ratio * ratio * ratio) * (1.0F - ratio * ratio * ratio * ratio);
    const float intensity = math::Math::kPi * kDistance * kDistance / window;
    const float half = kPixel * static_cast<float>(kSide) * 0.5F;
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 16; ++column) {
            const float x = (static_cast<float>(8 + 16 * column) + 0.5F) * kPixel - half;
            const float y = half - (static_cast<float>(16 + 32 * row) + 0.5F) * kPixel;
            static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = intensity, .position = {x, y, kDistance}, .range = kRange}));
        }
    }

    const graphics::Image image = readScene();
    EXPECT_EQ(readStats().lightsCut, 0U);
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 16; ++column) {
            EXPECT_NEAR(readLight(image, 8 + 16 * column, 16 + 32 * row), 0.216F, kLightTolerance) << "under the lamp of column " << column << " and row " << row;
            EXPECT_LT(readLight(image, 16 * column, 32 * row), 0.002F) << "between the lamps of column " << column << " and row " << row;
        }
    }
}

// A floor seen from above takes the light of 256 lamps on the points of a grid of 10 by 10 by 10 above it, each reaching 80 centimeters, so the clusters of the view hold many lamps each across the image and the slices of its depth. Every pixel of the floor takes the light that the sum of every lamp that reaches it gives through the metallic and roughness model of glTF, as if the view lit it with each lamp, so no cluster misses a lamp that reaches its pixels.
TEST_P(GpuRenderer3DTest, LightsEveryPixelWithTheLampsOfAGridThroughItsClusters) {
    constexpr int kSide = 256;
    constexpr int kLamps = 256;
    constexpr float kRange = 0.8F;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    graphics3d::MeshData3D floor;
    floor.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floor.normals.assign(4, math::Vec3::up());
    floor.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floor), math::Mat4::identity());
    camera.position = {0.0F, 4.5F, 4.5F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    camera.samples = 1;

    // The lamps take the points of the grid in a stride that visits 256 of its 1000 points once each, with intensities between 0.01 and 0.03 candela.
    std::vector<lighting3d::Light3D> lamps;
    for (int lamp = 0; lamp < kLamps; ++lamp) {
        const int point = (lamp * 389) % 1000;
        const math::Vec3 position{-2.25F + 0.5F * static_cast<float>(point % 10), 0.15F + 0.1F * static_cast<float>(point / 10 % 10), -2.25F + 0.5F * static_cast<float>(point / 100)};
        const float intensity = 0.01F + 0.02F * static_cast<float>(lamp * 37 % 100) / 100.0F;
        lamps.push_back({.type = lighting3d::Light3D::Type::Point, .intensity = intensity, .position = position, .range = kRange});
        static_cast<void>(world->addLight(lamps.back()));
    }

    const graphics3d::Renderer3D::Stats stats = readStats();
    EXPECT_EQ(stats.lights, static_cast<std::size_t>(kLamps));
    EXPECT_EQ(stats.lightsCut, 0U);

    // Each pixel finds its point of the floor along the ray through its center and sums the light of every lamp, with the roughness of 1 and the dielectric reflectance of 0.04 of the lit material.
    const graphics::Image image = readScene();
    const float base = kGray.getLinear().g;
    const float spread = std::tan(camera.fieldOfView * 0.5F);
    int crowded = 0;
    int wrong = 0;
    std::string first;
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const float across = ((static_cast<float>(x) + 0.5F) / static_cast<float>(kSide) * 2.0F - 1.0F) * spread;
            const float down = (1.0F - (static_cast<float>(y) + 0.5F) / static_cast<float>(kSide) * 2.0F) * spread;
            const math::Vec3 ray = camera.getForward() + camera.getRight() * across + camera.getUp() * down;
            const math::Vec3 point = camera.position + ray * (-camera.position.y / ray.y);
            const math::Vec3 toEye = (camera.position - point).getNormalized();
            float expected = 0.0F;
            int reaching = 0;
            for (const lighting3d::Light3D& lamp : lamps) {
                const float distance = math::Vec3::distance(lamp.position, point);
                if (distance >= kRange) {
                    continue;
                }

                const math::Vec3 toLamp = (lamp.position - point) / distance;
                const math::Vec3 half = (toLamp + toEye).getNormalized();
                const float facing = toLamp.y;
                const float seen = std::max(toEye.y, 0.0001F);
                const float grazing = 1.0F - std::max(math::Vec3::dot(toEye, half), 0.0F);
                const float fresnel = 0.04F + 0.96F * grazing * grazing * grazing * grazing * grazing;
                const float ratio = distance / kRange;
                const float window = 1.0F - ratio * ratio * ratio * ratio;
                const float fade = window * window / (distance * distance);
                const float reflected = (1.0F - fresnel) * base / math::Math::kPi + fresnel / math::Math::kPi * 0.5F / (facing + seen);
                expected += reflected * facing * lamp.intensity * fade;
                ++reaching;
            }

            crowded += reaching >= 3 ? 1 : 0;
            const float light = readLight(image, x, y);
            if (std::abs(light - expected) > kLightTolerance) {
                ++wrong;
                if (first.empty()) {
                    first = std::format("The pixel at {}, {} took {} where {} lamps give {}.", x, y, light, reaching, expected);
                }
            }
        }
    }

    EXPECT_GT(crowded, kSide * kSide / 8) << "Too few pixels lie in the reach of three lamps or more.";
    EXPECT_EQ(wrong, 0) << first;
}

// A tool held half a meter in front of the camera, in a layer that a second camera draws with a field of view of its own after the world, clearing only the depth, covers a wall that stands nearer than the tool, while a tool that the camera of the world draws sinks behind that wall.
TEST_P(GpuRenderer3DTest, DrawsAHeldToolOverTheWorldThroughACameraOfItsOwn) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D brick = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D steel = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = wall, .materials = {brick}, .transform = math::Mat4::compose({0.0F, 0.0F, 3.7F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .layers = 1}));
    const graphics3d::MeshInstance3D tool = world->add({.mesh = makeCube(0.1F), .materials = {steel}, .transform = math::Mat4::compose({0.0F, 0.0F, 3.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .layers = 2});
    camera.layers = 1;
    graphics3d::Camera3D held = camera;
    held.fieldOfView = 0.8F;
    held.nearPlane = 0.05F;
    held.clear = graphics3d::Camera3D::Clear::Depth;
    held.layers = 2;

    // clang-format off
    playScene([this, &held](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
        renderer.render(world, camera);
        renderer.render(world, held, {.order = 1});
        engine.getFrameComposer().endCapture();
    }, 2);
    // clang-format on
    const graphics::Image apart = readTarget(target);
    expectColor(apart, kSize / 2, kSize / 2, {0.0F, 1.0F, 0.0F, 1.0F});
    expectColor(apart, 2, 2, {1.0F, 0.0F, 0.0F, 1.0F});

    world->setLayers(tool, 1);
    expectColor(readScene(), kSize / 2, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
}

// A view whose viewport reaches past the left edge of the image keeps the projection of its whole viewport and draws only its part inside the image, over the view of the whole image under it.
TEST_P(GpuRenderer3DTest, DrawsThePartOfAViewportInsideTheImage) {
    triangle = makeTriangle();
    addAt(triangle, 0.0F, math::Color::fromHex(0xFFFF0000U));
    graphics3d::Camera3D backdrop = camera;
    backdrop.clearColor = math::Color::fromHex(0xFF0000FFU);
    backdrop.layers = 0;
    camera.viewport = math::Rect2D{-0.5F, 0.0F, 1.0F, 1.0F};

    // clang-format off
    playScene([this, &backdrop](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
        renderer.render(world, backdrop);
        renderer.render(world, camera, {.order = 1});
        engine.getFrameComposer().endCapture();
    }, 2);
    // clang-format on
    const graphics::Image image = readTarget(target);

    expectColor(image, 1, kSize / 2, math::Color::fromHex(0xFFFF0000U));
    expectColor(image, kSize / 2 - 2, 1, math::Color::black());
    expectColor(image, kSize - 2, kSize / 2, math::Color::fromHex(0xFF0000FFU));
}

// A lit scene with the shadows of the sun, ambient occlusion, subpixel morphological antialiasing, bloom, the lens flare of a lamp, whose ghosts cross the image through its middle, and an automatic exposure, captured at 896 by 512 pixels in one tile and in four tiles of 448 pixels, whose guard bands reach across both seams inside the image, comes out the same both ways, so the tiles meet without a seam.
TEST_P(GpuRenderer3DTest, CapturesTheSameImageInTilesAsInOneTile) {
    constexpr int kWidth = 896;
    constexpr int kHeight = 512;
    addMethods();
    addLit(makeWall(true), math::Mat4::compose({0.0F, -1.0F, 0.0F}, math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, -math::Math::kPi * 0.5F), {1.0F, 1.0F, 1.0F}));
    for (int index = 0; index < 5; ++index) {
        const float x = -3.0F + 1.5F * static_cast<float>(index);
        addLit(makeCube(0.8F), math::Mat4::compose({x, -0.6F, -1.0F - 0.5F * static_cast<float>(index % 2)}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.3F * static_cast<float>(index)), {1.0F, 1.0F, 1.0F}));
        addLit(makeSphere(0.35F), math::Mat4::compose({x + 0.6F, -0.65F, 0.2F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    }

    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = math::Vec3{-0.4F, -0.8F, -0.45F}.getNormalized(), .castsShadows = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.6F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 40.0F, .position = {2.2F, 0.9F, -2.5F}, .range = 20.0F, .lensFlare = true}));
    static_cast<void>(world->add({.mesh = makeCube(0.3F), .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {.r = 8.0F, .g = 6.0F, .b = 3.0F, .a = 1.0F}})}, .transform = math::Mat4::compose({0.5F, 0.4F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 1.2F, 4.0F};
    camera.lookAt({0.0F, -0.5F, -1.0F});
    camera.samples = 1;
    camera.effects = {"hemisphere"};
    camera.antialiasing = "smaa";
    camera.post.effects = {{"bloom"}, {"lensFlares"}};
    camera.autoExposure = graphics3d::Camera3D::AutoExposure{};
    camera.post.toneMapping = "agx";

    // The first view compiles the programs of the renderer, which takes seconds on a software rasterizer, so the scene draws once before the captures and the wait for each capture covers its own frames, while the scene goes on drawing in every frame of the captures, as an app draws its screen.
    static_cast<void>(readScene());
    drawScene({}, std::nullopt);
    const graphics3d::Renderer3D::Capture whole = captureScene(kWidth, kHeight, kWidth);
    const graphics3d::Renderer3D::Capture tiled = captureScene(kWidth, kHeight, 448);
    EXPECT_EQ(whole.tiles, 1);
    EXPECT_EQ(tiled.tiles, 4);
    EXPECT_EQ(tiled.changes, whole.changes);

    // Every pixel of the tiled image, at the edges of the tiles too, holds the color of the whole image within the tolerance of a channel.
    EXPECT_EQ(countDiffering(whole.image, tiled.image), 0);
}

// The sky of an atmosphere and its clouds with a body stand at one place behind two cubes, whether one tile draws the image or four, also while a strong wind blows as the tiles draw.
TEST_P(GpuRenderer3DTest, CapturesTheSameSkyInTilesAsInOneTile) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    constexpr int kWidth = 512;
    constexpr int kHeight = 320;
    static_cast<void>(world->addLight({.intensity = 8.0F, .direction = math::Vec3{0.3F, -1.0F, -0.4F}.getNormalized()}));
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
    options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 0.5F, .density = 20.0F, .height = 300.0F, .size = 200.0F, .wind = {120.0F, 0.0F}, .thickness = 300.0F}};
    world->setEnvironment(lighting3d::Environment3D::create(options));
    addLit(makeCube(1.0F), math::Mat4::compose({-0.8F, 5.5F, -3.8F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    addLit(makeCube(1.0F), math::Mat4::compose({2.8F, 6.2F, -3.8F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 2.0F, 0.0F};
    // Every ray rises well above the horizon, near which the clouds lie so far away that the rounding of a ray moves it to another part of them.
    camera.lookAt(camera.position + math::Vec3{0.2F, 1.0F, -1.0F});
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.samples = 1;
    world->setTimeScale(0.0F);
    static_cast<void>(readScene());

    // The world stands still but for the time after the tiled capture began, so both captures begin at one moment.
    bool blows = false;
    // clang-format off
    drawScene([this, &blows](graphics2d::Renderer2D&) {
        const bool captures = fixture->engine().getService<haylen::graphics3d::Renderer3D>().isCapturing();
        world->setTimeScale(blows && captures ? 1.0F : 0.0F);
    }, std::nullopt);
    // clang-format on
    const graphics3d::Renderer3D::Capture whole = captureScene(kWidth, kHeight, kWidth);
    blows = true;
    const graphics3d::Renderer3D::Capture tiled = captureScene(kWidth, kHeight, 256);
    EXPECT_EQ(whole.tiles, 1);
    EXPECT_EQ(tiled.tiles, 4);
    EXPECT_EQ(countDiffering(whole.image, tiled.image), 0);
}

// A slanted white triangle on black, drawn with one sample in each pixel, shows hard steps alone, and smooth edges through temporal antialiasing, whose jitter gathers samples over the frames into the light that each pixel covers, and through fast approximate antialiasing, which smooths the steps of one frame. A shader of an app that gathers its own jitter in the history of its material smooths them too.
TEST_P(GpuRenderer3DTest, SmoothsTheEdgesOfSurfacesWithTheAntialiasingOfTheCamera) {
    graphics3d::MeshData3D data;
    data.positions = {{-1.7F, -2.0F, 0.0F}, {2.0F, -1.3F, 0.0F}, {-0.6F, 2.0F, 0.0F}};
    data.indices = {0, 1, 2};
    triangle = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    addAt(triangle, 0.0F, math::Color::white());
    // clang-format off
    const auto countPartial = [](const graphics::Image& image) {
        int partial = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float light = image.getPixel(x, y).getLinear().g;
                partial += light > 0.02F && light < 0.98F ? 1 : 0;
            }
        }
        return partial;
    };
    // clang-format on

    camera.samples = 1;
    const graphics::Image hard = readScene();
    EXPECT_EQ(countPartial(hard), 0);

    camera.antialiasing = "temporal";
    const graphics::Image gathered = readScene({}, kSettleFrames);
    EXPECT_GT(countPartial(gathered), kSize);

    // The inside and the outside of the triangle keep their light, so the history smooths only the edges.
    expectColor(gathered, kSize / 2, kSize / 2, math::Color::white());
    expectColor(gathered, 1, 1, math::Color::black());

    camera.antialiasing = "fxaa";
    const graphics::Image filtered = readScene();
    EXPECT_GT(countPartial(filtered), kSize / 2);
    expectColor(filtered, kSize / 2, kSize / 2, math::Color::white());
    expectColor(filtered, 1, 1, math::Color::black());

    camera.antialiasing = "smaa";
    const graphics::Image morphed = readScene();
    EXPECT_GT(countPartial(morphed), kSize / 2);
    expectColor(morphed, kSize / 2, kSize / 2, math::Color::white());
    expectColor(morphed, 1, 1, math::Color::black());

    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getAntialiasingGatherShader());
    const graphics3d::AntialiasingMaterial3D::Options options{.shader = shader, .jitter = {{-0.375F, -0.125F}, {0.125F, -0.375F}, {0.375F, 0.125F}, {-0.125F, 0.375F}}};
    const core::Connection connection = fixture->engine().getService<graphics3d::Renderer3D>().addAntialiasing("gathered", std::make_shared<graphics3d::AntialiasingMaterial3D>(fixture->engine().getGraphics(), options));
    camera.antialiasing = "gathered";
    const graphics::Image written = readScene({}, kSettleFrames);
    EXPECT_GT(countPartial(written), kSize);
    expectColor(written, kSize / 2, kSize / 2, math::Color::white());
    expectColor(written, 1, 1, math::Color::black());
}

// The edge of a white wall that leans a little off the vertical draws long stairs, which subpixel morphological antialiasing turns into a ramp of partial light along each stair, while the same edge upright keeps every pixel fully lit or dark.
TEST_P(GpuRenderer3DTest, TurnsTheStairsOfALeaningEdgeIntoARampAndKeepsAnUprightEdgeSharpWithSmaa) {
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    camera.antialiasing = "smaa";
    // clang-format off
    const auto countPartial = [](const graphics::Image& image) {
        int partial = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float light = image.getPixel(x, y).getLinear().g;
                partial += light > 0.02F && light < 0.98F ? 1 : 0;
            }
        }
        return partial;
    };
    // clang-format on

    // The right edge of the wall, ten meters from its middle, passes through the middle of the view.
    // clang-format off
    const auto placeWall = [](float angle) {
        return math::Mat4::compose({-10.0F * std::cos(angle), -10.0F * std::sin(angle), -2.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, angle), {1.0F, 1.0F, 1.0F});
    };
    // clang-format on
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(false), .materials = {white}, .transform = placeWall(0.08F)});
    const graphics::Image leaning = readScene();
    EXPECT_GT(countPartial(leaning), kSize / 2);
    expectColor(leaning, 2, kSize / 2, math::Color::white());
    expectColor(leaning, kSize - 3, kSize / 2, math::Color::black());

    world->setTransform(wall, placeWall(0.0F));
    const graphics::Image upright = readScene();
    EXPECT_EQ(countPartial(upright), 0);
}

// A white square turned so its sides rise 4 pixels over 5 and fall 5 over 4, as lines close to the diagonal do, comes out of subpixel morphological antialiasing with each pixel along its sides and at its corners near the share of the pixel that the square covers, closer than the search without diagonals takes it, which bends the line at every stair, while its corners stay closer to the square than the stairs of one frame, and no farther from it than the search without diagonals keeps them, since a run of stairs that reaches a corner of the square ends there instead of leaning on into the other side.
TEST_P(GpuRenderer3DTest, RebuildsTheSlantedSidesAndTheCornersOfASquareToTheShareOfEachPixelThatItCoversWithSmaa) {
    constexpr float kHalfSide = 15.0F;
    constexpr int kSamples = 16;
    const math::Vec2 middle{0.3F, -0.2F};
    const float turn = std::atan2(4.0F, 5.0F);
    const math::Vec2 along{std::cos(turn), std::sin(turn)};
    const math::Vec2 across{-along.y, along.x};

    // The orthographic view spans one meter in each pixel, with the middle of the view at the corner of four pixels.
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = static_cast<float>(kSize);
    camera.samples = 1;
    graphics3d::MeshData3D data;
    for (const math::Vec2 corner : {math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{1.0F, 1.0F}, math::Vec2{-1.0F, 1.0F}}) {
        const math::Vec2 place = middle + along * (corner.x * kHalfSide) + across * (corner.y * kHalfSide);
        data.positions.push_back({place.x, place.y, 0.0F});
    }

    data.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {white}}));

    // The share of each pixel that the square covers, from a grid of points in the pixel, whose rows run down from the top of the view.
    std::vector<float> covered(static_cast<std::size_t>(kSize * kSize));
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            int inside = 0;
            for (int row = 0; row < kSamples; ++row) {
                for (int column = 0; column < kSamples; ++column) {
                    const math::Vec2 point{static_cast<float>(x - kSize / 2) + (static_cast<float>(column) + 0.5F) / kSamples, static_cast<float>(kSize / 2 - y) - (static_cast<float>(row) + 0.5F) / kSamples};
                    const math::Vec2 offset = point - middle;
                    inside += std::abs(math::Vec2::dot(offset, along)) < kHalfSide && std::abs(math::Vec2::dot(offset, across)) < kHalfSide ? 1 : 0;
                }
            }

            covered[static_cast<std::size_t>(y * kSize + x)] = static_cast<float>(inside) / static_cast<float>(kSamples * kSamples);
        }
    }

    // The mean difference over the pixels that the sides cross, and the largest over the pixels at the four corners.
    // clang-format off
    const auto measure = [&covered, &middle, &along, &across](const graphics::Image& image) {
        float sum = 0.0F;
        int count = 0;
        float corners = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float expected = covered[static_cast<std::size_t>(y * kSize + x)];
                const float difference = std::abs(readLight(image, x, y) - expected);
                if (expected > 0.0F && expected < 1.0F) {
                    sum += difference;
                    ++count;
                }

                const math::Vec2 offset = math::Vec2{static_cast<float>(x - kSize / 2) + 0.5F, static_cast<float>(kSize / 2 - y) - 0.5F} - middle;
                const bool corner = std::abs(std::abs(math::Vec2::dot(offset, along)) - kHalfSide) < 1.5F && std::abs(std::abs(math::Vec2::dot(offset, across)) - kHalfSide) < 1.5F;
                corners = corner ? std::max(corners, difference) : corners;
            }
        }

        return std::pair{sum / static_cast<float>(count), corners};
    };
    // clang-format on

    const auto [aliased, aliasedCorners] = measure(readScene());
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    methods.push_back(renderer.addAntialiasing("orthogonal", std::make_shared<graphics3d::Smaa3D>(fixture->engine().getGraphics(), graphics3d::Smaa3D::Options{.diagonalSteps = 0})));
    camera.antialiasing = "orthogonal";
    const auto [orthogonal, orthogonalCorners] = measure(readScene());
    camera.antialiasing = "smaa";
    const auto [diagonal, diagonalCorners] = measure(readScene());

    // The stairs of one frame miss the share of each pixel by about a fifth, the line through each stair by about a tenth, and the line through each run of stairs by about a twentieth, while the corners stay closer to the square than the stairs.
    EXPECT_GT(aliased, 0.15F);
    EXPECT_LT(orthogonal, aliased * 0.7F);
    EXPECT_LT(diagonal, 0.07F);
    EXPECT_LT(diagonal, orthogonal * 0.7F);
    EXPECT_LT(orthogonalCorners, aliasedCorners);
    EXPECT_LT(diagonalCorners, aliasedCorners);
    EXPECT_LE(diagonalCorners, orthogonalCorners);
}

// Tiles that shade at rates of their own keep the look of a view whose texture changes from pixel to pixel along its width on one side and along its height on the other, since each tile gives up only the side along which its light stays the same, while a camera that allows the whole contrast blurs the lines.
TEST_P(GpuRenderer3DTest, KeepsTheLinesOfATextureInTheTilesThatShadeAtRatesOfTheirOwn) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const std::vector<graphics3d::Capabilities3D::Feature> features = renderer.getCapabilities().features;
    const auto rates = std::ranges::find(features, graphics3d::Degradation3D::Kind::VariableRateShading, &graphics3d::Capabilities3D::Feature::kind);
    ASSERT_NE(rates, features.end());
    if (rates->support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << rates->support.reason;
    }

    graphics::Image lines(kSize, kSize);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = (x < kSize / 2 ? x : y) % 2 == 0 ? 0.7F : 0.5F;
            lines.setPixel(x, y, {.r = light, .g = light, .b = light, .a = 1.0F});
        }
    }

    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(lines, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColorTexture = texture, .roughness = 1.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {material}, .transform = getSquare({kSize * 0.5F, kSize * 0.5F}, kSize * 0.5F)}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    camera.samples = 1;
    const graphics::Image whole = readScene();

    camera.variableRateShading = true;
    expectSameImage(readScene({}, kSettleFrames), whole);
    camera.shadingRateContrast = 1.0F;
    EXPECT_GT(countChangedPixels(readScene({}, kSettleFrames), whole), kSize * kSize / 4);
}

// A leaning edge drawn at twice the size of its area averages two by two pixels into each pixel, so its stairs take steps of partial light while the inside and the outside of the wall keep theirs, and drawn below it the edge takes the look of each upscaling.
TEST_P(GpuRenderer3DTest, SmoothsALeaningEdgeAtTwiceTheResolutionAndUpscalesItBelow) {
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    // clang-format off
    const auto countPartial = [](const graphics::Image& image) {
        int partial = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float light = image.getPixel(x, y).getLinear().g;
                partial += light > 0.02F && light < 0.98F ? 1 : 0;
            }
        }
        return partial;
    };
    // clang-format on

    constexpr float kAngle = 0.08F;
    const math::Mat4 place = math::Mat4::compose({-10.0F * std::cos(kAngle), -10.0F * std::sin(kAngle), -2.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, kAngle), {1.0F, 1.0F, 1.0F});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {white}, .transform = place}));
    const graphics::Image plain = readScene();
    EXPECT_EQ(countPartial(plain), 0);

    camera.resolutionScale = 2.0F;
    const graphics::Image supersampled = readScene();
    EXPECT_GE(countPartial(supersampled), kSize / 2);
    expectColor(supersampled, 2, kSize / 2, math::Color::white());
    expectColor(supersampled, kSize - 3, kSize / 2, math::Color::black());

    camera.resolutionScale = 0.5F;
    const graphics::Image stretched = readScene();
    EXPECT_GE(countPartial(stretched), kSize / 2);
    expectColor(stretched, 2, kSize / 2, math::Color::white());
    expectColor(stretched, kSize - 3, kSize / 2, math::Color::black());

    // The upscaling along edges leaves fewer pixels between the wall and the dark than the stretch does, without a ring on either side.
    camera.upscaling = graphics3d::Camera3D::Upscaling::Sharp;
    const graphics::Image rebuilt = readScene();
    EXPECT_LT(countPartial(rebuilt), countPartial(stretched));
    expectColor(rebuilt, 2, kSize / 2, math::Color::white());
    expectColor(rebuilt, kSize - 3, kSize / 2, math::Color::black());

    // The samples that the jitter spreads over the frames rebuild at half the size the edge that a view of twice the size averages, closer than the filters of one frame come to it.
    camera.upscaling = graphics3d::Camera3D::Upscaling::Temporal;
    camera.antialiasing = "temporal";
    camera.sharpness = 0.0F;
    const graphics::Image gathered = readScene({}, kSettleFrames);
    // clang-format off
    const auto measureError = [&](const graphics::Image& image) {
        float error = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                error += std::abs(image.getPixel(x, y).getLinear().g - supersampled.getPixel(x, y).getLinear().g);
            }
        }
        return error;
    };
    // clang-format on
    EXPECT_LT(measureError(gathered), measureError(stretched) * 0.6F);
    EXPECT_LT(measureError(gathered), measureError(rebuilt));
    expectColor(gathered, 2, kSize / 2, math::Color::white());
    expectColor(gathered, kSize - 3, kSize / 2, math::Color::black());
    camera.antialiasing.clear();

    // A fixed height of a quarter of the area shows each pixel of the view as a square of four by four pixels of one color.
    camera.upscaling = graphics3d::Camera3D::Upscaling::Nearest;
    camera.renderHeight = kSize / 4;
    const graphics::Image squares = readScene();
    EXPECT_EQ(countPartial(squares), 0);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            ASSERT_EQ(squares.getPixel(x, y), squares.getPixel(x / 4 * 4, y / 4 * 4)) << x << " " << y;
        }
    }
}

// A white box that slides across a black view under temporal antialiasing leaves no trail: a pixel that the box left a few pixels behind is black again, since the history is clipped to the light around each pixel, and the box itself stays white where it moves along its own motion.
TEST_P(GpuRenderer3DTest, LeavesNoTrailBehindASurfaceThatMovesUnderTemporalAntialiasing) {
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const graphics3d::MeshInstance3D box = world->add({.mesh = makeCube(0.8F), .materials = {white}});
    camera.samples = 1;
    camera.antialiasing = "temporal";

    const float place = slide([this, box](float x) { world->setTransform(box, math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})); });
    const graphics::Image image = readTarget(target);

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 behind = camera.project({place - 1.5F, 0.0F, 0.4F}, destination);
    const math::Vec3 start = camera.project({-1.5F, 0.0F, 0.4F}, destination);
    expectColor(image, static_cast<int>(behind.x), kSize / 2, math::Color::black());
    expectColor(image, static_cast<int>(start.x), kSize / 2, math::Color::black());
    const math::Vec3 inside = camera.project({place - 0.1F, 0.0F, 0.4F}, destination);
    expectColor(image, static_cast<int>(inside.x), kSize / 2, math::Color::white());
}

// A floor and a cube under a sun with shadows and temporal antialiasing look the same in the frame that follows a move of the origin of their world by a kilometer, once the camera moved with it: nothing jumps, the shadow stays and the smooth edges keep the frames they gathered, as they do when nothing happened.
TEST_P(GpuRenderer3DTest, KeepsItsImageAsTheOriginOfTheWorldMoves) {
    addFilterScene();
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.4F, -1.0F, -0.3F}.getNormalized(), .castsShadows = castsShadows()}));
    camera.samples = 1;
    camera.antialiasing = "temporal";
    drawUntilKept();
    const graphics::Image before = readTarget(target);

    const math::DVec3 offset{1024.0, 0.0, -512.0};
    world->setOrigin(offset);
    camera.shiftOrigin(offset);
    const graphics::Image after = readTarget(target);

    // The positions round at other places around the new origin, which may turn one sample of the edge of the shadow, while an edge that lost its gathered frames differs by far more.
    constexpr float kEdgeSample = 0.05F;
    float farthest = 0.0F;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            farthest = std::max(farthest, std::abs(after.getPixel(x, y).g - before.getPixel(x, y).g));
        }
    }

    EXPECT_LT(farthest, kEdgeSample);
}

// A triangle that holds still under temporal antialiasing moves by no pixel in the motion image of the G-buffer, exactly, in every pixel it covers and in every frame of the jitter. Its corners lie off the grid of subpixels of every GPU, which snaps them to that grid as it rasterizes, so a motion measured from the pixel of each fragment would hold that snap, up to a thirty-second of a pixel on a GPU with the 4 bits of subpixels that Vulkan allows.
TEST_P(GpuRenderer3DTest, KeepsTheMotionOfAStillSurfaceAtZeroWhereTheGpuSnapsItsCorners) {
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(graphics3d::ViewEffect3D::kMotionFormat).render) {
        GTEST_SKIP() << "The device draws no half floats, which the motion image of the G-buffer holds.";
    }

    const auto probe = std::make_shared<test::MotionProbe>();
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const core::Connection probing = renderer.addPostEffect("motionProbe", probe);
    graphics3d::MeshData3D data;
    data.positions = {{-1.7319F, -1.4137F, 0.0F}, {1.9031F, -0.8713F, 0.0F}, {-0.2287F, 1.6459F, 0.0F}};
    data.indices = {0, 1, 2};
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {white}}));
    camera.samples = 1;
    camera.antialiasing = "temporal";
    camera.post.effects = {{"motionProbe"}};
    // clang-format off
    fixture->engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &renderer](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        renderer.render(world, camera);
        engine.getFrameComposer().endCapture();
    }));
    // clang-format on
    waitForView();

    // Each frame of the jitter places the corners at other subpixels, so every one of them reads its motion image.
    constexpr int kJitterFrames = 8;
    for (int frame = 0; frame < kJitterFrames; ++frame) {
        fixture->frames(1);
        const std::vector<float> pixels = probe->read(*fixture);
        ASSERT_FALSE(pixels.empty());

        // The blue channel holds the distance of the surface along the camera, about 4 meters, and stays 0 where no surface drew.
        int covered = 0;
        int moved = 0;
        std::string first;
        for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
            if (pixels[pixel + 2] <= 0.0F) {
                continue;
            }

            ++covered;
            if (pixels[pixel] == 0.0F && pixels[pixel + 1] == 0.0F) {
                continue;
            }

            if (moved == 0) {
                first = std::format("pixel {} moved by ({}, {}) pixels", pixel / 4, pixels[pixel], pixels[pixel + 1]);
            }

            ++moved;
        }

        EXPECT_GT(covered, kSize * kSize / 8) << "Frame " << frame + 1 << " drew the triangle into too few pixels of the motion image.";
        ASSERT_EQ(moved, 0) << "Frame " << frame + 1 << " moved " << moved << " of the " << covered << " pixels of the still triangle, where the " << first << ".";
    }
}

// The color vision of a view shows each color of the display through the matrix of the deficiency in linear light.
TEST_P(GpuRenderer3DTest, ShowsTheColorsThatADeficiencyOfColorVisionSees) {
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFFC04020U)});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {red}}));
    const math::Color light = math::Color::fromHex(0xFFC04020U).getLinear();
    for (const bool correct : {false, true}) {
        SCOPED_TRACE(correct ? "corrected" : "simulated");
        const graphics3d::ColorVision3D::Options options{.vision = graphics::ColorVision::Kind::Deuteranopia, .correct = correct};
        const graphics::ColorVision::Matrix matrix = graphics::ColorVision::getMatrix(options.vision, options.correct);
        std::array<float, 3> seen{};
        for (std::size_t row = 0; row < seen.size(); ++row) {
            seen[row] = std::clamp(matrix[row][0] * light.r + matrix[row][1] * light.g + matrix[row][2] * light.b, 0.0F, 1.0F);
        }

        camera.post.effects = {{.name = "colorVision", .settings = graphics3d::PostSettings3D::of(options)}};
        expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({seen[0], seen[1], seen[2], 1.0F}));
    }
}

// A wall that turns from black to white in one frame flashes at full light without the flash reduction, comes up by a small step in each frame with it while the person asked the system for less motion, and light that stays white from the first frame of a view shows at once.
TEST_P(GpuRenderer3DTest, KeepsTheViewFromFlashingUnderReducedMotion) {
    const Device::Capabilities& capabilities = fixture->engine().getGraphics().getGpu().getCapabilities();
    if (!capabilities.getFormat(Device::PixelFormat::R16Float).render || !capabilities.getFormat(Device::PixelFormat::Rg16Float).render) {
        GTEST_SKIP() << "The device draws into no images of half floats, which hold the brightness that the flash reduction follows.";
    }

    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(false), .materials = {white}});
    camera.post.effects = {{"flashReduction"}};
    // clang-format off
    const auto flash = [this, wall] {
        world->setTint(wall, math::Color::black());
        int drawn = 0;
        return readLight(readScene([this, wall, &drawn](graphics2d::Renderer2D&) {
            if (++drawn == 2) {
                world->setTint(wall, math::Color::white());
            }
        }, 4), kSize / 2, kSize / 2);
    };
    // clang-format on
    EXPECT_NEAR(flash(), 1.0F, 0.01F);

    fixture->device().setAccessibilitySettings({.reducedMotion = true});
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 1.0F, 0.01F);
    const float dimmed = flash();
    EXPECT_GT(dimmed, 0.002F);
    EXPECT_LT(dimmed, 0.05F);
}

// A small square that glows at 50 times white on black, through a view without a curve, spreads a glow around itself with the bloom of the camera, which fades with the distance from the square and leaves the far corners dark, while without the bloom the black around it stays black. A threshold above the light of the square keeps it from glowing.
TEST_P(GpuRenderer3DTest, SpreadsTheGlowOfBrightLightWithTheBloomOfTheCamera) {
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .emissiveColor = math::Color::white(), .emissiveStrength = 50.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}, .transform = math::Mat4::compose({}, math::Quat::identity(), {0.02F, 0.02F, 1.0F})}));
    const graphics::Image plain = readScene();
    camera.post.effects = {{"bloom"}};
    const graphics::Image glowing = readScene();

    const int near = kSize / 2 + 6;
    const int far = kSize / 2 + 18;
    EXPECT_LT(readLight(plain, near, kSize / 2), 0.002F);
    EXPECT_GT(readLight(glowing, near, kSize / 2), 0.05F);
    EXPECT_GT(readLight(glowing, near, kSize / 2), readLight(glowing, far, kSize / 2));
    EXPECT_LT(readLight(glowing, 0, 0), 0.05F);
    expectColor(glowing, kSize / 2, kSize / 2, math::Color::white());

    graphics::Device& graphics = fixture->engine().getGraphics();
    const core::Connection high = fixture->engine().getService<haylen::graphics3d::Renderer3D>().addPostEffect("high", std::make_shared<graphics3d::Bloom3D>(graphics, graphics3d::Bloom3D::Options{.intensity = 0.2F, .threshold = 100.0F, .knee = 0.0F}));
    camera.post.effects = {{"high"}};
    EXPECT_LT(readLight(readScene(), near, kSize / 2), 0.002F);
}

// Two cameras that share the bloom of the renderer in one frame each draw it with the settings they give it: the left view gives it a threshold above the light of the square, so the square glows only in the right view, which leaves the bloom with its own options.
TEST_P(GpuRenderer3DTest, DrawsAnEffectWithTheSettingsOfEachCameraThatSharesIt) {
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .emissiveColor = math::Color::white(), .emissiveStrength = 50.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}, .transform = math::Mat4::compose({}, math::Quat::identity(), {0.02F, 0.02F, 1.0F})}));
    graphics3d::Camera3D left = camera;
    left.viewport = {0.0F, 0.0F, 0.5F, 1.0F};
    left.post.effects = {{.name = "bloom", .settings = graphics3d::PostSettings3D::of(graphics3d::Bloom3D::Options{.intensity = 0.2F, .threshold = 100.0F, .knee = 0.0F})}};
    graphics3d::Camera3D right = camera;
    right.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    right.post.effects = {{"bloom"}};
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    // clang-format off
    auto scene = std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        renderer.render(world, left);
        renderer.render(world, right);
        engine.getFrameComposer().endCapture();
    }, 2);
    // clang-format on
    fixture->engine().getService<core::SceneManager>().replace(scene);
    finishScene(*scene);
    const graphics::Image image = readTarget(target);

    const int near = 6;
    EXPECT_LT(readLight(image, kSize / 4 + near, kSize / 2), 0.002F);
    EXPECT_GT(readLight(image, kSize * 3 / 4 + near, kSize / 2), 0.05F);
    expectColor(image, kSize / 4, kSize / 2, math::Color::white());
    expectColor(image, kSize * 3 / 4, kSize / 2, math::Color::white());
}

// A point light off the middle of an empty view shows the glow of its flare at its place and a ghost past the middle of the view on the line from the light, and a wall that slides between the camera and the light hides the whole flare, whose points around the light then find a surface in front of it.
TEST_P(GpuRenderer3DTest, ShowsTheFlareOfALightAlongTheLineThroughTheMiddleUntilAWallHidesIt) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const math::Vec3 place{0.6F, 0.4F, -3.0F};
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 400.0F, .position = place, .lensFlare = true}));
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 light = camera.project(place, destination);
    const math::Vec2 middle{kSide * 0.5F, kSide * 0.5F};
    const math::Vec2 ghost = middle + (middle - math::Vec2{light.x, light.y}) * 0.5F;
    const graphics::Image plain = readScene();
    camera.post.effects = {{"lensFlares"}};
    const graphics::Image flared = readScene();

    EXPECT_LT(readLight(plain, static_cast<int>(light.x), static_cast<int>(light.y)), 0.002F);
    EXPECT_GT(readLight(flared, static_cast<int>(light.x), static_cast<int>(light.y)), 0.05F);
    EXPECT_GT(readLight(flared, static_cast<int>(ghost.x), static_cast<int>(ghost.y)), 0.002F);
    EXPECT_LT(readLight(flared, 2, 2), 0.002F);

    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {black}, .transform = math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {4.0F, 4.0F, 1.0F})}));
    const graphics::Image hidden = readScene();
    EXPECT_LT(readLight(hidden, static_cast<int>(light.x), static_cast<int>(light.y)), 0.002F);
    EXPECT_LT(readLight(hidden, static_cast<int>(ghost.x), static_cast<int>(ghost.y)), 0.002F);
}

// A sun of half a lux above a black ground that covers the lower half of the view glows at its place with its whole flare, a disc as bright as the sun times the intensity of the flare in its middle, the same on every graphics API, and the ground hides the flare once the sun sinks below its edge, so the points around a light read the depth where the light lies on every API and never at its mirror across the middle.
TEST_P(GpuRenderer3DTest, ShowsTheFlareOfTheSunAsBrightOnEveryApiAboveTheGroundThatHidesItBelow) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {black}, .transform = math::Mat4::compose({0.0F, -10.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const math::Vec3 high{0.2F, 0.3F, -1.0F};
    const graphics3d::LightInstance3D sun = world->addLight({.intensity = 0.5F, .direction = -high, .lensFlare = true});
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::LensFlares3D::Options options{.intensity = 0.8F, .elements = {{.distance = 0.0F, .size = 0.25F}}};
    const core::Connection glow = fixture->engine().getService<haylen::graphics3d::Renderer3D>().addPostEffect("glow", std::make_shared<graphics3d::LensFlares3D>(graphics, options));
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    camera.post.effects = {{"glow"}};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 above = camera.project(high * 100.0F, destination);
    const graphics::Image risen = readScene();

    // The disc of the glow is brightest at the place of the sun, where the middle of its pixel lies a share of a pixel from the middle of the disc.
    EXPECT_NEAR(readLight(risen, static_cast<int>(above.x), static_cast<int>(above.y)), 0.4F, 0.02F);
    EXPECT_LT(readLight(risen, 2, 2), 0.002F);

    const math::Vec3 low{0.2F, -0.3F, -1.0F};
    world->setLight(sun, {.intensity = 0.5F, .direction = -low, .lensFlare = true});
    const math::Vec3 below = camera.project(low * 100.0F, destination);
    const graphics::Image sunk = readScene();
    EXPECT_LT(readLight(sunk, static_cast<int>(below.x), static_cast<int>(below.y)), 0.002F);
}

// A sun right of the middle of an empty view glows through its light shafts around its place, a black wall over the left half of the view takes the shafts that the open sky casts past its edge, and a wall over the whole view hides the sky and every shaft.
TEST_P(GpuRenderer3DTest, CastsTheShaftsOfTheSunPastTheEdgeOfAWallUntilAWallHidesTheSky) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const math::Vec3 toward{0.3F, 0.1F, -1.0F};
    static_cast<void>(world->addLight({.intensity = 1.0F, .direction = -toward, .lightShafts = true}));
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 sun = camera.project(toward * 100.0F, destination);
    const auto row = static_cast<int>(sun.y);
    const graphics::Image plain = readScene();
    camera.post.effects = {{"lightShafts"}};
    const graphics::Image open = readScene();

    EXPECT_LT(readLight(plain, static_cast<int>(sun.x), row), 0.002F);
    EXPECT_GT(readLight(open, static_cast<int>(sun.x), row), 0.05F);

    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(true), .materials = {black}, .transform = math::Mat4::compose({-10.0F, 0.0F, -1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    const graphics::Image half = readScene();
    EXPECT_GT(readLight(half, static_cast<int>(sun.x), row), 0.05F);
    EXPECT_GT(readLight(half, kSide / 2 - 6, row), 0.002F);

    world->setTransform(wall, math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {4.0F, 4.0F, 1.0F}));
    const graphics::Image hidden = readScene();
    EXPECT_LT(readLight(hidden, static_cast<int>(sun.x), row), 0.002F);
    EXPECT_LT(readLight(hidden, kSide / 2 - 6, row), 0.002F);
}

// A thin black post left of the sun in a view of 512 pixels holds back the glow of the sky behind it, so the shafts along the row of the sun take one shadow of the post: the light only grows from the left edge of the view toward the sun, without the darker copies of the post that lookups with gaps between them would leave farther from the sun.
TEST_P(GpuRenderer3DTest, CastsOneShadowOfAThinPostAlongTheShaftsWithoutCopiesOfIt) {
    constexpr int kSide = 512;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const math::Vec3 toward{0.3F, 0.0F, -1.0F};
    static_cast<void>(world->addLight({.intensity = 1.0F, .direction = -toward, .lightShafts = true}));
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    camera.post.effects = {{"lightShafts"}};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 sun = camera.project(toward * 100.0F, destination);
    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {black}, .transform = math::Mat4::compose({0.2F, 0.0F, -1.0F}, math::Quat::identity(), {0.0008F, 0.1F, 1.0F})}));
    const graphics::Image image = readScene();

    // A step of one 8-bit level of light at the brightness of the shafts is about 0.003.
    const auto row = static_cast<int>(sun.y);
    float largestDrop = 0.0F;
    for (int x = 0; x + 1 < static_cast<int>(sun.x) - 4; ++x) {
        largestDrop = std::max(largestDrop, readLight(image, x, row) - readLight(image, x + 1, row));
    }

    EXPECT_GT(readLight(image, static_cast<int>(sun.x), row), 0.5F);
    EXPECT_LT(largestDrop, 0.004F);
}

// A background image of four bands, red, green, blue and white, four times as wide as the square view, fills the view by its fit behind a small triangle in the middle: stretched, all four bands show, covering, the green and blue bands of its middle fill the view, and contained, the bands fill a strip a quarter of the view high, with the clear color above and below it.
TEST_P(GpuRenderer3DTest, ShowsTheBackgroundImageBehindItsSurfacesByItsFit) {
    graphics::Image bands(4, 1);
    const std::array<math::Color, 4> colors{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF00FF00U), math::Color::fromHex(0xFF0000FFU), math::Color::white()};
    for (int x = 0; x < 4; ++x) {
        bands.setPixel(x, 0, colors[static_cast<std::size_t>(x)]);
    }

    const math::Color gray = math::Color::fromHex(0xFF808080U);
    const graphics3d::Material3D center = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = gray});
    static_cast<void>(world->add({.mesh = makeTriangle(), .materials = {center}, .transform = math::Mat4::compose({}, math::Quat::identity(), {0.1F, 0.1F, 0.1F})}));
    camera.clear = graphics3d::Camera3D::Clear::Image;
    camera.clearColor = math::Color::fromHex(0xFF202020U);
    camera.background.image = fixture->engine().getGraphics().createTexture(bands, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});

    camera.background.fit = graphics3d::Camera3D::BackgroundFit::Stretch;
    const graphics::Image stretched = readScene();
    for (int band = 0; band < 4; ++band) {
        expectColor(stretched, band * kSize / 4 + kSize / 8, 4, colors[static_cast<std::size_t>(band)]);
    }
    expectColor(stretched, kSize / 2, kSize / 2, gray);

    camera.background.fit = graphics3d::Camera3D::BackgroundFit::Cover;
    const graphics::Image covered = readScene();
    expectColor(covered, kSize / 4, 4, colors[1]);
    expectColor(covered, kSize * 3 / 4, kSize - 4, colors[2]);
    expectColor(covered, kSize / 2, kSize / 2, gray);

    camera.background.fit = graphics3d::Camera3D::BackgroundFit::Contain;
    const graphics::Image contained = readScene();
    expectColor(contained, kSize / 8, kSize / 2, colors[0]);
    expectColor(contained, kSize * 7 / 8, kSize / 2, colors[3]);
    expectColor(contained, kSize / 8, 4, camera.clearColor);
    expectColor(contained, kSize / 8, kSize - 4, camera.clearColor);
}

// A panorama of three columns, red behind on the left, green ahead and blue behind on the right, lies around the camera: the middle of the view shows green ahead, blue to the right and red to the left, a turn of the panorama by a quarter brings the blue column ahead, a panorama of the half turn shows its middle column ahead and the clear color behind, and the eye of the camera reads its half of a stereo image side by side and top and bottom.
TEST_P(GpuRenderer3DTest, ShowsAPanoramaBackgroundAroundTheCameraWithTheHalfOfItsEye) {
    const math::Color red = math::Color::fromHex(0xFFFF0000U);
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    const math::Color white = math::Color::white();
    const std::array<math::Color, 3> leftEye{red, green, blue};
    const std::array<math::Color, 3> rightEye{white, blue, red};
    graphics::Image mono(3, 1);
    graphics::Image sideBySide(6, 1);
    graphics::Image topAndBottom(3, 2);
    for (int x = 0; x < 3; ++x) {
        const auto column = static_cast<std::size_t>(x);
        mono.setPixel(x, 0, leftEye[column]);
        sideBySide.setPixel(x, 0, leftEye[column]);
        sideBySide.setPixel(x + 3, 0, rightEye[column]);
        topAndBottom.setPixel(x, 0, leftEye[column]);
        topAndBottom.setPixel(x, 1, rightEye[column]);
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture::Options sharp{.filter = graphics::Texture::Filter::Nearest, .mipmaps = false};
    camera.position = {};
    camera.clear = graphics3d::Camera3D::Clear::Image;
    camera.clearColor = math::Color::fromHex(0xFF202020U);
    camera.background.image = graphics.createTexture(mono, sharp);
    camera.background.projection = graphics3d::Camera3D::BackgroundProjection::Equirect360;
    expectColor(readScene(), kSize / 2, kSize / 2, green);

    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), -math::Math::kPi / 2.0F);
    expectColor(readScene(), kSize / 2, kSize / 2, blue);
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F);
    expectColor(readScene(), kSize / 2, kSize / 2, red);

    camera.rotation = math::Quat::identity();
    camera.background.rotation = math::Math::kPi / 2.0F;
    expectColor(readScene(), kSize / 2, kSize / 2, blue);

    camera.background.rotation = 0.0F;
    camera.background.projection = graphics3d::Camera3D::BackgroundProjection::Equirect180;
    expectColor(readScene(), kSize / 2, kSize / 2, green);
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi);
    expectColor(readScene(), kSize / 2, kSize / 2, camera.clearColor);

    camera.rotation = math::Quat::identity();
    camera.background.projection = graphics3d::Camera3D::BackgroundProjection::Equirect360;
    camera.background.image = graphics.createTexture(sideBySide, sharp);
    camera.background.layout = graphics3d::ImageLayout3D::SideBySide;
    expectColor(readScene(), kSize / 2, kSize / 2, green);
    camera.stereoEye = graphics3d::Camera3D::Eye::Right;
    expectColor(readScene(), kSize / 2, kSize / 2, blue);

    camera.background.image = graphics.createTexture(topAndBottom, sharp);
    camera.background.layout = graphics3d::ImageLayout3D::TopAndBottom;
    expectColor(readScene(), kSize / 2, kSize / 2, blue);
    camera.stereoEye = graphics3d::Camera3D::Eye::Left;
    expectColor(readScene(), kSize / 2, kSize / 2, green);
}

// The inside of a sphere whose faces look in shows a panorama of its material from its middle as the background does, and a material of a stereo image side by side gives the camera of each eye its half.
TEST_P(GpuRenderer3DTest, ShowsAStereoPanoramaOnTheInsideOfASphereByTheEyeOfTheCamera) {
    graphics::Image sideBySide(6, 1);
    const std::array<math::Color, 6> colors{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF00FF00U), math::Color::fromHex(0xFF0000FFU), math::Color::white(), math::Color::fromHex(0xFFFFFF00U), math::Color::fromHex(0xFFFF00FFU)};
    for (int x = 0; x < 6; ++x) {
        sideBySide.setPixel(x, 0, colors[static_cast<std::size_t>(x)]);
    }

    const graphics::Texture image = fixture->engine().getGraphics().createTexture(sideBySide, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const graphics3d::Material3D panorama = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = image, .imageLayout = graphics3d::ImageLayout3D::SideBySide});
    const graphics3d::Mesh3D sphere = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::sphere({.radius = 10.0F, .widthSegments = 48, .heightSegments = 24, .inward = true}));
    static_cast<void>(world->add({.mesh = sphere, .materials = {panorama}}));
    camera.position = {};
    camera.farPlane = 100.0F;

    expectColor(readScene(), kSize / 2, kSize / 2, colors[1]);
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), -math::Math::kPi / 2.0F);
    expectColor(readScene(), kSize / 2, kSize / 2, colors[2]);
    camera.stereoEye = graphics3d::Camera3D::Eye::Right;
    expectColor(readScene(), kSize / 2, kSize / 2, colors[5]);
}

// A surface of the overlay queue draws over an opaque wall in front of it, and two of them draw from back to front, so the nearer one shows.
TEST_P(GpuRenderer3DTest, DrawsTheOverlayQueueOverEverySurface) {
    triangle = makeTriangle();
    addAt(triangle, 1.0F, math::Color::fromHex(0xFFFF0000U));
    const graphics3d::Material3D far = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF0000FFU), .overlay = true});
    const graphics3d::Material3D near = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF00FF00U), .overlay = true});
    static_cast<void>(world->add({.mesh = triangle, .materials = {near}, .transform = math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {0.5F, 0.5F, 0.5F})}));
    static_cast<void>(world->add({.mesh = triangle, .materials = {far}, .transform = math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const graphics::Image image = readScene();

    expectColor(image, kSize / 2, kSize / 2, math::Color::fromHex(0xFF00FF00U));
    expectColor(image, kSize / 2, kSize / 2 + 14, math::Color::fromHex(0xFF0000FFU));
}

// An outline of 3 points draws around the silhouette of a cube in its color where the cube is in sight, at its hidden opacity over the wall that hides the other half of the cube, and leaves the cube itself and what lies farther than its width untouched.
TEST_P(GpuRenderer3DTest, DrawsTheOutlineOfAnInstanceInSightAndFainterBehindAWall) {
    const graphics3d::Mesh3D cube = makeCube(1.0F);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFFFF0000U)});
    const graphics3d::Material3D blue = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF0000FFU)});
    const math::Color yellow = math::Color::fromHex(0xFFFFFF00U);
    static_cast<void>(world->add({.mesh = cube, .materials = {red}, .outline = graphics3d::RenderWorld3D::Outline{.color = yellow, .width = 3.0F, .hiddenOpacity = 0.5F}}));
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {blue}, .transform = math::Mat4::compose({10.0F, 0.0F, 1.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const graphics::Image image = readScene();

    // The cube spans the middle of the row alike on both sides, so its right edge, which the wall hides, mirrors the left one. Its left edge is the first red pixel, past the yellow of the outline.
    const int row = kSize / 2;
    int left = 0;
    while (left < kSize / 2 && (image.getPixel(left, row).r < 0.9F || image.getPixel(left, row).g > 0.1F)) {
        ++left;
    }

    ASSERT_LT(left, kSize / 2) << "The cube does not show on the left half of the image.";
    const int right = kSize - 1 - left;
    expectColor(image, left + 2, row, math::Color::fromHex(0xFFFF0000U));
    expectColor(image, left - 2, row, yellow);
    expectColor(image, left - 6, row, math::Color::black());
    expectColor(image, right + 2, row, math::Color{.r = 0.5F, .g = 0.5F, .b = 0.5F, .a = 1.0F});
    expectColor(image, right - 2, row, math::Color::fromHex(0xFF0000FFU));
    expectColor(image, right + 6, row, math::Color::fromHex(0xFF0000FFU));
}

// The edge lines draw one line of their color along the border of two instances of one plane, which neither the depth nor the normals show, and none there once the borders of the instances draw none.
TEST_P(GpuRenderer3DTest, DrawsAnEdgeLineBetweenTwoInstancesOfOnePlane) {
    addSplitWall(0.0F);
    // clang-format off
    const auto countLines = [this](bool instances) {
        camera.post.effects = {{.name = "edgeLines", .settings = graphics3d::PostSettings3D::of(graphics3d::EdgeLines3D::Options{.color = math::Color::fromHex(0xFF00FF00U), .width = 1.0F, .instances = instances})}};
        const graphics::Image image = readScene();
        std::vector<int> columns;
        for (int x = 0; x < kSize; ++x) {
            if (image.getPixel(x, kSize / 2).g > 0.5F) {
                columns.push_back(x);
            }
        }
        return columns;
    };
    // clang-format on
    const std::vector<int> lines = countLines(true);
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_NEAR(lines.front(), kSize / 2, 1);
    EXPECT_TRUE(countLines(false).empty());
}

// The border of a red and a blue wall stays sharp in the focus of each mode of the depth of field and mixes both colors out of it. A card in focus keeps its edge in front of a blurred wall, and a card in front of the focus spreads its color over the sharp wall behind it.
TEST_P(GpuRenderer3DTest, BlursWhatLiesOutOfTheFocusOfTheDepthOfField) {
    using Depth = graphics3d::DepthOfField3D;
    const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.filter) {
        GTEST_SKIP() << "The device draws or filters no images of half floats, which hold the light and the blur of a depth of field.";
    }

    constexpr int kMiddle = kSize / 2;
    addSplitWall(0.0F);
    // clang-format off
    const auto readMix = [this](const Depth::Options& options, int row) {
        const graphics::Image image = readWith("depthOfField", graphics3d::PostSettings3D::of(options));
        return std::min(image.getPixel(kMiddle - 1, row).getLinear().b, image.getPixel(kMiddle, row).getLinear().r);
    };
    // clang-format on
    constexpr float kSharp = 0.01F;
    constexpr float kBlurred = 0.1F;
    EXPECT_LT(readMix({.focusDistance = 6.0F, .maxBlur = 0.05F}, kMiddle), kSharp);
    EXPECT_GT(readMix({.focusDistance = 2.0F, .farTransition = 1.0F, .maxBlur = 0.05F}, kMiddle), kBlurred);
    EXPECT_GT(readMix({.focusDistance = 20.0F, .nearTransition = 1.0F, .maxBlur = 0.05F}, kMiddle), kBlurred);

    const Depth::Options band{.mode = Depth::Mode::TiltShift, .maxBlur = 0.05F};
    EXPECT_LT(readMix(band, kMiddle), kSharp);
    EXPECT_GT(readMix(band, 2), kBlurred);

    // The aperture, the time of the shutter and the sensitivity give the light of the view as it is.
    camera.physical = graphics3d::Camera3D::Physical{.focalLength = 85.0F, .aperture = 1.0F, .shutterTime = 1.2F, .iso = 100.0F};
    EXPECT_LT(readMix({.mode = Depth::Mode::Physical, .focusDistance = 6.0F, .maxBlur = 0.05F}, kMiddle), kSharp);
    EXPECT_GT(readMix({.mode = Depth::Mode::Physical, .focusDistance = 2.0F, .maxBlur = 0.05F}, kMiddle), kBlurred);
    camera.physical.reset();

    world = std::make_shared<graphics3d::RenderWorld3D>();
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    addAt(makeWall(false), -2.0F, blue);
    addSquare({0.0F, static_cast<float>(kMiddle)}, static_cast<float>(kMiddle), green);
    const graphics::Image cardInFocus = readWith("depthOfField", graphics3d::PostSettings3D::of(Depth::Options{.focusDistance = 4.0F, .focusRange = 0.5F, .farTransition = 1.0F, .maxBlur = 0.05F}));
    expectColor(cardInFocus, kMiddle - 3, kMiddle, green);
    expectColor(cardInFocus, kMiddle + 6, kMiddle, blue);
    const graphics::Image wallInFocus = readWith("depthOfField", graphics3d::PostSettings3D::of(Depth::Options{.focusDistance = 6.0F, .focusRange = 0.5F, .nearTransition = 1.0F, .maxBlur = 0.05F}));
    EXPECT_GT(readLight(wallInFocus, kMiddle + 1, kMiddle), kBlurred);
    expectColor(wallInFocus, kMiddle + 8, kMiddle, blue);
}

// A square that jumps from side to side by 8 pixels in every frame smears its edges along its way with the motion blur, while a square that holds still in the same view keeps them sharp.
TEST_P(GpuRenderer3DTest, BlursEachObjectAlongItsOwnMotion) {
    if (!fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(graphics3d::ViewEffect3D::kMotionFormat).render) {
        GTEST_SKIP() << "The device draws no half floats, which the motion image of the G-buffer holds.";
    }

    constexpr int kMovingRow = 14;
    constexpr int kStillRow = 50;
    constexpr float kReach = 10.0F;
    constexpr float kJump = 4.0F;
    const graphics3d::MeshInstance3D moving = addSquare({kSize * 0.5F - kJump, static_cast<float>(kMovingRow)}, kReach, math::Color::white());
    addSquare({kSize * 0.5F, static_cast<float>(kStillRow)}, kReach, math::Color::white());
    // clang-format off
    const auto countSmeared = [](const graphics::Image& image, int row) {
        int smeared = 0;
        for (int x = 0; x < kSize; ++x) {
            const float light = readLight(image, x, row);
            smeared += light > 0.05F && light < 0.95F ? 1 : 0;
        }
        return smeared;
    };
    const auto readMoving = [this, moving] {
        int drawn = 0;
        return readScene([this, moving, &drawn](graphics2d::Renderer2D&) {
            const float jump = ++drawn % 2 == 0 ? -kJump : kJump;
            world->setTransform(moving, getSquare({kSize * 0.5F + jump, static_cast<float>(kMovingRow)}, kReach));
        }, 4);
    };
    // clang-format on
    camera.samples = 1;
    EXPECT_EQ(countSmeared(readMoving(), kMovingRow), 0);

    camera.post.effects = {{.name = "motionBlur", .settings = graphics3d::PostSettings3D::of(graphics3d::MotionBlur3D::Options{.intensity = 1.0F, .maxLength = 0.25F})}};
    const graphics::Image blurred = readMoving();
    EXPECT_GE(countSmeared(blurred, kMovingRow), 4);
    EXPECT_EQ(countSmeared(blurred, kStillRow), 0);

    // A wind that turns around in every frame sways the top of a plant, whose motion comes from the parameters that the frame before drew, however often the app wrote them, and ends with the wind.
    constexpr int kSwayingRow = 25;
    constexpr float kSwing = 0.8F;
    const math::DVec3 offset{64.0, 0.0, 0.0};
    graphics3d::Material3D foliage = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .shader = fixture->engine().getService<graphics3d::Graphics3DPlugin>().getShaders().getSurface("foliage")});
    foliage.set("foliage_color", math::Color::white());
    foliage.set("foliage_bend", std::array{5.0F, 1.0F, 0.0F, 1.0F});
    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {foliage}, .transform = getSquare({kSize * 0.5F, kSize * 0.5F}, kReach)}));
    graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    int drawn = 0;
    // clang-format off
    const graphics::Image swaying = readScene([&renderer, &drawn](graphics2d::Renderer2D&) {
        const float side = ++drawn % 2 == 0 ? -1.0F : 1.0F;
        graphics3d::Wind3D wind{.direction = {0.0F, 0.0F, 1.0F}, .strength = kSwing, .gustStrength = 0.0F, .flutter = 0.0F};
        wind.writeTo(renderer);
        wind.direction = {side, 0.0F, 0.0F};
        wind.writeTo(renderer);
    }, 4);
    // clang-format on
    EXPECT_GE(countSmeared(swaying, kSwayingRow), 4);
    EXPECT_EQ(countSmeared(readScene(), kSwayingRow), 0);

    // A plant that leans away from a bender stands still as the origin of the world moves with everything in it.
    graphics3d::Wind3D wind{.strength = 0.0F};
    wind.benders[0] = {.center = {-0.1F, 0.0F, 0.0F}, .radius = 1.0F};
    wind.writeTo(renderer);
    drawUntilKept();
    world->setOrigin(offset);
    camera.shiftOrigin(offset);
    wind.shiftOrigin(offset);
    wind.writeTo(renderer);
    EXPECT_EQ(countSmeared(readTarget(target), kSwayingRow), 0);
}

// A radial blur that zooms spreads a white square away from the center of the view and leaves its middle white, and one that spins mixes the border of two walls the more the farther it lies from the center.
TEST_P(GpuRenderer3DTest, BlursAroundTheCenterOfTheViewAndTowardIt) {
    using Radial = graphics3d::RadialBlur3D;
    constexpr int kMiddle = kSize / 2;
    addSquare({kSize * 0.5F, kSize * 0.5F}, 8.0F, math::Color::white());
    const graphics::Image zoomed = readWith("radialBlur", graphics3d::PostSettings3D::of(Radial::Options{.mode = Radial::Mode::Zoom, .strength = 0.5F}));
    EXPECT_GT(readLight(zoomed, kMiddle + 10, kMiddle), 0.2F);
    expectColor(zoomed, kMiddle + 2, kMiddle, math::Color::white());
    expectColor(zoomed, kMiddle + 24, kMiddle, math::Color::black());

    world = std::make_shared<graphics3d::RenderWorld3D>();
    addSplitWall(0.0F);
    const graphics::Image spun = readWith("radialBlur", graphics3d::PostSettings3D::of(Radial::Options{.mode = Radial::Mode::Spin, .strength = 0.3F}));
    EXPECT_GT(spun.getPixel(kMiddle, 4).getLinear().r, 0.1F);
    EXPECT_GT(spun.getPixel(kMiddle - 1, 4).getLinear().b, 0.1F);
    expectColor(spun, kMiddle + 3, kMiddle, math::Color::fromHex(0xFF0000FFU));
    expectColor(spun, kMiddle - 4, kMiddle, math::Color::fromHex(0xFFFF0000U));
}

// The bend of the lens keeps a view whose red grows evenly to the right filled from edge to edge, without a fold or a border that repeats: an image that bulges out grows in its middle and shrinks toward its edges, and one that pinches in does the opposite.
TEST_P(GpuRenderer3DTest, BendsTheViewAsALensWhileItFillsTheView) {
    const float half = getPlace({static_cast<float>(kSize), 0.0F}).x;
    graphics3d::MeshData3D data;
    data.positions = {{-half, -half, 0.0F}, {half, -half, 0.0F}, {half, half, 0.0F}, {-half, half, 0.0F}};
    data.colors = {math::Color::black(), math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFFFF0000U), math::Color::black()};
    data.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {material}}));

    // The growth of the red over a few pixels, which is their share of the width without a bend.
    constexpr int kSpan = 6;
    constexpr int kMiddle = kSize / 2;
    constexpr float kEven = static_cast<float>(kSpan) / kSize;
    for (const float distortion : {-0.9F, -0.4F, 0.4F, 0.9F}) {
        SCOPED_TRACE(std::format("A distortion of {}.", distortion));
        const graphics::Image bent = readWith("lens", graphics3d::PostSettings3D::of(graphics3d::Lens3D::Options{.distortion = distortion}));
        // clang-format off
        const auto readGrowth = [&bent](int x, int y) { return bent.getPixel(x + kSpan, y).getLinear().r - bent.getPixel(x, y).getLinear().r; };
        // clang-format on
        const float inside = readGrowth(kMiddle - kSpan / 2, kMiddle);
        const float outside = readGrowth(kSize - 1 - kSpan, kMiddle);
        EXPECT_GT(inside, kEven * 0.3F);
        EXPECT_GT(outside, kEven * 0.3F);
        if (distortion < 0.0F) {
            EXPECT_LT(inside, outside * 0.9F);
        } else {
            EXPECT_LT(outside, inside * 0.9F);
        }

        for (int x = 0; x + kSpan < kSize; ++x) {
            EXPECT_GT(readGrowth(x, 1), 0.0F) << "The top row folds or repeats at " << x << ".";
        }
    }
}

// The lens splits the colors of a square away from the middle of the view, blue past its outer edge and red past its inner one, darkens the corners with its vignette and keeps the middle, sharpens the edge of a square, and its grain scatters the light of a wall around the light that it had.
TEST_P(GpuRenderer3DTest, LeavesTheMarksOfALensOnTheView) {
    using Lens = graphics3d::Lens3D;
    constexpr int kMiddle = kSize / 2;
    addSquare({50.0F, kSize * 0.5F}, 6.0F, math::Color::white());
    const graphics::Image split = readWith("lens", graphics3d::PostSettings3D::of(Lens::Options{.chromaticAberration = 0.1F}));
    const math::Color outer = split.getPixel(56, kMiddle);
    const math::Color inner = split.getPixel(43, kMiddle);
    EXPECT_GT(outer.b, 0.8F);
    EXPECT_LT(outer.r, 0.1F);
    EXPECT_GT(inner.r, 0.8F);
    EXPECT_LT(inner.b, 0.1F);

    world = std::make_shared<graphics3d::RenderWorld3D>();
    constexpr float kLight = 0.4F;
    const math::Color gray = math::Color::fromLinear({kLight, kLight, kLight, 1.0F});
    const graphics3d::MeshInstance3D square = addSquare({kSize * 0.5F, kSize * 0.5F}, 8.0F, gray);
    const graphics::Image sharpened = readWith("lens", graphics3d::PostSettings3D::of(Lens::Options{.sharpen = 1.0F}));
    EXPECT_NEAR(readLight(sharpened, kMiddle, kMiddle), kLight, kLightTolerance);
    EXPECT_NEAR(readLight(sharpened, kMiddle + 7, kMiddle), kLight * 1.25F, kLightTolerance);

    world->remove(square);
    addAt(makeWall(false), 0.0F, gray);
    const graphics::Image darkened = readWith("lens", graphics3d::PostSettings3D::of(Lens::Options{.vignette = 1.0F}));
    EXPECT_NEAR(readLight(darkened, kMiddle, kMiddle), kLight, kLightTolerance);
    EXPECT_LT(readLight(darkened, 1, 1), 0.01F);

    const graphics::Image grained = readWith("lens", graphics3d::PostSettings3D::of(Lens::Options{.grain = 0.5F}));
    float sum = 0.0F;
    float darkest = 1.0F;
    float brightest = 0.0F;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = readLight(grained, x, y);
            sum += light;
            darkest = std::min(darkest, light);
            brightest = std::max(brightest, light);
        }
    }

    EXPECT_LT(darkest, kLight * 0.75F);
    EXPECT_GT(brightest, kLight * 1.25F);
    EXPECT_NEAR(sum / (kSize * kSize), kLight, 0.02F);
}

// A cloth that starts level, held at the edge near the camera, hangs down in front of it once the physics ran. The dynamic mesh that takes its vertices and normals then covers the middle of the view, which was empty before, with the light of a flat wall, and nothing past the width of the cloth.
TEST_P(GpuRenderer3DTest, DrawsASoftBodyWhereItsVerticesMoved) {
    using SoftBody = physics3d::SoftBody3D;
    constexpr int kMiddle = kSize / 2;
    constexpr int kPastTheCloth = kMiddle + 18;
    const lighting3d::Light3D sun{.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}};
    static_cast<void>(world->addLight(sun));
    addLit(makeWall(true), math::Mat4::identity());
    const float lit = readLight(readScene(), kMiddle, kMiddle);

    physics3d::Physics3DPlugin& physics = fixture->engine().getService<physics3d::Physics3DPlugin>();
    const std::shared_ptr<nodes::World> nodesWorld = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<physics3d::PhysicsWorld3D> bodies = physics.createWorld(*nodesWorld, physics.getDefaultSettings());
    const std::shared_ptr<const physics3d::SoftBodyShape3D> shape = physics.createSoftBodyShape(physics3d::SoftBodyShape3D::Settings::cloth({.width = 2.0F, .height = 2.0F, .pin = physics3d::SoftBodyShape3D::Cloth::Pin::TopEdge}));
    const SoftBody cloth = bodies->addSoftBody({.shape = shape, .position = {0.0F, 1.0F, -1.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kPi * 0.5F), .linearDamping = 3.0F});

    // clang-format off
    const auto readVectors = [&cloth](SoftBody::VertexData which) {
        std::vector<float> values(cloth.getVertexCount() * 3);
        cloth.readVertices(which, values);
        std::vector<math::Vec3> vectors;
        for (std::size_t first = 0; first < values.size(); first += 3) {
            vectors.push_back({values[first], values[first + 1], values[first + 2]});
        }
        return vectors;
    };
    // clang-format on
    graphics3d::MeshData3D data;
    data.positions = readVectors(SoftBody::VertexData::Position);
    data.normals = readVectors(SoftBody::VertexData::Normal);
    for (const std::array<std::uint32_t, 3>& face : shape->getFaces()) {
        data.indices.insert(data.indices.end(), face.begin(), face.end());
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(graphics, data, {.dynamic = true});
    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->addLight(sun));
    addLit(mesh, math::Mat4::identity());
    EXPECT_LT(readLight(readScene(), kMiddle, kMiddle), 0.002F);

    constexpr int kSteps = 300;
    for (int step = 0; step < kSteps; ++step) {
        bodies->step(1.0F / 60.0F);
    }

    data.positions = readVectors(SoftBody::VertexData::Position);
    data.normals = readVectors(SoftBody::VertexData::Normal);
    playScene([&mesh, &graphics, &data](core::Engine&) { mesh.updateVertices(graphics, data, 0); }, 1);
    mesh.setBounds(cloth.getBounds());
    const graphics::Image hanging = readScene();
    EXPECT_NEAR(readLight(hanging, kMiddle, kMiddle), lit, 0.02F);
    EXPECT_NEAR(readLight(hanging, kMiddle, kMiddle + 10), lit, 0.02F);
    EXPECT_LT(readLight(hanging, kPastTheCloth, kMiddle), 0.002F);
}

// Each stylized effect gives a view of a red and a blue half the look that names it.
TEST_P(GpuRenderer3DTest, ShowsTheLookOfEachStylizedEffect) {
    addSplitWall(0.0F);
    constexpr int kMiddle = kSize / 2;
    constexpr int kLeft = kSize / 4;
    constexpr int kRight = kSize - 1 - kSize / 4;
    // clang-format off
    const auto readWith = [this](std::string_view name, graphics3d::PostSettings3D settings) {
        camera.post.effects = {{.name = std::string(name), .settings = std::move(settings)}};
        return readScene();
    };
    // clang-format on
    const math::Color red = math::Color::fromHex(0xFFFF0000U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);

    // The left half shows twice.
    const graphics::Image mirrored = readWith("mirror", graphics3d::PostSettings3D::of(graphics3d::Mirror3D::Options{}));
    expectColor(mirrored, kLeft, kMiddle, red);
    expectColor(mirrored, kRight, kMiddle, red);

    // A sepia color is warm wherever the view was red or blue, and a black fade covers the look.
    const graphics::Image sepia = readWith("colorLook", graphics3d::PostSettings3D::of(graphics3d::ColorLook3D::Options{.look = graphics3d::ColorLook3D::Look::Sepia}));
    EXPECT_GT(sepia.getPixel(kRight, kMiddle).r, sepia.getPixel(kRight, kMiddle).g);
    EXPECT_GT(sepia.getPixel(kRight, kMiddle).g, sepia.getPixel(kRight, kMiddle).b);
    expectColor(readWith("colorLook", graphics3d::PostSettings3D::of(graphics3d::ColorLook3D::Options{.fade = math::Color::black()})), kLeft, kMiddle, math::Color::black());

    // The blur mixes the halves over their border and leaves the middle of each as it is, while the bilateral one keeps the border.
    const graphics::Image blurred = readWith("blur", graphics3d::PostSettings3D::of(graphics3d::Blur3D::Options{.radius = 8.0F}));
    EXPECT_GT(blurred.getPixel(kMiddle - 2, kMiddle).b, 0.1F);
    EXPECT_GT(blurred.getPixel(kMiddle + 1, kMiddle).r, 0.1F);
    expectColor(blurred, kLeft, kMiddle, red);
    const graphics::Image smoothed = readWith("blur", graphics3d::PostSettings3D::of(graphics3d::Blur3D::Options{.mode = graphics3d::Blur3D::Mode::Bilateral, .radius = 8.0F}));
    expectColor(smoothed, kMiddle - 2, kMiddle, red);
    expectColor(smoothed, kMiddle + 1, kMiddle, blue);

    // The lines of the tube darken every fourth row between two bright ones, and its corners are darker than its middle.
    const graphics::Image tube = readWith("crt", graphics3d::PostSettings3D::of(graphics3d::Crt3D::Options{.scanlines = 1.0F, .lineHeight = 4.0F, .phosphors = 0.0F, .curvature = 0.0F}));
    const auto [darkest, brightest] = std::minmax({tube.getPixel(kLeft, kMiddle).r, tube.getPixel(kLeft, kMiddle + 1).r, tube.getPixel(kLeft, kMiddle + 2).r, tube.getPixel(kLeft, kMiddle + 3).r});
    EXPECT_GT(brightest - darkest, 0.2F);
    EXPECT_NEAR(tube.getPixel(kLeft, kMiddle).r, tube.getPixel(kLeft, kMiddle + 4).r, 0.02F);
    EXPECT_LT(tube.getPixel(0, 2).r, tube.getPixel(kLeft, kMiddle + 2).r);

    // The faults of a strong glitch change the view, and one of no strength leaves it as it is.
    const graphics::Image whole = readWith("glitch", graphics3d::PostSettings3D::of(graphics3d::Glitch3D::Options{.strength = 0.0F}));
    const graphics::Image broken = readWith("glitch", graphics3d::PostSettings3D::of(graphics3d::Glitch3D::Options{.strength = 1.0F, .rate = 0.0F, .slip = 0.5F}));
    int changed = 0;
    for (int y = 0; y < kSize; ++y) {
        expectColor(whole, kLeft, y, red);
        for (int x = 0; x < kSize; ++x) {
            changed += std::abs(broken.getPixel(x, y).r - whole.getPixel(x, y).r) > 0.2F ? 1 : 0;
        }
    }
    EXPECT_GT(changed, kSize);
}

// The effects of cells draw a view of a brightly lit ball, whose dots of ink leave paper between them, in cells: the pixelation in squares of one color, the posterization in the steps of its levels, the halftone in dots of its ink on its paper and the characters in their ink on their paper.
TEST_P(GpuRenderer3DTest, DrawsTheStylizedEffectsOfCells) {
    addLit(makeSphere(1.2F), math::Mat4::identity());
    static_cast<void>(world->addLight({.intensity = 2.0F * math::Math::kPi, .direction = math::Vec3{0.3F, -0.6F, -1.0F}.getNormalized()}));
    // clang-format off
    const auto readWith = [this](std::string_view name, graphics3d::PostSettings3D settings) {
        camera.post.effects = {{.name = std::string(name), .settings = std::move(settings)}};
        return readScene();
    };
    const auto count = [](const graphics::Image& image, const std::function<bool(math::Color)>& matches) {
        int matching = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                matching += matches(image.getPixel(x, y)) ? 1 : 0;
            }
        }
        return matching;
    };
    // clang-format on

    constexpr int kCell = 8;
    const graphics::Image cells = readWith("pixelation", graphics3d::PostSettings3D::of(graphics3d::Pixelation3D::Options{.size = static_cast<float>(kCell)}));
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            expectColor(cells, x, y, cells.getPixel(x - x % kCell, y - y % kCell));
        }
    }
    EXPECT_GT(cells.getPixel(kSize / 2, kSize / 2).g, 0.1F);

    const graphics::Image steps = readWith("posterize", graphics3d::PostSettings3D::of(graphics3d::Posterize3D::Options{.levels = 2, .dither = graphics3d::Posterize3D::Dither::Ordered}));
    const int white = count(steps, [](math::Color color) { return color.g > 0.99F; });
    EXPECT_GT(white, 0);
    EXPECT_EQ(white + count(steps, [](math::Color color) { return color.g < 0.01F; }), kSize * kSize);

    const math::Color ink = math::Color::fromHex(0xFF0000FFU);
    const math::Color paper = math::Color::fromHex(0xFFFFFF00U);
    const graphics::Image dots = readWith("halftone", graphics3d::PostSettings3D::of(graphics3d::Halftone3D::Options{.mode = graphics3d::Halftone3D::Mode::Dots, .size = 8.0F, .ink = ink, .paper = paper}));
    expectColor(dots, 1, 1, ink);
    EXPECT_GT(count(dots, [](math::Color color) { return color.r > 0.99F && color.b < 0.01F; }), 16);

    const graphics::Image text = readWith("ascii", graphics3d::PostSettings3D::of(graphics3d::Ascii3D::Options{.size = 8.0F, .colored = false, .ink = ink, .paper = paper}));
    expectColor(text, 1, 1, paper);
    const int written = count(text, [](math::Color color) { return color.b > 0.99F && color.r < 0.01F; });
    EXPECT_GT(written, 16);
    EXPECT_LT(written, kSize * kSize / 2);
}

// A bright wall that leaves the view leaves its light behind with the afterimage, which fades, and none while the person asked the system for less motion.
TEST_P(GpuRenderer3DTest, LeavesATrailBehindALightThatGoesAway) {
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(false), .materials = {white}});
    camera.post.effects = {{.name = "afterimage", .settings = graphics3d::PostSettings3D::of(graphics3d::Afterimage3D::Options{.persistence = 2.0F})}};
    // clang-format off
    const auto leave = [this, wall](int frames) {
        world->setTint(wall, math::Color::white());
        int drawn = 0;
        return readLight(readScene([this, wall, &drawn](graphics2d::Renderer2D&) {
            if (++drawn == 2) {
                world->setTint(wall, math::Color::black());
            }
        }, frames), kSize / 2, kSize / 2);
    };
    // clang-format on

    // The wall shows once the pipelines of the view compiled, so the light that goes away is there first.
    EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), 1.0F, 0.01F);
    const float early = leave(4);
    EXPECT_GT(early, 0.5F);
    EXPECT_LT(leave(24), early);

    fixture->device().setAccessibilitySettings({.reducedMotion = true});
    EXPECT_NEAR(leave(4), 0.0F, 0.01F);
}

// An outline takes a color of its own for the part behind a wall, and its glow fades out past its line.
TEST_P(GpuRenderer3DTest, DrawsTheGlowAndTheHiddenColorOfAnOutline) {
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFFFF0000U)});
    const graphics3d::Material3D blue = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF0000FFU)});
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {red}, .outline = graphics3d::RenderWorld3D::Outline{.color = green, .width = 3.0F, .hiddenOpacity = 1.0F, .hiddenColor = math::Color::white(), .glow = 8.0F}}));
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {blue}, .transform = math::Mat4::compose({10.0F, 0.0F, 1.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const graphics::Image image = readScene();

    const int row = kSize / 2;
    int left = 0;
    while (left < kSize / 2 && image.getPixel(left, row).r < 0.9F) {
        ++left;
    }

    ASSERT_LT(left, kSize / 2) << "The cube does not show on the left half of the image.";
    expectColor(image, left - 2, row, green);
    const float near = image.getPixel(left - 5, row).g;
    const float far = image.getPixel(left - 9, row).g;
    EXPECT_LT(near, 0.98F);
    EXPECT_GT(near, far);
    EXPECT_GT(far, 0.0F);
    expectColor(image, left - 14, row, math::Color::black());
    expectColor(image, kSize - 1 - left + 2, row, math::Color::white());
}

// The retro surface lands its vertices on the grid of the view, so the edges of a cube that a finer view would draw between two cells run along the cells.
TEST_P(GpuRenderer3DTest, LandsTheVerticesOfTheRetroSurfaceOnItsGrid) {
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("retro");
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    material.set("retro_color", std::array{1.0F, 1.0F, 1.0F, 1.0F});
    material.set("retro_settings", std::array{1.0F, 0.0F, 0.0F, 0.0F});
    static_cast<void>(world->add({.mesh = makeCube(1.3F), .materials = {material}}));
    // clang-format off
    const auto findEdge = [this, &material](float cells) {
        material.set("retro_grid", std::array{cells, cells, 0.0F, 0.0F});
        const graphics::Image image = readScene();
        int edge = 0;
        while (edge < kSize / 2 && image.getPixel(edge, kSize / 2).g < 0.5F) {
            ++edge;
        }
        return edge;
    };
    // clang-format on
    constexpr int kCells = 8;
    const int free = findEdge(0.0F);
    ASSERT_NE(free % (kSize / kCells), 0);
    ASSERT_LT(free, kSize / 2);
    EXPECT_EQ(findEdge(static_cast<float>(kCells)) % (kSize / kCells), 0);
}

// A pick finds the surface that each point shows: the copy of a batch, the wall behind the hole of a masked plate, the plate beside its hole and a marker that shows through the wall, each with the point of the world, and nothing beside the layers of the pick.
TEST_P(GpuRenderer3DTest, PicksTheSurfaceThatAPointShows) {
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the surfaces of a pick draw with.";
    }

    const auto placed = [](math::Vec3 position, float scale) { return math::Mat4::compose(position, math::Quat::identity(), {scale, scale, scale}); };
    const graphics3d::Mesh3D square = makeWall(false);
    const graphics3d::Material3D plain = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    graphics::Image half(2, 1);
    half.setPixel(0, 0, math::Color::transparent());
    half.setPixel(1, 0, math::Color::white());
    const graphics::Texture cut = fixture->engine().getGraphics().createTexture(half, {.filter = graphics::Texture::Filter::Nearest});
    const graphics3d::Material3D masked = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = cut, .alphaMode = graphics3d::Material3D::AlphaMode::Mask});
    const graphics3d::Material3D marker = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .depthTest = graphics3d::Material3D::DepthTest::Always, .overlay = true});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = square, .materials = {plain}, .transform = placed({0.0F, 0.0F, -2.0F}, 1.0F), .layers = 1U});
    const graphics3d::MeshInstance3D cubes = world->add({.mesh = makeCube(0.8F), .materials = {plain}});
    world->setBatch(cubes, std::vector{placed({-1.0F, -1.0F, 0.0F}, 1.0F), placed({1.0F, -1.0F, 0.0F}, 1.0F)});
    const graphics3d::MeshInstance3D plate = world->add({.mesh = square, .materials = {masked}, .transform = placed({0.0F, 1.0F, 0.0F}, 0.05F)});
    const graphics3d::MeshInstance3D pin = world->add({.mesh = square, .materials = {marker}, .transform = placed({2.0F, 1.5F, -3.0F}, 0.05F)});

    struct Case {
        const char* name;
        math::Vec3 target;
        graphics3d::MeshInstance3D instance;
        std::uint32_t copy = 0;
    };

    const std::array cases{Case{"First copy", {-1.0F, -1.0F, 0.4F}, cubes, 0}, Case{"Second copy", {1.0F, -1.0F, 0.4F}, cubes, 1}, Case{"Hole", {-0.4F, 1.5F, -2.0F}, wall}, Case{"Plate", {0.25F, 1.0F, 0.0F}, plate}, Case{"Marker", {2.0F, 1.5F, -3.0F}, pin}, Case{"Wall", {0.0F, 0.0F, -2.0F}, wall}};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    std::array<std::optional<graphics3d::Renderer3D::Pick>, cases.size()> found{};
    bool missed = false;
    const core::LifetimeSource owner;
    // clang-format off
    const auto pick = [&](math::Vec3 at, std::uint32_t layers, graphics3d::Renderer3D::PickCallback done) {
        const math::Vec3 seen = camera.project(at, destination);
        renderer.pick(world, camera, {.point = {seen.x, seen.y}, .destination = destination, .pixels = destination.getSize(), .layers = layers}, std::move(done), owner.getLifetime());
    };
    for (std::size_t index = 0; index < cases.size(); ++index) {
        pick(cases[index].target, 0xFFFFFFFFU, [&found, index](const core::Result<std::optional<graphics3d::Renderer3D::Pick>>& picked) {
            ASSERT_TRUE(picked.isOk()) << picked.getFailure().message;
            found[index] = picked.getValue();
        });
    }

    pick(cases.back().target, 2U, [&missed](const core::Result<std::optional<graphics3d::Renderer3D::Pick>>& picked) { missed = picked.isOk() && !picked.getValue(); });
    // clang-format on
    ASSERT_TRUE(fixture->frameUntil([&renderer] { return !renderer.isCapturing(); })) << "The picks never answered.";
    for (std::size_t index = 0; index < cases.size(); ++index) {
        SCOPED_TRACE(cases[index].name);
        ASSERT_TRUE(found[index].has_value());
        EXPECT_EQ(found[index]->instance, cases[index].instance);
        EXPECT_EQ(found[index]->copy, cases[index].copy);
        EXPECT_NEAR(math::Vec3::distance(found[index]->point, cases[index].target), 0.0F, 0.01F);
        const math::Vec3 seen = camera.project(cases[index].target, destination);
        const math::Ray3D ray = camera.getRay({seen.x, seen.y}, destination);
        EXPECT_NEAR(found[index]->distance, math::Vec3::distance(ray.origin, cases[index].target), 0.01F);
    }

    EXPECT_TRUE(missed);
}

// The near copies of a batch draw at their own level of detail and the far ones at theirs, as the same copies do as instances, and a pick answers with the number that the app gave the copy, whatever the order that the renderer keeps them in.
TEST_P(GpuRenderer3DTest, DrawsEachCopyOfABatchAtItsLevelAndPicksItByItsNumber) {
    using Material3D = graphics3d::Material3D;
    static constexpr std::uint32_t kCopies = 128;
    graphics3d::MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    data.submeshes = {{.firstIndex = 0, .indexCount = 6, .material = 0}};
    data.lods = {{.screenSize = 0.05F, .submeshes = {{.firstIndex = 0, .indexCount = 6, .material = 1}}}};
    const Material3D fine = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}, .doubleSided = true});
    const Material3D coarse = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = {0.0F, 0.0F, 1.0F, 1.0F}, .doubleSided = true});
    const graphics3d::Mesh3D square = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);

    // Every other copy stands near at the left and the ones between them far at the right, and half of each are mirrored, so every block holds copies of one distance.
    std::vector<math::Mat4> copies;
    for (std::uint32_t copy = 0; copy < kCopies; ++copy) {
        const auto column = static_cast<float>(copy / 2 % 8);
        const auto row = static_cast<float>(copy / 16);
        const float width = copy / 2 % 2 == 0 ? -1.0F : 1.0F;
        if (copy % 2 == 0) {
            copies.push_back(math::Mat4::compose({column * 0.25F - 2.0F, row * 0.4F - 1.4F, 0.0F}, math::Quat::identity(), {width * 0.2F, 0.3F, 1.0F}));
        } else {
            copies.push_back(math::Mat4::compose({column * 1.9F + 2.0F, row * 2.2F - 14.0F, -36.0F}, math::Quat::identity(), {width, 1.0F, 1.0F}));
        }
    }

    const graphics3d::MeshInstance3D field = world->add({.mesh = square, .materials = {fine, coarse}});
    world->setBatch(field, copies);
    const graphics::Image batched = readScene();
    world->setVisible(field, false);
    std::vector<graphics3d::MeshInstance3D> instances;
    for (const math::Mat4& copy : copies) {
        instances.push_back(world->add({.mesh = square, .materials = {fine, coarse}, .transform = copy}));
    }

    camera.cut();
    expectSameImage(batched, readScene());
    EXPECT_EQ(world->getLodLevel(instances[0]), 0U);
    EXPECT_EQ(world->getLodLevel(instances[1]), 1U);
    if (!samplesViewDepth()) {
        return;
    }

    for (const graphics3d::MeshInstance3D instance : instances) {
        world->remove(instance);
    }

    world->setVisible(field, true);
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const std::array<std::uint32_t, 4> chosen{0, 6, 90, 126};
    std::array<std::optional<graphics3d::Renderer3D::Pick>, chosen.size()> found{};
    const core::LifetimeSource owner;
    // clang-format off
    for (std::size_t index = 0; index < chosen.size(); ++index) {
        const math::Vec3 seen = camera.project(copies[chosen[index]].getTranslation(), destination);
        renderer.pick(world, camera, {.point = {seen.x, seen.y}, .destination = destination, .pixels = destination.getSize()}, [&found, index](const core::Result<std::optional<graphics3d::Renderer3D::Pick>>& picked) {
            ASSERT_TRUE(picked.isOk()) << picked.getFailure().message;
            found[index] = picked.getValue();
        }, owner.getLifetime());
    }
    // clang-format on

    ASSERT_TRUE(fixture->frameUntil([&renderer] { return !renderer.isCapturing(); })) << "The picks never answered.";
    for (std::size_t index = 0; index < chosen.size(); ++index) {
        ASSERT_TRUE(found[index].has_value());
        EXPECT_EQ(found[index]->instance, field);
        EXPECT_EQ(found[index]->copy, chosen[index]);
    }
}

// A view that draws the depth of its opaque surfaces before it lights them shows the same image as one that does not, with every surface lit once and no surface hidden by its own depth, also with logarithmic depth, whose depth every program takes from the position of the fragment, and through an orthographic projection, which keeps the depth of clip space with logarithmic depth.
TEST_P(GpuRenderer3DTest, DrawsTheSameImageWithADepthPrepass) {
    addLit(makeSphere(0.8F), math::Mat4::compose({0.4F, 0.0F, 0.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    addLit(makeCube(1.2F), math::Mat4::compose({-0.5F, 0.2F, 0.0F}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.6F), {1.0F, 1.0F, 1.0F}));
    addWall(makeWall(true), {});
    static_cast<void>(world->addLight({.direction = math::Vec3{0.3F, -0.6F, -1.0F}.getNormalized(), .castsShadows = true}));
    camera.farPlane = 100.0F;
    camera.orthographicSize = 3.0F;
    for (const graphics3d::Camera3D::Projection projection : {graphics3d::Camera3D::Projection::Perspective, graphics3d::Camera3D::Projection::Orthographic}) {
        for (const bool logarithmic : {false, true}) {
            SCOPED_TRACE(std::format("{} projection, {} depth", projection == graphics3d::Camera3D::Projection::Perspective ? "Perspective" : "Orthographic", logarithmic ? "logarithmic" : "linear"));
            camera.projection = projection;
            camera.logarithmicDepth = logarithmic;
            camera.depthPrepass = false;
            const graphics::Image plain = readScene();
            camera.depthPrepass = true;
            const graphics::Image prepassed = readScene();
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    expectColor(prepassed, x, y, plain.getPixel(x, y));
                }
            }
        }
    }
}

// A black wall that only gives off light, an orange of sRGB (255, 172, 89) at a strength of 1.05 with no light around it, reaches AgX once decoded into linear light and once exposed: the curve gives (208, 168, 126) at an exposure of 1 and (230, 197, 160) at 2, which a second decoding of the color or a second exposure would move far off.
TEST_P(GpuRenderer3DTest, TakesTheEmissionOfASurfaceThroughAgxOnce) {
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::fromHex(0xFFFFAC59U), .emissiveStrength = 1.05F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}}));
    camera.post.toneMapping = "agx";
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFD0A87EU));

    camera.exposure = 2.0F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFE6C5A0U));
}

// The light of a view reaches the colors of the screen that the reference curves of AgX and ACES give it, for gray from middle gray to 16 times white and for the primaries at 4 times white, in every color format that the device draws, so neither curve clips a channel that its definition keeps or shifts a hue that its definition holds, also where a view of 8 bits keeps its light compressed. Through every curve, an opaque surface and the clear color of a view of 8 bits take the colors of a view of the format of the device within 3 levels of 255.
TEST_P(GpuRenderer3DTest, TakesTheLightOfEveryColorFormatToTheReferenceColorsOfAgxAndAces) {
    const Device::Capabilities& able = fixture->engine().getGraphics().getGpu().getCapabilities();
    for (const Device::PixelFormat format : graphics3d::Camera3D::kColorFormats) {
        const Device::FormatSupport& support = able.getFormat(format);
        if (!support.render || !support.blend || !support.filter) {
            continue;
        }

        camera.colorFormat = format;
        for (const ReferenceGlow& glow : kReferenceGlows) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::fromHex(glow.color), .emissiveStrength = glow.strength});
            static_cast<void>(world->add({.mesh = makeWall(true), .materials = {material}}));
            camera.post.toneMapping = "agx";
            expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(glow.agx));
            camera.post.toneMapping = "aces";
            expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(glow.aces));
        }
    }

    constexpr std::array<std::string_view, 6> kCurves{"agx", "aces", "reinhard", "cineon", "neutral", "none"};
    for (const std::string_view curve : kCurves) {
        camera.post.toneMapping = std::string(curve);
        for (const ReferenceGlow& glow : kReferenceGlows) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::fromHex(glow.color), .emissiveStrength = glow.strength});
            static_cast<void>(world->add({.mesh = makeWall(true), .materials = {material}}));
            camera.colorFormat.reset();
            const math::Color floats = readScene().getPixel(kSize / 2, kSize / 2);
            camera.colorFormat = Device::PixelFormat::Rgba8Srgb;
            expectColor(readScene(), kSize / 2, kSize / 2, floats);
        }

        world = std::make_shared<graphics3d::RenderWorld3D>();
        camera.clearColor = math::Color::fromHex(0xFF3366CCU);
        camera.colorFormat.reset();
        const math::Color floats = readScene().getPixel(kSize / 2, kSize / 2);
        camera.colorFormat = Device::PixelFormat::Rgba8Srgb;
        expectColor(readScene(), kSize / 2, kSize / 2, floats);
    }
}

// A translucent black surface with an alpha of 0.5 over a glow of white leaves half its light in a view of floats, which shows as the sRGB of 0.5, while a view of 8 bits mixes the light compressed as x / (1 + x) and leaves x / (2 + x), a third of white, as the rendering guide states.
TEST_P(GpuRenderer3DTest, MixesTranslucentSurfacesInTheCompressedLightOfAViewOfEightBits) {
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::white(), .emissiveStrength = 1.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}}));
    const graphics3d::Material3D shade = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 0.0F, 0.0F, 0.5F}, .alphaMode = graphics3d::Material3D::AlphaMode::Blend});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {shade}, .transform = math::Mat4::compose({0.0F, 0.0F, 0.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.post.toneMapping = "none";
    if (fixture->engine().getService<haylen::graphics3d::Renderer3D>().getColorFormat() != Device::PixelFormat::Rgba8Srgb) {
        expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({0.5F, 0.5F, 0.5F, 1.0F}));
    }

    camera.colorFormat = Device::PixelFormat::Rgba8Srgb;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({1.0F / 3.0F, 1.0F / 3.0F, 1.0F / 3.0F, 1.0F}));
}

// An unlit surface of a texture of Display P3 shows each color that sRGB holds as the texture of sRGB does, and brings the pure red of Display P3, outside sRGB, toward the gray of its luminance until no channel falls below 0, in a view of floats where its light keeps the color and in views of packed floats and of 8 bits whose surfaces bring it into sRGB before they write it.
TEST_P(GpuRenderer3DTest, ShowsTheColorsOfTexturesOfDisplayP3WithTheirHueKept) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const math::Color orange = math::Color::fromRgba8(230, 120, 40);
    const math::Color wideOrange = math::Color::fromLinear(math::ColorSpace::convert(orange.getLinear(), math::ColorSpace::Kind::Srgb, math::ColorSpace::Kind::DisplayP3));
    const graphics::Texture srgb = graphics.createTexture(graphics::Image(1, 1, orange));
    const graphics::Texture inGamut = graphics.createTexture(graphics::Image(1, 1, wideOrange), {.colorSpace = graphics::Texture::ColorSpace::DisplayP3});
    const graphics::Texture red = graphics.createTexture(graphics::Image(1, 1, math::Color::fromHex(0xFFFF0000U)), {.colorSpace = graphics::Texture::ColorSpace::DisplayP3});

    // The fit of the shader library: the light moves toward the gray of its luminance until its lowest channel reaches 0.
    const math::Color light = math::ColorSpace::convert({1.0F, 0.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::DisplayP3, math::ColorSpace::Kind::Srgb);
    const float luminance = math::ColorSpace::luminance(light, math::ColorSpace::Kind::Srgb);
    const float lowest = std::min({light.r, light.g, light.b});
    const float share = luminance / (luminance - lowest);
    const math::Color fitted{luminance + (light.r - luminance) * share, luminance + (light.g - luminance) * share, luminance + (light.b - luminance) * share, 1.0F};
    const math::Color expected = math::Color::fromLinear({std::min(fitted.r, 1.0F), std::min(fitted.g, 1.0F), std::min(fitted.b, 1.0F), 1.0F});

    const Device::Capabilities& able = graphics.getGpu().getCapabilities();
    for (const Device::PixelFormat format : graphics3d::Camera3D::kColorFormats) {
        const Device::FormatSupport& support = able.getFormat(format);
        if (!support.render || !support.blend || !support.filter) {
            continue;
        }

        camera.colorFormat = format;
        for (const auto& [texture, color] : {std::pair{&srgb, orange}, std::pair{&inGamut, orange}, std::pair{&red, expected}}) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = *texture});
            static_cast<void>(world->add({.mesh = makeWall(false), .materials = {material}}));
            expectColor(readScene(), kSize / 2, kSize / 2, color);
        }
    }
}

// A tone mapping of an app takes the light of a glow of white through its own curve with the settings of the camera, 1 - exp(-x times the first setting), and the output writes the colors of sRGB, the primaries of Display P3 with the curve of sRGB, or linear colors without the curve. The pure red of a texture of Display P3 comes out of a view of half floats as the pure red of an output of Display P3.
TEST_P(GpuRenderer3DTest, WritesTheColorsOfEveryOutputColorSpaceThroughAToneMappingOfTheApp) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    static_cast<void>(renderer.addToneMapping("soft", graphics::Shader::parse(core::EmbeddedFiles::getSoftToneShader())));
    const graphics3d::Material3D white = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::white(), .emissiveStrength = 1.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {white}}));
    camera.post.toneMapping = "soft";
    camera.post.toneSettings = {1.0F, 0.0F, 0.0F, 0.0F};
    const float once = 1.0F - std::exp(-1.0F);
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({once, once, once, 1.0F}));
    camera.post.toneSettings = {2.0F, 0.0F, 0.0F, 0.0F};
    const float twice = 1.0F - std::exp(-2.0F);
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({twice, twice, twice, 1.0F}));
    camera.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    expectColor(readScene(), kSize / 2, kSize / 2, {twice, twice, twice, 1.0F});

    // The red of sRGB lies inside Display P3, where it takes the channels that the primaries of Display P3 give it.
    world = std::make_shared<graphics3d::RenderWorld3D>();
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFFFF0000U)});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {red}}));
    camera.post.toneMapping = "none";
    camera.outputColorSpace = graphics::Texture::ColorSpace::DisplayP3;
    const math::Color inDisplayP3 = math::ColorSpace::convert({1.0F, 0.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::Srgb, math::ColorSpace::Kind::DisplayP3);
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear(inDisplayP3));

    const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.blend || !halves.filter) {
        return;
    }

    world = std::make_shared<graphics3d::RenderWorld3D>();
    const graphics::Texture wide = fixture->engine().getGraphics().createTexture(graphics::Image(1, 1, math::Color::fromHex(0xFFFF0000U)), {.colorSpace = graphics::Texture::ColorSpace::DisplayP3});
    const graphics3d::Material3D wideRed = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = wide});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {wideRed}}));
    camera.colorFormat = Device::PixelFormat::Rgba16Float;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFFF0000U));
}

// A post material of the display multiplies the linear colors of the display, which the view encodes after it, and one of the output multiplies the encoded colors of the destination, so half of the gray of 0x80 is the encoded half of its linear color at the display and 0x40 at the output. Scanlines at full strength keep the even rows of pixels and darken the odd ones.
TEST_P(GpuRenderer3DTest, RunsThePostMaterialsOfTheDisplayAndTheOutputOnTheirColors) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getPostScanlinesShader());
    const auto display = std::make_shared<graphics3d::PostMaterial3D>(graphics, graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Display});
    const auto output = std::make_shared<graphics3d::PostMaterial3D>(graphics, graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Output});
    const math::Color half{0.5F, 0.5F, 0.5F, 1.0F};
    display->set("tint", half);
    output->set("tint", half);
    const core::Connection displayConnection = renderer.addPostEffect("halfDisplay", display);
    const core::Connection outputConnection = renderer.addPostEffect("halfOutput", output);
    const graphics3d::Material3D gray = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF808080U)});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {gray}}));
    camera.post.toneMapping = "none";
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF808080U));

    camera.post.effects = {{"halfDisplay"}};
    const float linear = math::Color::fromHex(0xFF808080U).getLinear().r * 0.5F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({linear, linear, linear, 1.0F}));

    camera.post.effects = {{"halfOutput"}};
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF404040U));

    const std::array<float, 1> full{1.0F};
    graphics3d::PostMaterial3D::Settings lines{.shader = shader};
    lines.values.set(shader, "tint", math::Color::white());
    lines.values.set(shader, "strength", full);
    camera.post.effects = {{.name = "halfOutput", .settings = graphics3d::PostSettings3D::of(lines)}};
    const graphics::Image striped = readScene();
    expectColor(striped, kSize / 2, kSize / 2, math::Color::fromHex(0xFF808080U));
    expectColor(striped, kSize / 2, kSize / 2 + 1, math::Color::black());
}

// A post material of the lens in two passes keeps the light above its threshold on an image of a quarter of the size and adds it where the normals of the G-buffer face the camera, so a wall facing the camera takes twice its light.
TEST_P(GpuRenderer3DTest, RunsTheSmallerPassesOfAPostMaterialThatReadsTheGBuffer) {
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the G-buffer of the post material needs.";
    }

    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getPostGlowShader());
    const graphics3d::PostMaterial3D::Options options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Lens, .passes = {{.features = {"bright"}, .scale = 4}, {}}};
    const auto glow = std::make_shared<graphics3d::PostMaterial3D>(fixture->engine().getGraphics(), options);
    const std::array<float, 1> strength{1.0F};
    glow->set("strength", strength);
    const core::Connection connection = renderer.addPostEffect("glow", glow);
    const graphics3d::Material3D gray = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF404040U)});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {gray}}));
    camera.colorFormat = Device::PixelFormat::Rgba16Float;
    camera.post.toneMapping = "none";
    camera.post.effects = {{"glow"}};
    const float doubled = math::Color::fromHex(0xFF404040U).getLinear().r * 2.0F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({doubled, doubled, doubled, 1.0F}));
}

// A masked effect changes only the pixels whose nearest surface belongs to the instances of its layers and stencil, or only the others with `invert`, and keeps the colors of every other pixel.
TEST_P(GpuRenderer3DTest, ChangesOnlyThePixelsOfTheMaskOfAnEffect) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which masks read.";
    }

    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getPostScanlinesShader());
    const auto output = std::make_shared<graphics3d::PostMaterial3D>(fixture->engine().getGraphics(), graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Output});
    output->set("tint", math::Color{0.5F, 0.5F, 0.5F, 1.0F});
    const core::Connection connection = renderer.addPostEffect("half", output);
    const graphics3d::Material3D gray = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF808080U)});
    const graphics3d::Mesh3D wall = makeWall(false);
    static_cast<void>(world->add({.mesh = wall, .materials = {gray}, .layers = 1}));
    const graphics3d::MeshInstance3D right = world->add({.mesh = wall, .materials = {gray}, .transform = math::Mat4::compose({10.0F, 0.0F, 0.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .layers = 2, .stencil = 1});
    camera.post.toneMapping = "none";
    const math::Color plain = math::Color::fromHex(0xFF808080U);
    const math::Color halved = math::Color::fromHex(0xFF404040U);

    camera.post.effects = {{.name = "half", .mask = graphics3d::Camera3D::PostMask{.layers = 2}}};
    const graphics::Image covered = readScene();
    expectColor(covered, kSize / 4, kSize / 2, plain);
    expectColor(covered, kSize * 3 / 4, kSize / 2, halved);

    camera.post.effects = {{.name = "half", .mask = graphics3d::Camera3D::PostMask{.layers = 2, .invert = true}}};
    const graphics::Image inverted = readScene();
    expectColor(inverted, kSize / 4, kSize / 2, halved);
    expectColor(inverted, kSize * 3 / 4, kSize / 2, plain);

    camera.post.effects = {{.name = "half", .mask = graphics3d::Camera3D::PostMask{.stencil = 1}}};
    expectColor(readScene(), kSize * 3 / 4, kSize / 2, halved);
    world->setStencil(right, 2);
    expectColor(readScene(), kSize * 3 / 4, kSize / 2, plain);

    // The cap of a body holds the stencil of its instance, so the effect takes the face of the cut too.
    world->remove(right);
    graphics3d::Material3D::Options opened = gray.getOptions();
    opened.clipPlanes = {{.normal = {0.0F, 0.0F, -1.0F}, .distance = -1.0F}};
    opened.clipCap = graphics3d::Material3D::ClipCap{.closes = true};
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = box, .materials = {graphics3d::Material3D::create(opened)}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .stencil = 1}));
    const graphics::Image closed = readScene();
    expectColor(closed, kSize / 2, kSize / 2, halved);
    expectColor(closed, kSize / 8, kSize / 2, plain);
}

// The incoming scene of a transition of 3D comes in from its nearest surfaces: a third of the way through, a blend shows the near wall of the incoming scene on the left and still the outgoing scene where the far wall of the incoming scene lies on the right, and every kind shows the outgoing scene alone at its start and the incoming scene alone at its end.
TEST_P(GpuRenderer3DTest, BringsTheNearestSurfacesOfTheIncomingSceneInFirst) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the transitions of 3D read.";
    }

    const auto unlit = [](std::uint32_t color) { return graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(color)}); };
    const graphics3d::Mesh3D wall = makeWall(false);
    static_cast<void>(world->add({.mesh = wall, .materials = {unlit(0xFFFF0000U)}, .transform = math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const std::shared_ptr<graphics3d::RenderWorld3D> next = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(next->add({.mesh = wall, .materials = {unlit(0xFF00FF00U)}, .transform = math::Mat4::compose({-10.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(next->add({.mesh = wall, .materials = {unlit(0xFF0000FFU)}, .transform = math::Mat4::compose({10.0F, 0.0F, -16.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.post.toneMapping = "none";

    const graphics::RenderTarget::Options attachments{.depthFormat = renderer.getDepthFormat(), .depthTexture = true};
    const graphics::RenderTarget outgoing = fixture->engine().getGraphics().createRenderTarget(kSize, kSize, {}, attachments);
    const graphics::RenderTarget incoming = fixture->engine().getGraphics().createRenderTarget(kSize, kSize, {}, attachments);
    // clang-format off
    const auto read = [&](graphics3d::SceneTransition3D::Kind kind, float progress) {
        auto scene = std::make_shared<test::DrawingScene>([&, kind, progress](core::Engine& engine) {
            graphics3d::Renderer3D& drawing = engine.getService<haylen::graphics3d::Renderer3D>();
            engine.getFrameComposer().beginCapture(outgoing);
            drawing.render(world, camera);
            engine.getFrameComposer().endCapture();
            engine.getFrameComposer().beginCapture(incoming);
            drawing.render(next, camera);
            engine.getFrameComposer().endCapture();
            engine.getFrameComposer().beginCapture(target);
            drawing.drawTransition({.kind = kind, .frames = {.outgoing = outgoing, .incoming = incoming}, .progress = progress, .color = math::Color::white()});
            engine.getFrameComposer().endCapture();
        }, 2);
        fixture->engine().getService<core::SceneManager>().replace(scene);
        finishScene(*scene);
        return readTarget(target);
    };
    // clang-format on
    const math::Color red = math::Color::fromHex(0xFFFF0000U);
    const math::Color green = math::Color::fromHex(0xFF00FF00U);
    const math::Color blue = math::Color::fromHex(0xFF0000FFU);

    const graphics::Image third = read(graphics3d::SceneTransition3D::Kind::DepthBlend, 0.3F);
    expectColor(third, kSize / 4, kSize / 2, green);
    expectColor(third, kSize * 3 / 4, kSize / 2, red);
    for (const auto& [name, kind] : core::EnumNames<graphics3d::SceneTransition3D::Kind>::kNames) {
        const graphics::Image start = read(kind, 0.0F);
        expectColor(start, kSize / 4, kSize / 2, red);
        expectColor(start, kSize * 3 / 4, kSize / 2, red);
        const graphics::Image end = read(kind, 1.0F);
        expectColor(end, kSize / 4, kSize / 2, green);
        expectColor(end, kSize * 3 / 4, kSize / 2, blue);
    }
}

// The light of an orange glow, 1.05 times its color, takes the colors that the extended curve of Reinhard with a white point of 4 on each channel and the curve of Cineon give it, and twice that light takes brighter ones. The looks of AgX change its colors, a grading without saturation takes the clipped light to the gray of its luminance, and the brightness of a grading scales the colors of the screen.
TEST_P(GpuRenderer3DTest, TakesTheLightOfAViewThroughEveryCurveLookAndGrading) {
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::fromHex(0xFFFFAC59U), .emissiveStrength = 1.05F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}}));
    camera.post.toneMapping = "reinhard";
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFC39757U));
    camera.post.toneMapping = "cineon";
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFD9B562U));
    camera.exposure = 2.0F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFEAD38CU));
    camera.post.toneMapping = "reinhard";
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFE3BA74U));

    camera.exposure = 1.0F;
    camera.post.toneMapping = "agx";
    const graphics::Image based = readScene();
    expectColor(based, kSize / 2, kSize / 2, math::Color::fromHex(0xFFD0A87EU));
    const math::Color base = based.getPixel(kSize / 2, kSize / 2);
    camera.post.agxLook = graphics3d::Camera3D::AgxLook::Punchy;
    const math::Color punchy = readScene().getPixel(kSize / 2, kSize / 2);
    EXPECT_GT(punchy.r - punchy.b, base.r - base.b) << "The punchy look of AgX keeps the saturation of the base.";
    camera.post.agxLook = graphics3d::Camera3D::AgxLook::Base;

    camera.post.toneMapping = "none";
    camera.post.grading.saturation = 0.0F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFC2C2C2U));
    camera.post.grading = {};
    camera.post.grading.brightness = 0.5F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF7F582EU));

    // A color table that inverts every color, read between its steps, inverts the colors of the screen, and half its strength meets them at gray.
    camera.post.grading = {};
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFFFB05BU));
    camera.post.grading.lut = makeInvertingTable();
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF004FA4U));
    camera.post.grading.lutStrength = 0.5F;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF808080U));
}

// A bright yellow whose blue the saturation takes below 0 comes into the gamut with its blue at 0 in every pixel, so the contrast after it keeps the glow smooth, while a blue that a rounding left below 0 would turn single pixels into noise.
TEST_P(GpuRenderer3DTest, KeepsABrightSaturatedGlowSmoothThroughTheContrast) {
    graphics::Image ramp(kSize, kSize);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = 0.7F + 0.3F * static_cast<float>(x + y) / static_cast<float>(2 * kSize);
            ramp.setPixel(x, y, {.r = light, .g = light, .b = light, .a = 1.0F});
        }
    }

    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(ramp, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::fromHex(0xFFFFD21EU), .emissiveTexture = texture, .emissiveStrength = 14.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}, .transform = getSquare({kSize * 0.5F, kSize * 0.5F}, kSize * 0.5F)}));
    camera.post.toneMapping = "neutral";
    camera.post.grading.saturation = 1.06F;
    camera.post.grading.contrast = 1.04F;

    const graphics::Image image = readScene();
    float largest = 0.0F;
    for (int y = kSize / 4; y < kSize * 3 / 4; ++y) {
        for (int x = kSize / 4; x < kSize * 3 / 4; ++x) {
            const math::Color pixel = image.getPixel(x, y);
            const math::Color next = image.getPixel(x + 1, y);
            largest = std::max({largest, std::abs(pixel.r - next.r), std::abs(pixel.g - next.g), std::abs(pixel.b - next.b)});
        }
    }

    EXPECT_LT(largest, 0.03F);
}

// A camera that adapts its exposure takes a dim gray wall to middle gray at once in the first frame of its view, then follows a wall twice as bright only by the speed of its adaptation, and stops at the most stops of its range for a wall too dark to reach middle gray.
TEST_P(GpuRenderer3DTest, AdaptsTheExposureOfAViewTowardMiddleGray) {
    const Device::Capabilities& able = fixture->engine().getGraphics().getGpu().getCapabilities();
    if (fixture->engine().getService<haylen::graphics3d::Renderer3D>().getColorFormat() != Device::PixelFormat::Rgba16Float || !able.getFormat(Device::PixelFormat::R16Float).render) {
        GTEST_SKIP() << "This device draws 3D views without images of half floats, which an automatic exposure measures.";
    }

    const graphics3d::Material3D dim = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF404040U)});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(false), .materials = {dim}});
    camera.autoExposure = graphics3d::Camera3D::AutoExposure{.speedUp = 0.01F, .speedDown = 0.01F};
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF767676U));

    world->setMaterials(wall, {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF5A5A5AU)})});
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFFA2A2A2U));

    world = std::make_shared<graphics3d::RenderWorld3D>();
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromHex(0xFF020202U)})}}));
    camera.autoExposure = graphics3d::Camera3D::AutoExposure{.maxStops = 4.0F, .speedUp = 1000.0F};
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF191919U));
}

// A white masked wall, turned so its cut runs across the pixels, whose alpha falls from 1 to 0 across its middle: with one sample each pixel is in or out, and with several the pixels on the cut take the share of the samples the surface covers over the black clear color, while the pixels away from the cut stay white or black.
TEST_P(GpuRenderer3DTest, SmoothsTheCutEdgesOfMaskedSurfacesWithTheSamplesOfTheView) {
    graphics::Image ramp(2, 1, math::Color::white());
    ramp.setPixel(1, 0, {1.0F, 1.0F, 1.0F, 0.0F});
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(ramp, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const graphics3d::Material3D cut = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = texture, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .alphaCutoff = 0.5F});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {cut}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.4F), {1.0F, 1.0F, 1.0F})}));

    // clang-format off
    const auto countEdgePixels = [](const graphics::Image& image) {
        int edge = 0;
        for (int y = kSize / 4; y < kSize * 3 / 4; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float value = image.getPixel(x, y).g;
                edge += value > 0.1F && value < 0.9F ? 1 : 0;
            }
        }

        return edge;
    };
    // clang-format on
    camera.samples = 1;
    const graphics::Image single = readScene();
    EXPECT_EQ(countEdgePixels(single), 0);

    camera.samples.reset();
    const graphics::Image several = readScene();
    EXPECT_GE(countEdgePixels(several), kSize / 4);
    expectColor(several, 8, kSize / 2, {1.0F, 1.0F, 1.0F, 1.0F});
    expectColor(several, kSize - 8, kSize / 2, {0.0F, 0.0F, 0.0F, 1.0F});
}

// The samples that a masked surface covers take its color as it is, so a pixel on its cut edge lies between the surface and what lies behind it by the share of the samples it covers, and the edge pixels average about half of the light of the surface, not a share that the alpha takes twice. The surface is dim, so the resolve that weighs bright samples less keeps about the plain average of the samples.
TEST_P(GpuRenderer3DTest, TurnsTheAlphaOfTheCutEdgeOfAMaskedSurfaceIntoTheShareOfTheSamplesItCovers) {
    constexpr float kDim = 0.1F;
    graphics::Image ramp(2, 1, math::Color::white());
    ramp.setPixel(1, 0, {1.0F, 1.0F, 1.0F, 0.0F});
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(ramp, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const graphics3d::Material3D cut = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromLinear({kDim, kDim, kDim, 1.0F}), .baseColorTexture = texture, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .alphaCutoff = 0.5F});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {cut}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.4F), {1.0F, 1.0F, 1.0F})}));
    const graphics::Image image = readScene();

    float sum = 0.0F;
    int count = 0;
    for (int y = kSize / 4; y < kSize * 3 / 4; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = readLight(image, x, y);
            if (light > kDim * 0.05F && light < kDim * 0.95F) {
                sum += light;
                ++count;
            }
        }
    }

    ASSERT_GE(count, kSize / 4);
    const float share = sum / static_cast<float>(count) / kDim;
    EXPECT_GT(share, 0.4F);
    EXPECT_LT(share, 0.6F);
    EXPECT_NEAR(readLight(image, 4, kSize / 2), kDim, 0.01F);
}

// Three quads of one mesh and one material, each with a tint of its own, draw as one instanced draw that keeps the place and the tint of each quad, a meter wide and a meter and a half apart, and a quad that takes another tint or moves shows it in the next frame.
TEST_P(GpuRenderer3DTest, DrawsTheInstancesOfOneMeshAndMaterialInOneDrawWithThePlaceAndTintOfEach) {
    const graphics3d::Material3D paint = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    const graphics3d::Mesh3D wall = makeWall(false);
    const std::array<math::Color, 3> tints{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF00FF00U), math::Color::fromHex(0xFF0000FFU)};
    std::vector<graphics3d::MeshInstance3D> quads;
    for (std::size_t index = 0; index < tints.size(); ++index) {
        const float x = (static_cast<float>(index) - 1.0F) * 1.5F;
        quads.push_back(world->add({.mesh = wall, .materials = {paint}, .transform = math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {0.05F, 0.05F, 1.0F}), .tint = tints[index]}));
    }

    // The quads lie 1.5 meters apart under a view of 60 degrees from 4 meters, about 21 pixels apart, and each one covers about 7 pixels around its middle.
    const graphics::Image image = readScene();
    expectColor(image, 11, kSize / 2, tints[0]);
    expectColor(image, kSize / 2, kSize / 2, tints[1]);
    expectColor(image, 53, kSize / 2, tints[2]);
    expectColor(image, 22, kSize / 2, math::Color::black());

    world->setTint(quads[0], math::Color::white());
    world->setTransform(quads[2], math::Mat4::compose({1.5F, 1.5F, 0.0F}, math::Quat::identity(), {0.05F, 0.05F, 1.0F}));
    const graphics::Image changed = readScene();
    expectColor(changed, 11, kSize / 2, math::Color::white());
    expectColor(changed, kSize / 2, kSize / 2, tints[1]);
    expectColor(changed, 53, kSize / 2, math::Color::black());
    expectColor(changed, 53, 11, tints[2]);
}

// Three blended quads of one material that lie at the same distance, each with a tint of its own, draw in the order of their instances, the last on top, and keep that order when an instance added before them leaves and the world moves another into its place, while one that joins after it left draws over them all.
TEST_P(GpuRenderer3DTest, KeepsTheOrderOfBlendedSurfacesAtTheSameDistanceWhileInstancesComeAndGo) {
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 1.0F, 1.0F, 0.5F}, .alphaMode = graphics3d::Material3D::AlphaMode::Blend});
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::MeshInstance3D first = world->add({.mesh = wall, .materials = {glass}, .transform = math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    static_cast<void>(world->add({.mesh = wall, .materials = {glass}, .tint = {1.0F, 0.0F, 0.0F, 1.0F}}));
    static_cast<void>(world->add({.mesh = wall, .materials = {glass}, .tint = {0.0F, 1.0F, 0.0F, 1.0F}}));
    static_cast<void>(world->add({.mesh = wall, .materials = {glass}, .tint = {0.0F, 0.0F, 1.0F, 1.0F}}));
    camera.post.toneMapping = "none";

    // The first wall lies behind the others and gives half of white, then red, green and blue each keep half of what lies behind them.
    const math::Color expected = math::Color::fromLinear({0.1875F, 0.3125F, 0.5625F, 1.0F});
    expectColor(readScene(), kSize / 2, kSize / 2, expected);

    world->remove(first);
    const math::Color without = math::Color::fromLinear({0.125F, 0.25F, 0.5F, 1.0F});
    for (int frame = 0; frame < 3; ++frame) {
        expectColor(readScene(), kSize / 2, kSize / 2, without);
    }

    static_cast<void>(world->add({.mesh = wall, .materials = {glass}}));
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({0.5625F, 0.625F, 0.75F, 1.0F}));
}

// A double-sided blended surface draws its back faces before its front faces, so the far side of a folded mesh, whose triangles come after the near side, still lies under it.
TEST_P(GpuRenderer3DTest, DrawsTheBackFacesOfADoubleSidedBlendedSurfaceBeforeItsFrontFaces) {
    graphics3d::MeshData3D data;
    data.positions = {{-10.0F, -10.0F, 0.5F}, {10.0F, -10.0F, 0.5F}, {10.0F, 10.0F, 0.5F}, {-10.0F, -10.0F, -0.5F}, {10.0F, -10.0F, -0.5F}, {10.0F, 10.0F, -0.5F}};
    data.colors = {math::Color{0.0F, 1.0F, 0.0F, 0.5F}, math::Color{0.0F, 1.0F, 0.0F, 0.5F}, math::Color{0.0F, 1.0F, 0.0F, 0.5F}, math::Color{1.0F, 0.0F, 0.0F, 0.5F}, math::Color{1.0F, 0.0F, 0.0F, 0.5F}, math::Color{1.0F, 0.0F, 0.0F, 0.5F}};
    data.indices = {0, 1, 2, 3, 5, 4};
    const graphics3d::Mesh3D folded = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .doubleSided = true});
    static_cast<void>(world->add({.mesh = folded, .materials = {glass}}));
    camera.post.toneMapping = "none";
    expectColor(readScene(), kSize / 2 + 8, kSize / 2 + 4, math::Color::fromLinear({0.25F, 0.5F, 0.0F, 1.0F}));
}

// A blended surface whose depth draws first shows only its nearest layer, as a solid object that fades does, and an opaque surface that writes no depth lets a surface drawn after it cover it.
TEST_P(GpuRenderer3DTest, WritesTheDepthOfASurfaceByItsPolicy) {
    graphics3d::MeshData3D data;
    data.positions = {{-10.0F, -10.0F, -0.5F}, {10.0F, -10.0F, -0.5F}, {10.0F, 10.0F, -0.5F}, {-10.0F, -10.0F, 0.5F}, {10.0F, -10.0F, 0.5F}, {10.0F, 10.0F, 0.5F}};
    data.colors = {math::Color{1.0F, 0.0F, 0.0F, 0.5F}, math::Color{1.0F, 0.0F, 0.0F, 0.5F}, math::Color{1.0F, 0.0F, 0.0F, 0.5F}, math::Color{0.0F, 1.0F, 0.0F, 0.5F}, math::Color{0.0F, 1.0F, 0.0F, 0.5F}, math::Color{0.0F, 1.0F, 0.0F, 0.5F}};
    data.indices = {0, 1, 2, 3, 4, 5};
    const graphics3d::Mesh3D layered = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    const graphics3d::Material3D fading = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .depthWrite = graphics3d::Material3D::DepthWrite::Prepass});
    const graphics3d::MeshInstance3D faded = world->add({.mesh = layered, .materials = {fading}});
    camera.post.toneMapping = "none";
    expectColor(readScene(), kSize / 2 + 8, kSize / 2 + 4, math::Color::fromLinear({0.0F, 0.5F, 0.0F, 1.0F}));

    graphics3d::Material3D::Options blended = fading.getOptions();
    blended.depthWrite = graphics3d::Material3D::DepthWrite::Auto;
    world->setMaterials(faded, {graphics3d::Material3D::create(blended)});
    expectColor(readScene(), kSize / 2 + 8, kSize / 2 + 4, math::Color::fromLinear({0.25F, 0.5F, 0.0F, 1.0F}));

    world->remove(faded);
    const graphics3d::Material3D unwritten = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white(), .depthWrite = graphics3d::Material3D::DepthWrite::Never});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {unwritten}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    addAt(makeWall(false), -1.0F, {1.0F, 0.0F, 0.0F, 1.0F});
    expectColor(readScene(), kSize / 2, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
}

// Halfway through a change of level of detail, each pixel shows one of the two levels, about as many pixels each, and none shows what lies behind both.
TEST_P(GpuRenderer3DTest, ShowsOneOfTwoLevelsOfDetailInEveryPixelWhileTheyChange) {
    using Material3D = graphics3d::Material3D;
    graphics3d::MeshData3D data;
    data.positions = {{-10.0F, -10.0F, 0.0F}, {10.0F, -10.0F, 0.0F}, {10.0F, 10.0F, 0.0F}, {-10.0F, 10.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    data.submeshes = {{.firstIndex = 0, .indexCount = 6, .material = 0}};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 6, .material = 1}}}};
    const Material3D fine = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    const Material3D coarse = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = {0.0F, 0.0F, 1.0F, 1.0F}});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {fine, coarse}});
    world->setLodBias(wall, 100.0F);
    camera.clearColor = {1.0F, 0.0F, 0.0F, 1.0F};
    camera.post.toneMapping = "none";
    for (const bool prepass : {false, true}) {
        SCOPED_TRACE(prepass ? "With a depth prepass" : "Without a depth prepass");
        camera.depthPrepass = prepass;
        camera.lodFadeDuration = 0.5F;
        world->setLodBias(wall, 100.0F);
        camera.cut();
        const std::shared_ptr<test::DrawingScene> scene = drawScene({}, std::nullopt);
        waitForView();
        ASSERT_EQ(world->getLodLevel(wall), 0U);

        // The change holds still at its half while the target is read.
        world->setLodBias(wall, 0.001F);
        ASSERT_TRUE(fixture->frameUntil([this, wall] { return world->getLodLevel(wall) == 1; })) << "The level never changed.";
        fixture->frames(15);
        camera.lodFadeDuration = 1e6F;
        fixture->frames(2);
        const graphics::Image image = readTarget(target);
        int came = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const math::Color pixel = image.getPixel(x, y);
                ASSERT_LT(pixel.r, 0.05F) << "At " << x << ", " << y;
                ASSERT_GT(std::max(pixel.g, pixel.b), 0.95F) << "At " << x << ", " << y;
                came += pixel.b > pixel.g ? 1 : 0;
            }
        }

        EXPECT_NEAR(static_cast<float>(came) / static_cast<float>(kSize * kSize), 0.5F, 0.1F);
    }
}

// A dim hashed surface of a third of alpha covers about a third of the pixels of one sample, each fully, and under temporal antialiasing its noise spreads over the pixels of the screen, turns every frame and averages into about a third of its light in every pixel, where the history weighs bright pixels too little to bend a dim average.
TEST_P(GpuRenderer3DTest, CoversTheShareOfAHashedLeafThatItsAlphaGivesAndAveragesItOverTheFrames) {
    constexpr float kDim = 0.1F;
    constexpr float kShare = 1.0F / 3.0F;
    const graphics3d::Material3D leaf = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromLinear({kDim, kDim, kDim, kShare}), .alphaMode = graphics3d::Material3D::AlphaMode::Hashed});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {leaf}}));
    camera.post.toneMapping = "none";
    camera.samples = 1;
    const graphics::Image single = readScene();
    int covered = 0;
    int partial = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = readLight(single, x, y) / kDim;
            covered += light > 0.9F ? 1 : 0;
            partial += light > 0.1F && light <= 0.9F ? 1 : 0;
        }
    }

    EXPECT_EQ(partial, 0);
    EXPECT_NEAR(static_cast<float>(covered) / static_cast<float>(kSize * kSize), kShare, 0.06F);

    camera.antialiasing = "temporal";
    const graphics::Image gathered = readScene({}, kSettleFrames * 2);
    float sum = 0.0F;
    float squares = 0.0F;
    for (int y = 8; y < kSize - 8; ++y) {
        for (int x = 8; x < kSize - 8; ++x) {
            const float light = readLight(gathered, x, y) / kDim;
            sum += light;
            squares += light * light;
        }
    }

    const float count = static_cast<float>((kSize - 16) * (kSize - 16));
    const float mean = sum / count;
    const float spread = std::sqrt(std::max(squares / count - mean * mean, 0.0F));
    EXPECT_NEAR(mean, kShare, 0.05F);
    EXPECT_LT(spread, 0.1F);
}

// Under weighted transparency, a red pane half a meter in front of a blue one mixes with it by their alpha and their distances, each weighed by 1 over the sum of the square of its distance over 5 meters and the sixth power of its distance over 200 meters, and covers the share that the product of 1 minus their alphas leaves, while the sorted view lays the red one over the blue one.
TEST_P(GpuRenderer3DTest, MixesBlendedSurfacesByTheirAlphaAndDistanceUnderWeightedTransparency) {
    const graphics3d::Mesh3D wall = makeWall(false);
    addAt(wall, 0.5F, {1.0F, 0.0F, 0.0F, 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    addAt(wall, 0.0F, {0.0F, 0.0F, 1.0F, 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    camera.post.toneMapping = "none";
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({0.5F, 0.0F, 0.25F, 1.0F}));

    // clang-format off
    const auto weigh = [](float distance) {
        return 1.0F / (1e-5F + std::pow(distance / 5.0F, 2.0F) + std::pow(distance / 200.0F, 6.0F));
    };
    // clang-format on
    const float near = 0.5F * weigh(3.5F);
    const float far = 0.5F * weigh(4.0F);
    const float covered = 0.75F;
    camera.transparency = graphics3d::Camera3D::Transparency::Weighted;
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({near / (near + far) * covered, 0.0F, far / (near + far) * covered, 1.0F}));
}

// Two panes that cross through one point, a red and a blue one, each in front on one side of the crossing, mix in mirrored shares on the two sides under weighted transparency, with no order between them, while the sorted view lays the one that draws last over the other on both sides.
TEST_P(GpuRenderer3DTest, MixesCrossingBlendedSurfacesWithoutAnOrderUnderWeightedTransparency) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 0.5F}, .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .doubleSided = true});
    const graphics3d::Material3D blue = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 0.0F, 1.0F, 0.5F}, .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .doubleSided = true});
    static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.5F), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = wall, .materials = {blue}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, -0.5F), {1.0F, 1.0F, 1.0F})}));
    camera.post.toneMapping = "none";
    camera.transparency = graphics3d::Camera3D::Transparency::Weighted;
    const graphics::Image weighted = readScene();
    const math::Color left = weighted.getPixel(kSize / 4, kSize / 2).getLinear();
    const math::Color right = weighted.getPixel(kSize * 3 / 4, kSize / 2).getLinear();
    EXPECT_GT(left.r, left.b + 0.02F);
    EXPECT_GT(right.b, right.r + 0.02F);
    EXPECT_NEAR(left.r, right.b, 0.01F);
    EXPECT_NEAR(left.b, right.r, 0.01F);

    camera.transparency = graphics3d::Camera3D::Transparency::Sorted;
    const graphics::Image sorted = readScene();
    EXPECT_GT(sorted.getPixel(kSize / 4, kSize / 2).getLinear().b, sorted.getPixel(kSize / 4, kSize / 2).getLinear().r);
    EXPECT_GT(sorted.getPixel(kSize * 3 / 4, kSize / 2).getLinear().b, sorted.getPixel(kSize * 3 / 4, kSize / 2).getLinear().r);
}

// A red wall on the left and a blue one on the right, which meet a little left of the middle, behind glass that lets their light through tinted by its base color and dimmed by the share it reflects, about 4 percent at a head-on view: a thin pane bends nothing, and a rough pane blurs the edge between the walls.
TEST_P(GpuRenderer3DTest, ShowsTheLightBehindTransmissiveSurfacesTintedByTheirColorAndBlurredByTheirRoughness) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    addSplitWall(-0.42F);
    camera.samples = 1;
    const graphics3d::Material3D thin = graphics3d::Material3D::create({.baseColor = {0.5F, 1.0F, 1.0F, 1.0F}, .roughness = 0.0F, .transmission = 1.0F});
    const graphics3d::MeshInstance3D pane = world->add({.mesh = makeWall(true), .materials = {thin}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    const graphics::Image through = readScene();
    const float tint = math::Color{0.5F, 1.0F, 1.0F, 1.0F}.getLinear().r;
    EXPECT_NEAR(readLight(through, kSize / 4, kSize / 2), 0.0F, 0.01F);
    EXPECT_NEAR(through.getPixel(kSize / 4, kSize / 2).getLinear().r, tint * 0.96F, 0.02F);
    EXPECT_NEAR(through.getPixel(kSize * 3 / 4, kSize / 2).getLinear().b, 0.96F, 0.02F);

    // The rough pane mixes the two walls at the pixels next to the edge between them, where the smooth one keeps each wall apart.
    graphics3d::Material3D::Options roughness = thin.getOptions();
    roughness.roughness = 1.0F;
    world->setMaterials(pane, {graphics3d::Material3D::create(roughness)});
    const graphics::Image blurred = readScene();
    const math::Color sharpLeft = through.getPixel(kSize / 2 - 6, kSize / 2).getLinear();
    const math::Color blurredLeft = blurred.getPixel(kSize / 2 - 6, kSize / 2).getLinear();
    EXPECT_LT(sharpLeft.b, 0.02F);
    EXPECT_GT(blurredLeft.b, 0.05F);
}

// A pane of green glass whose texture cuts its right half away stands before a red wall on the left and a blue one on the right: the glass that stays shows the red wall through its color, the cut half shows the blue wall as it is, and a blended green sheet behind the pane, which draws after it, shows only through the cut half, since the glass that stays writes its depth. A pane of hashed alpha tints the share of the pixels that its alpha gives and leaves the others whole.
TEST_P(GpuRenderer3DTest, CutsATransmissiveSurfaceByItsAlphaAndLetsLightThroughWhatStays) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    graphics::Image halves(2, 1, math::Color::white());
    halves.setPixel(1, 0, {1.0F, 1.0F, 1.0F, 0.2F});
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(halves, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const math::Color green{0.5F, 1.0F, 0.5F, 1.0F};
    const float tint = green.getLinear().r * 0.96F;
    graphics3d::Material3D::Options options{.baseColor = green, .baseColorTexture = texture, .roughness = 0.0F, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .alphaCutoff = 0.5F, .transmission = 1.0F};
    addSplitWall(0.0F);
    const math::Mat4 place = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const graphics3d::MeshInstance3D pane = world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create(options)}, .transform = place});
    for (const int samples : {1, 4}) {
        camera.samples = samples;
        const graphics::Image cut = readScene();
        EXPECT_NEAR(cut.getPixel(kSize / 4, kSize / 2).getLinear().r, tint, 0.02F) << samples << " samples";
        EXPECT_NEAR(cut.getPixel(kSize * 3 / 4, kSize / 2).getLinear().b, 1.0F, 0.01F) << samples << " samples";
    }

    camera.samples = 1;
    addAt(makeWall(false), 0.0F, {0.0F, 1.0F, 0.0F, 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    const graphics::Image covered = readScene();
    EXPECT_NEAR(covered.getPixel(kSize / 4, kSize / 2).getLinear().g, 0.0F, 0.02F);
    EXPECT_NEAR(covered.getPixel(kSize * 3 / 4, kSize / 2).getLinear().g, 0.5F, 0.02F);

    // Half of the light of the blue wall passes the sheet, and the points of the hashed pane that stay hide the sheet and show the wall through their color.
    options.baseColorTexture = {};
    options.baseColor.a = 1.0F / 3.0F;
    options.alphaMode = graphics3d::Material3D::AlphaMode::Hashed;
    world->setMaterials(pane, {graphics3d::Material3D::create(options)});
    const graphics::Image hashed = readScene();
    int stayed = 0;
    int mixed = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = kSize / 2 + 2; x < kSize; ++x) {
            const math::Color light = hashed.getPixel(x, y).getLinear();
            const bool glass = light.g < 0.02F && std::abs(light.b - tint) < 0.03F;
            const bool open = std::abs(light.g - 0.5F) < 0.03F && std::abs(light.b - 0.5F) < 0.03F;
            stayed += glass ? 1 : 0;
            mixed += glass || open ? 0 : 1;
        }
    }

    EXPECT_EQ(mixed, 0);
    EXPECT_NEAR(static_cast<float>(stayed) / static_cast<float>(kSize * (kSize / 2 - 2)), options.baseColor.a, 0.08F);
}

// A red wall left of x = 0.3 and a blue one right of it, 2 meters behind the origin, seen through a smooth glass ball of radius 0.8 at z = 1 whose refraction is a sphere, which turns what lies behind it over as a lens does. The rays of the view through the middle row bend into the ball and out again: traced through the sphere, the rays of columns 20 and 22 reach the walls at x = 0.82 and 0.49, those of columns 28, 36 and 42 at 0.10, -0.14 and -0.63, so the columns left of the middle show the blue wall and the edge lands between columns 22 and 26. The same ball as a thin wall shows the walls as they are, red on the left of the edge.
TEST_P(GpuRenderer3DTest, BendsTheLightThroughASphereWhereTheRaysThatCrossItLand) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    addSplitWall(0.3F);
    camera.samples = 1;
    const graphics3d::Material3D::Options glass{.roughness = 0.0F, .transmission = 1.0F, .refraction = graphics3d::Material3D::Refraction::Sphere, .thickness = 1.6F};
    const graphics3d::MeshInstance3D ball = world->add({.mesh = makeSphere(0.8F), .materials = {graphics3d::Material3D::create(glass)}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    const graphics::Image bent = readScene();
    for (const int column : {20, 22}) {
        const math::Color color = bent.getPixel(column, kSize / 2).getLinear();
        EXPECT_GT(color.b, color.r + 0.5F) << "Column " << column << " shows the blue wall through the ball.";
    }
    for (const int column : {28, 36, 42}) {
        const math::Color color = bent.getPixel(column, kSize / 2).getLinear();
        EXPECT_GT(color.r, color.b + 0.5F) << "Column " << column << " shows the red wall through the ball.";
    }

    graphics3d::Material3D::Options thin = glass;
    thin.refraction = graphics3d::Material3D::Refraction::Thin;
    world->setMaterials(ball, {graphics3d::Material3D::create(thin)});
    const graphics::Image straight = readScene();
    const math::Color left = straight.getPixel(22, kSize / 2).getLinear();
    EXPECT_GT(left.r, left.b + 0.5F);
}

// A red wall left of x = 0 and a blue one right of it, 2 meters behind the origin, seen through a pane of glass 1.5 meters thick at z = 1, turned 45 degrees about the vertical, whose refraction is planar. The light leaves the slab parallel to how it came in, shifted to the side: traced through the slab, the rays of columns 30 and 34 reach the walls at x = -0.63 and -0.27, where they would reach -0.16 and 0.27 without it, and those of columns 40 and 44 at 0.27 and 0.61, so the edge moves about 5 pixels to the right and keeps red on its left.
TEST_P(GpuRenderer3DTest, ShiftsTheLightThroughAPlanarSlabWhereTheRaysThatCrossItLand) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    addSplitWall(0.0F);
    camera.samples = 1;
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.roughness = 0.0F, .transmission = 1.0F, .refraction = graphics3d::Material3D::Refraction::Planar, .thickness = 1.5F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glass}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi / 4.0F), {1.0F, 1.0F, 1.0F})}));
    const graphics::Image shifted = readScene();
    for (const int column : {30, 34}) {
        const math::Color color = shifted.getPixel(column, kSize / 2).getLinear();
        EXPECT_GT(color.r, color.b + 0.5F) << "Column " << column << " shows the red wall through the slab.";
    }
    for (const int column : {40, 44}) {
        const math::Color color = shifted.getPixel(column, kSize / 2).getLinear();
        EXPECT_GT(color.b, color.r + 0.5F) << "Column " << column << " shows the blue wall through the slab.";
    }
}

// A green plate 1.2 meters wide a meter behind the origin, with a red wall 25 meters behind it, seen through a pane of glass 1.5 meters thick at z = 1 that is turned 45 degrees about the vertical. Traced through the slab, the rays of columns 30 to 43 land on the plate and all others pass it. The wall lies behind the pixels at the right end of that range, so a search that starts from its distance never finds the plate there and shows the wall, and the ends of the plate move by up to 4 columns. A column at each end of the range holds the edge, and the light of the column that sees the left edge of the plate straight on lands within a pixel of that edge, so it takes a part of the plate.
TEST_P(GpuRenderer3DTest, ShowsAWholeObjectThroughThickGlassUpToItsEdge) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which transmissive surfaces read.";
    }

    camera.samples = 1;
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D green = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose({0.0F, 0.0F, -26.0F}, math::Quat::identity(), {6.0F, 6.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = wall, .materials = {green}, .transform = math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {0.06F, 1.0F, 1.0F})}));
    const graphics3d::Material3D glass = graphics3d::Material3D::create({.roughness = 0.0F, .transmission = 1.0F, .refraction = graphics3d::Material3D::Refraction::Planar, .thickness = 1.5F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glass}, .transform = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi / 4.0F), {1.0F, 1.0F, 1.0F})}));

    constexpr int kFirst = 30;
    constexpr int kLast = 43;
    const int straight = static_cast<int>(kSize * 0.5F * (1.0F - (0.6F / (5.0F * std::tan(math::Math::kPi / 6.0F)))));
    const graphics::Image seen = readScene();
    for (int column = 8; column < kSize - 8; ++column) {
        if (std::abs(column - kFirst) <= 1 || std::abs(column - kLast) <= 1 || column == straight) {
            continue;
        }

        const math::Color color = seen.getPixel(column, kSize / 2).getLinear();
        const bool plate = column > kFirst && column < kLast;
        EXPECT_GT(plate ? color.g : color.r, (plate ? color.r : color.g) + 0.5F) << "Column " << column << " shows the " << (plate ? "plate" : "wall") << " through the glass.";
    }
}

// Eyes two meters apart that meet far away see a white cube 4 meters ahead at their sides: the left eye 14 pixels right of the middle of a full view, around column 46, and the right eye 14 pixels left of it, around column 18, so each layout shows which eye covers which part of the display.
TEST_P(GpuRenderer3DTest, LaysTheEyesOfAStereoViewOutOnTheDisplay) {
    using Layout = graphics3d::Camera3D::StereoLayout;
    constexpr math::Color kWhite{1.0F, 1.0F, 1.0F, 1.0F};
    constexpr math::Color kBlack{0.0F, 0.0F, 0.0F, 1.0F};
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = kWhite});
    static_cast<void>(world->add({.mesh = makeCube(0.8F), .materials = {white}}));
    camera.stereo = graphics3d::Camera3D::Stereo{.eyeSeparation = 2.0F, .convergence = 1000.0F};

    // Each eye squeezes its full view into its half, so the cube of the left eye lies 7 pixels right of the middle of the left half.
    const graphics::Image sideBySide = readScene();
    expectColor(sideBySide, 23, 32, kWhite);
    expectColor(sideBySide, 9, 32, kBlack);
    expectColor(sideBySide, 41, 32, kWhite);
    expectColor(sideBySide, 55, 32, kBlack);

    camera.stereo->swapEyes = true;
    const graphics::Image swapped = readScene();
    expectColor(swapped, 9, 32, kWhite);
    expectColor(swapped, 23, 32, kBlack);

    camera.stereo->swapEyes = false;
    camera.stereo->layout = Layout::TopAndBottom;
    const graphics::Image topAndBottom = readScene();
    expectColor(topAndBottom, 46, 16, kWhite);
    expectColor(topAndBottom, 18, 16, kBlack);
    expectColor(topAndBottom, 18, 48, kWhite);
    expectColor(topAndBottom, 46, 48, kBlack);

    camera.stereo->layout = Layout::Anaglyph;
    const graphics::Image anaglyph = readScene();
    expectColor(anaglyph, 46, 32, {1.0F, 0.0F, 0.0F, 1.0F});
    expectColor(anaglyph, 18, 32, {0.0F, 1.0F, 1.0F, 1.0F});

    // The left eye takes the first row and the first column from the top left corner, which are even.
    camera.stereo->layout = Layout::InterlacedLines;
    const graphics::Image rows = readScene();
    expectColor(rows, 46, 32, kWhite);
    expectColor(rows, 18, 32, kBlack);
    expectColor(rows, 18, 33, kWhite);
    expectColor(rows, 46, 33, kBlack);

    camera.stereo->layout = Layout::ParallaxBarrier;
    const graphics::Image columns = readScene();
    expectColor(columns, 46, 32, kWhite);
    expectColor(columns, 45, 32, kBlack);
    expectColor(columns, 19, 32, kWhite);
    expectColor(columns, 18, 32, kBlack);
}

// Two walls half a meter apart five kilometers from a camera whose near plane lies a centimeter in front of it keep their order with logarithmic depth, so the nearer green one covers the red one behind it in every pixel.
TEST_P(GpuRenderer3DTest, KeepsSurfacesHalfAMeterApartFiveKilometersAwayWithLogarithmicDepth) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D green = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    const math::Vec3 wide{1000.0F, 1000.0F, 1.0F};
    static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose({0.0F, 0.0F, -5000.0F}, math::Quat::identity(), wide)}));
    static_cast<void>(world->add({.mesh = wall, .materials = {green}, .transform = math::Mat4::compose({0.0F, 0.0F, -4999.5F}, math::Quat::identity(), wide)}));
    camera.nearPlane = 0.01F;
    camera.farPlane = 100000.0F;
    camera.logarithmicDepth = true;

    const graphics::Image image = readScene();
    for (const int y : {1, kSize / 2, kSize - 2}) {
        for (const int x : {1, kSize / 2, kSize - 2}) {
            expectColor(image, x, y, {0.0F, 1.0F, 0.0F, 1.0F});
        }
    }
}

// Two turned walls ten centimeters apart fifty kilometers from a camera whose near plane lies a centimeter in front of it keep their order in every pixel with reversed logarithmic depth, whose far depths lie close to 0, where floats step finely.
TEST_P(GpuRenderer3DTest, KeepsSurfacesTenCentimetersApartFiftyKilometersAwayWithReversedLogarithmicDepth) {
    if (!fixture->engine().getService<haylen::graphics3d::Renderer3D>().getDepthConvention().reversedDepth) {
        GTEST_SKIP() << "This device keeps no reversed depth, so its far depths lie close to 1, where floats step coarsely.";
    }

    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D green = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    const math::Vec3 wide{10000.0F, 10000.0F, 1.0F};
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F);
    const math::Vec3 facing = turn.rotate(math::Vec3::forward());
    const math::Vec3 middle{0.0F, 0.0F, -50000.0F};
    static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose(middle, turn, wide)}));
    static_cast<void>(world->add({.mesh = wall, .materials = {green}, .transform = math::Mat4::compose(middle - facing * 0.1F, turn, wide)}));
    camera.nearPlane = 0.01F;
    camera.farPlane = 100000.0F;
    camera.logarithmicDepth = true;

    const graphics::Image image = readScene();
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            expectColor(image, x, y, {0.0F, 1.0F, 0.0F, 1.0F});
        }
    }
}

// A view with logarithmic depth ends at the far plane of its camera, so a wall past it does not draw while a wall before it does, and the wall past it draws once the far plane moves beyond it.
TEST_P(GpuRenderer3DTest, EndsAViewWithLogarithmicDepthAtTheFarPlaneOfItsCamera) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D green = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    const math::Vec3 wide{100.0F, 100.0F, 1.0F};
    static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose({-1000.0F, 0.0F, -146.0F}, math::Quat::identity(), wide)}));
    static_cast<void>(world->add({.mesh = wall, .materials = {green}, .transform = math::Mat4::compose({1000.0F, 0.0F, -46.0F}, math::Quat::identity(), wide)}));
    camera.farPlane = 100.0F;
    camera.logarithmicDepth = true;

    const graphics::Image image = readScene();
    expectColor(image, 2, kSize / 2, math::Color::black());
    expectColor(image, kSize - 3, kSize / 2, {0.0F, 1.0F, 0.0F, 1.0F});

    camera.farPlane = 200.0F;
    expectColor(readScene(), 2, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
}

// An orthographic view whose camera asks for logarithmic depth keeps the depth of clip space, which runs evenly along the distance, so it shows the nearer of two walls half a meter apart and ends at the far plane of its camera, with and without its depth prepass.
TEST_P(GpuRenderer3DTest, KeepsTheDepthOfClipSpaceInAnOrthographicViewWithLogarithmicDepth) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D green = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 1.0F, 0.0F, 1.0F}});
    const graphics3d::Material3D blue = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {0.0F, 0.0F, 1.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = wall, .materials = {red}, .transform = math::Mat4::compose({-10.0F, 0.0F, -6.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = wall, .materials = {green}, .transform = math::Mat4::compose({-10.0F, 0.0F, -5.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = wall, .materials = {blue}, .transform = math::Mat4::compose({10.0F, 0.0F, -60.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    camera.farPlane = 50.0F;
    camera.logarithmicDepth = true;

    for (const bool prepass : {false, true}) {
        camera.depthPrepass = prepass;
        const graphics::Image image = readScene();
        expectColor(image, 2, kSize / 2, {0.0F, 1.0F, 0.0F, 1.0F});
        expectColor(image, kSize - 3, kSize / 2, math::Color::black());
    }

    camera.farPlane = 100.0F;
    expectColor(readScene(), kSize - 3, kSize / 2, {0.0F, 0.0F, 1.0F, 1.0F});
}

// The ambient occlusion darkens the ambient light in the crease where a floor meets a wall, by the points of the hemisphere and by the horizons with their history, with standard and logarithmic depth, and leaves the light of the surfaces away from the crease as it is.
TEST_P(GpuRenderer3DTest, DarkensTheAmbientLightInTheCreaseOfAFloorAndAWall) {
    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Mesh3D square = makeWall(true);
    addLit(square, math::Mat4::compose({0.0F, -1.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    addLit(square, math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    camera.position = {0.0F, 1.0F, 3.0F};
    camera.lookAt({0.0F, -1.0F, -2.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const int crease = static_cast<int>(camera.project({0.0F, -1.0F, -2.0F}, destination).y);
    addMethods();

    for (const char* method : {"hemisphere", "horizons"}) {
        for (const bool logarithmic : {false, true}) {
            camera.logarithmicDepth = logarithmic;
            camera.effects.clear();
            const graphics::Image plain = readScene();
            camera.effects = {method};
            const graphics::Image occluded = readScene({}, kSettleFrames);

            float darkest = 1.0F;
            for (int y = std::max(0, crease - 4); y <= std::min(kSide - 1, crease + 4); ++y) {
                for (int x = kSide / 4; x < kSide * 3 / 4; ++x) {
                    darkest = std::min(darkest, readLight(occluded, x, y) / std::max(readLight(plain, x, y), 1e-4F));
                }
            }

            EXPECT_LT(darkest, 0.8F) << method << " with logarithmic depth " << logarithmic;
            for (int y = 0; y < kSide; ++y) {
                if (std::abs(y - crease) < 48) {
                    continue;
                }

                for (int x = 0; x < kSide; ++x) {
                    ASSERT_NEAR(readLight(occluded, x, y), readLight(plain, x, y), kLightTolerance) << "at " << x << ", " << y << " by " << method << " with logarithmic depth " << logarithmic;
                }
            }
        }
    }
}

// A box over a floor under the light of the sky alone, by both methods of the ambient occlusion and three radii. A box that floats higher than the radius leaves itself and the floor around and behind it as bright as without the effect, and a box on the floor hides about as much of the sky at its foot by either method.
TEST_P(GpuRenderer3DTest, DarkensTheFootOfABoxAndNothingBehindABoxPastTheRadius) {
    constexpr int kSide = 512;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    addLit(makeWall(true), math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {4.0F, 4.0F, 4.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();

    // The box and the camera grow with the radius, so it covers as many pixels each time.
    for (const float radius : {0.25F, 0.5F, 1.0F}) {
        const float side = radius * 2.0F;
        camera.position = math::Vec3{0.0F, 3.4F, 5.5F} * side;
        camera.lookAt(math::Vec3{0.0F, 0.2F, 0.6F} * side);
        for (const auto method : {graphics3d::AmbientOcclusion3D::Method::Hemisphere, graphics3d::AmbientOcclusion3D::Method::Horizons}) {
            const auto effect = std::make_shared<graphics3d::AmbientOcclusion3D>(fixture->engine().getGraphics(), graphics3d::AmbientOcclusion3D::Options{.radius = radius, .method = method});
            core::Connection offered = renderer.addEffect("measured", effect);
            const std::string_view name = core::EnumNames<graphics3d::AmbientOcclusion3D::Method>::name(method);
            for (const float height : {0.0F, radius * 1.2F}) {
                const graphics3d::MeshInstance3D box = world->add({.mesh = makeCube(1.0F), .materials = {material}, .transform = math::Mat4::compose({0.0F, radius + height, 0.0F}, math::Quat::identity(), {side, side, side})});
                camera.effects.clear();
                const graphics::Image plain = readScene();
                camera.effects = {"measured"};
                const graphics::Image occluded = readScene({}, kSettleFrames);
                world->remove(box);

                if (height > 0.0F) {
                    // The rows above the box show floor so far away that the radius is less than a pixel high.
                    float farthest = 0.0F;
                    for (int y = kSide / 8; y < kSide; ++y) {
                        for (int x = 0; x < kSide; ++x) {
                            farthest = std::max(farthest, readLight(plain, x, y) - readLight(occluded, x, y));
                        }
                    }

                    EXPECT_LE(farthest, kLightTolerance) << "A box past the radius of " << radius << " meters darkens the view by " << name << '.';
                    continue;
                }

                const math::Vec3 foot = camera.project({0.0F, 0.0F, radius * 1.1F}, destination);
                const int x = static_cast<int>(foot.x);
                const int y = static_cast<int>(foot.y);
                EXPECT_NEAR(1.0F - readLight(occluded, x, y) / readLight(plain, x, y), 0.38F, 0.08F) << "The foot of the box by " << name << " with a radius of " << radius << " meters.";
            }

            offered.disconnect();
        }
    }
}

// A floor that fills the view under a steep camera, lit from straight above by a sun with contact shadows and by the sky, keeps its light up to the pixels at the edges of the view with every effect of the screen, in half floats and in the 8 bits of a device without them, whose coarse steps of light turn even a slight darkening into a whole step: the rays and taps that land outside the view find nothing instead of reading the edge, and the horizons find the floor along each slice in the plane of the slice, so the floor raises no horizon above itself.
TEST_P(GpuRenderer3DTest, LeavesAFloorAsItIsToTheEdgesOfTheViewWithEveryEffect) {
    const graphics3d::Material3D polished = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 0.2F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {polished}, .transform = math::Mat4::compose({0.0F, -1.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    static_cast<void>(world->addLight({.intensity = 2.0F, .direction = {0.0F, -1.0F, 0.0F}, .contactShadows = true}));
    camera.position = {0.0F, 1.0F, 3.0F};
    camera.lookAt({0.0F, -1.0F, 1.0F});
    addMethods();

    for (const std::optional<gpu::Device::PixelFormat> format : {std::optional<gpu::Device::PixelFormat>{}, std::optional(gpu::Device::PixelFormat::Rgba8Srgb)}) {
        camera.colorFormat = format;
        camera.effects.clear();
        const graphics::Image plain = readScene();
        const char* light = format ? "8 bits" : "the format of the device";
        for (const char* effect : {"hemisphere", "horizons", "contactShadows", "screenReflections", "screenGlobalIllumination"}) {
            camera.effects = {effect};
            const graphics::Image affected = readScene({}, kSettleFrames);
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    ASSERT_GT(readLight(plain, x, y), 0.1F) << "The floor does not fill the view at " << x << ", " << y << ".";
                    ASSERT_NEAR(readLight(affected, x, y), readLight(plain, x, y), kLightTolerance) << "at " << x << ", " << y << " with " << effect << " in " << light;
                }
            }
        }
    }
}

// A crease looks the same all along it, so the horizons darken neighbor pixels of a row alike already in the first frame after a cut, when no history smooths their samples, as on an instance that comes into sight.
TEST_P(GpuRenderer3DTest, ShowsNoNoiseOfTheHorizonsInTheFirstFrameOfASurface) {
    constexpr int kSide = 256;
    constexpr float kGrain = 0.0002F;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Mesh3D square = makeWall(true);
    addLit(square, math::Mat4::compose({0.0F, -1.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    addLit(square, math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    camera.position = {0.0F, 1.0F, 3.0F};
    camera.lookAt({0.0F, -1.0F, -2.0F});
    addMethods();
    camera.effects = {"horizons"};
    static_cast<void>(readScene());
    camera.cut();
    const graphics::Image first = readScene();

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const int crease = static_cast<int>(camera.project({0.0F, -1.0F, -2.0F}, destination).y);
    float grain = 0.0F;
    int pairs = 0;
    for (int y = crease - 12; y <= crease + 12; ++y) {
        for (int x = kSide / 4; x < kSide * 3 / 4; ++x) {
            grain += std::abs(readLight(first, x, y) - readLight(first, x + 1, y)) / std::max(readLight(first, x, y), 1e-4F);
            ++pairs;
        }
    }

    EXPECT_LT(grain / static_cast<float>(pairs), kGrain);
}

// A box that moves away from where its occlusion darkened the floor leaves no trail behind: the history of the floor where the box stood holds a surface it no longer shows, which the depth of the frame before rejects, and the history around it is clipped to the light that the floor shows now, so two frames after the move the floor there is as bright as the floor without occlusion.
TEST_P(GpuRenderer3DTest, ForgetsTheOcclusionOfABoxThatMovedAway) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    addLit(makeWall(true), math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    const graphics3d::Material3D gray = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
    const graphics3d::MeshInstance3D box = world->add({.mesh = makeCube(0.6F), .materials = {gray}, .transform = math::Mat4::compose({-1.0F, 0.3F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
    camera.position = {0.0F, 4.0F, 3.0F};
    camera.lookAt({});
    camera.samples = 1;
    addMethods();
    camera.effects = {"horizons"};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 beside = camera.project({-0.6F, 0.0F, 0.0F}, destination);
    const graphics::Image settled = readScene({}, kSettleFrames);

    world->setTransform(box, math::Mat4::compose({1.5F, 0.3F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    const graphics::Image moved = readScene();
    camera.effects.clear();
    const graphics::Image plain = readScene();
    const float open = readLight(plain, static_cast<int>(beside.x), static_cast<int>(beside.y));
    EXPECT_LT(readLight(settled, static_cast<int>(beside.x), static_cast<int>(beside.y)), open * 0.9F);
    EXPECT_NEAR(readLight(moved, static_cast<int>(beside.x), static_cast<int>(beside.y)), open, kLightTolerance);
}

// A box on a floor under a low sun without shadow maps holds back the light of the sun on the floor beside it where its contact shadows reach, on the side away from the sun near the side of the box that the camera sees, and leaves the floor farther away and toward the sun in full light.
TEST_P(GpuRenderer3DTest, ShadowsTheFloorWhereABoxMeetsItWithContactShadows) {
    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    addLit(makeWall(true), math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    addLit(makeCube(0.4F), math::Mat4::compose({0.0F, 0.2F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-1.0F, -0.3F, 0.0F}.getNormalized(), .contactShadows = true}));
    camera.position = {0.0F, 3.0F, 2.0F};
    camera.lookAt({});
    camera.samples = 1;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    // clang-format off
    const auto lightAt = [&](const graphics::Image& image, math::Vec3 point) {
        const math::Vec3 pixel = camera.project(point, destination);
        return readLight(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y));
    };
    // clang-format on
    const graphics::Image plain = readScene();
    camera.effects = {"contactShadows"};
    const graphics::Image shadowed = readScene({}, kSettleFrames);

    EXPECT_LT(lightAt(shadowed, {-0.26F, 0.0F, 0.15F}), lightAt(plain, {-0.26F, 0.0F, 0.15F}) * 0.5F);
    for (const math::Vec3 point : {math::Vec3{-1.2F, 0.0F, 0.0F}, math::Vec3{0.5F, 0.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 0.8F}}) {
        EXPECT_NEAR(lightAt(shadowed, point), lightAt(plain, point), kLightTolerance) << "at " << point.x << ", " << point.z;
    }
}

// A polished metal floor without a sky to reflect mirrors a glowing red box that stands on it with the reflections of the screen, which take the light the view drew in the frame before, and stays black where its reflection leaves the view, while on a device that draws into or filters no half floats it reflects nothing but the sky.
TEST_P(GpuRenderer3DTest, MirrorsAGlowingBoxInAPolishedFloorWithTheReflectionsOfTheScreen) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Material3D mirror = graphics3d::Material3D::create({.baseColor = math::Color::white(), .metallic = 1.0F, .roughness = 0.0F});
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {mirror}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
    const graphics3d::MeshInstance3D box = world->add({.mesh = makeCube(1.0F), .materials = {glow}, .transform = math::Mat4::compose({0.0F, 0.5F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    camera.position = {0.0F, 1.0F, 2.0F};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 mirrored = camera.project({0.0F, -0.4F, -1.6F}, destination);
    const graphics::Image plain = readScene();
    camera.effects = {"screenReflections"};
    const graphics::Image reflected = readScene({}, kSettleFrames);

    const math::Color plainColor = plain.getPixel(static_cast<int>(mirrored.x), static_cast<int>(mirrored.y)).getLinear();
    const math::Color seen = reflected.getPixel(static_cast<int>(mirrored.x), static_cast<int>(mirrored.y)).getLinear();
    EXPECT_LT(plainColor.r, 0.02F);

    // A device that draws into or filters no half floats keeps no light of the frame before, so the floor reflects the sky alone, as without the effect.
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (graphics3d::ScreenReflections3D(graphics).getSupport(renderer.getTier(), graphics.getGpu().getCapabilities()).state != graphics3d::ViewEffect3D::Support::State::Supported) {
        EXPECT_NEAR(seen.r, plainColor.r, kLightTolerance);
        return;
    }

    EXPECT_GT(seen.r, 0.5F);
    EXPECT_LT(seen.g, 0.05F);
    EXPECT_LT(reflected.getPixel(kSide / 2, kSide - 1).getLinear().r, 0.02F);

    // A lamp in physical units under the exposure of a sunny day passes the brightest light that the frame before keeps, and the floor mirrors it as that light, 65504, instead of a light without end.
    constexpr float kSunny = 1e-5F;
    world->setMaterials(box, {graphics3d::Material3D::create({.baseColor = math::Color::black(), .emissiveColor = {1.0F, 0.0F, 0.0F, 1.0F}, .emissiveStrength = 1e9F})});
    camera.exposure = kSunny;
    const math::Color lamp = readScene({}, kSettleFrames).getPixel(static_cast<int>(mirrored.x), static_cast<int>(mirrored.y)).getLinear();
    EXPECT_NEAR(lamp.r, seen.r * 65504.0F * kSunny, 0.05F);
    EXPECT_LT(lamp.g, 0.05F);
}

// A polished floor under a bright sky shows the whole of a box that stands on it. A ray that meets the floor it starts from would find nothing and let its share of the sky through the box.
TEST_P(GpuRenderer3DTest, HidesTheSkyBehindWhatAPolishedFloorMirrors) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const graphics3d::ViewEffect3D::Support support = graphics3d::ScreenReflections3D(graphics).getSupport(renderer.getTier(), graphics.getGpu().getCapabilities());
    if (support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    constexpr int kSide = 128;
    target = graphics.createRenderTarget(kSide, kSide);
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}, .resolution = 16}));
    const graphics3d::Material3D mirror = graphics3d::Material3D::create({.baseColor = math::Color::white(), .metallic = 1.0F, .roughness = 0.0F});
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {mirror}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {glow}, .transform = math::Mat4::compose({0.0F, 0.5F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 1.0F, 2.0F};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    const math::Vec3 mirrored = camera.project({0.0F, -0.4F, -1.6F}, {0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)});
    const int x = static_cast<int>(mirrored.x);
    const int y = static_cast<int>(mirrored.y);
    EXPECT_GT(readScene().getPixel(x, y).getLinear().b, 0.9F);

    camera.effects = {"screenReflections"};
    const math::Color seen = readScene({}, kSettleFrames).getPixel(x, y).getLinear();
    EXPECT_GT(seen.r, 0.98F);
    EXPECT_LT(seen.b, 0.02F);
}

// A rough white floor beside a glowing red wall takes red light that the wall bounces onto it with the global illumination of the screen, strongest near the wall, while the floor without it stays dark, and stays as dark on a device where the effect falls back to the light of the sky.
TEST_P(GpuRenderer3DTest, BouncesTheLightOfAGlowingWallOntoTheFloorWithTheGlobalIlluminationOfTheScreen) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.baseColor = math::Color::white(), .roughness = 1.0F});
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {white}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}, .transform = math::Mat4::compose({-1.0F, 0.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
    camera.position = {1.0F, 2.5F, 2.5F};
    camera.lookAt({-0.5F, 0.0F, 0.0F});
    camera.samples = 1;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 near = camera.project({-0.8F, 0.0F, 0.0F}, destination);
    const graphics::Image plain = readScene();
    camera.effects = {"screenGlobalIllumination"};
    const graphics::Image bounced = readScene({}, kSettleFrames);

    const math::Color before = plain.getPixel(static_cast<int>(near.x), static_cast<int>(near.y)).getLinear();
    const math::Color after = bounced.getPixel(static_cast<int>(near.x), static_cast<int>(near.y)).getLinear();
    EXPECT_LT(before.r, 0.01F);

    // The portable tier and a device without half floats trace no global illumination, so the floor keeps the light of the sky alone, as without the effect.
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (graphics3d::ScreenGlobalIllumination3D(graphics).getSupport(renderer.getTier(), graphics.getGpu().getCapabilities()).state != graphics3d::ViewEffect3D::Support::State::Supported) {
        EXPECT_NEAR(after.r, before.r, kLightTolerance);
        return;
    }

    EXPECT_GT(after.r, 0.05F);
    EXPECT_LT(after.g, after.r * 0.2F);
}

// A floor lit by a square rectangle light takes the light that the reflection of the mesh program gathers over the square, the diffuse light of Lambert and the reflection of GGX with Fresnel, which the test sums over a grid of points of the square, within the error of the fit of the linearly transformed cosines: a rough plastic seen from above under a light of 10 nits a meter above it, and a smoother metal under one of 4 nits, whose light is its reflection alone, seen at a slant with the light where it mirrors the view, so the table is read along the right axes.
TEST_P(GpuRenderer3DTest, LightsAFloorUnderARectangleLightAsItsReflectionGathersIt) {
    const math::Vec3 point{0.3F, 0.0F, 0.2F};
    const math::Vec2 size{1.0F, 1.0F};
    const math::Vec3 widthAxis{1.0F, 0.0F, 0.0F};
    const float base = kGray.getLinear().g;
    // clang-format off
    const auto gather = [&](math::Vec3 eye, float roughness, float metallic, math::Vec3 center, math::Vec3 facing, float luminance) {
        const float alpha = std::max(roughness * roughness, 0.002F);
        const float alpha2 = alpha * alpha;
        const math::Vec3 v = (eye - point).getNormalized();
        const math::Vec3 across = widthAxis * size.x;
        const math::Vec3 up = math::Vec3::cross(facing, widthAxis) * size.y;
        constexpr int kSteps = 256;
        double sum = 0.0;
        for (int row = 0; row < kSteps; ++row) {
            for (int column = 0; column < kSteps; ++column) {
                const float u = (static_cast<float>(column) + 0.5F) / kSteps - 0.5F;
                const float w = (static_cast<float>(row) + 0.5F) / kSteps - 0.5F;
                const math::Vec3 toLight = center + across * u + up * w - point;
                const float distance2 = toLight.getLengthSquared();
                const math::Vec3 l = toLight / std::sqrt(distance2);
                const float nl = l.y;
                const float nv = v.y;
                const math::Vec3 h = (l + v).getNormalized();
                const float spread = h.y * h.y * (alpha2 - 1.0F) + 1.0F;
                const float distribution = alpha2 / (math::Math::kPi * spread * spread);
                const float visibility = 0.5F / (nl * std::sqrt(nv * nv * (1.0F - alpha2) + alpha2) + nv * std::sqrt(nl * nl * (1.0F - alpha2) + alpha2));
                const float f0 = 0.04F + (base - 0.04F) * metallic;
                const float fresnel = f0 + (1.0F - f0) * std::pow(1.0F - math::Vec3::dot(v, h), 5.0F);
                const float reflected = base * (1.0F - metallic) / math::Math::kPi + distribution * visibility * fresnel;
                const float solidAngle = -math::Vec3::dot(l, facing) / distance2 * (size.x * size.y) / (kSteps * kSteps);
                sum += static_cast<double>(reflected * nl * solidAngle);
            }
        }
        return static_cast<float>(sum) * luminance;
    };
    // clang-format on

    const math::Vec3 slant{0.3F, 2.0F, 3.66F};
    const math::Vec3 mirrored = (point - slant).getNormalized() * math::Vec3{1.0F, -1.0F, 1.0F};
    const graphics3d::Mesh3D floor = makeWall(true);
    for (const auto& [eye, roughness, metallic, center, facing, luminance] : {std::tuple{math::Vec3{0.3F, 4.0F, 0.25F}, 1.0F, 0.0F, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, -1.0F, 0.0F}, 10.0F}, std::tuple{slant, 0.4F, 1.0F, point + mirrored * 1.5F, -mirrored, 4.0F}}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .metallic = metallic, .roughness = roughness});
        static_cast<void>(world->add({.mesh = floor, .materials = {material}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F})}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Rectangle, .intensity = luminance, .position = center, .direction = facing, .range = 100.0F, .size = size, .widthAxis = widthAxis}));
        camera.position = eye;
        camera.fieldOfView = 0.05F;
        camera.lookAt(point);
        const graphics::Image image = readScene();

        float seen = 0.0F;
        for (const int y : {kSize / 2 - 1, kSize / 2}) {
            for (const int x : {kSize / 2 - 1, kSize / 2}) {
                seen += readLight(image, x, y) * 0.25F;
            }
        }

        const float expected = gather(eye, roughness, metallic, center, facing, luminance);
        EXPECT_NEAR(seen, expected, expected * 0.08F) << "with a roughness of " << roughness;
    }
}

// Each way in which a light shines gives a wall the light that its units promise, seen straight on under a light one meter above it: a round panel by the share of the half of space that it covers, a lamp in lumens, a lamp that takes light from the sun, lamps that share a layer with the wall or none, a lamp half faded by its distance from the camera, a lamp without highlights over a metal, and the highlight of a smooth metal, as wide as the source of the lamp makes it.
TEST_P(GpuRenderer3DTest, ShinesEachKindOfLightByItsUnits) {
    using Light = lighting3d::Light3D;
    using Type = Light::Type;
    struct Case {
        std::string_view name;
        Light light;
        float expected = 0.0F;
        float metallic = 0.0F;
        float roughness = 1.0F;
        bool sun = false;
    };

    // The light that the rough gray wall sends to the camera for each lux, and that of the metal by the peak of GGX, whose squared width the square of half the angle of the source widens.
    constexpr float kPi = math::Math::kPi;
    constexpr float kLux = 0.216F / kPi;
    constexpr math::Vec3 kAbove{0.0F, 0.0F, 1.0F};
    constexpr math::Vec3 kDown{0.0F, 0.0F, -1.0F};
    const float peak = kGray.getLinear().g / (4.0F * kPi * (0.0016F + 0.01F));
    const std::array cases{
        Case{.name = "disk", .light = {.type = Type::Disk, .intensity = 5.0F, .position = kAbove, .direction = kDown, .range = 100.0F}, .expected = 5.0F * kPi * 0.2F * kLux}, Case{.name = "lumens", .light = {.type = Type::Point, .intensity = 8.0F * kPi, .intensityUnit = Light::IntensityUnit::Lumens, .position = kAbove, .range = 100.0F}, .expected = 2.0F * kLux}, Case{.name = "negative", .light = {.type = Type::Point, .intensity = -1.0F, .position = kAbove, .range = 100.0F}, .expected = (kPi - 1.0F) * kLux, .sun = true}, Case{.name = "stronger negative", .light = {.type = Type::Point, .intensity = -9.0F, .position = kAbove, .range = 100.0F}, .expected = 0.0F, .sun = true}, Case{.name = "shared layer", .light = {.type = Type::Point, .intensity = 2.0F, .layers = 3, .position = kAbove, .range = 100.0F}, .expected = 2.0F * kLux}, Case{.name = "other layer", .light = {.type = Type::Point, .intensity = 2.0F, .layers = 2, .position = kAbove, .range = 100.0F}, .expected = 0.0F}, Case{.name = "distance", .light = {.type = Type::Point, .intensity = 4.0F, .position = kAbove, .range = 100.0F, .maxDistance = 4.0F, .fadeDistance = 2.0F}, .expected = 2.0F * kLux}, Case{.name = "no highlight", .light = {.type = Type::Point, .intensity = 1.2F, .specular = 0.0F, .position = kAbove * 2.0F, .range = 100.0F}, .expected = 0.0F, .metallic = 1.0F, .roughness = 0.2F}, Case{.name = "wide source", .light = {.type = Type::Point, .intensity = 1.2F, .position = kAbove * 2.0F, .range = 100.0F, .sourceRadius = 0.4F}, .expected = 0.3F * peak, .metallic = 1.0F, .roughness = 0.2F},
    };

    const graphics3d::Mesh3D wall = makeWall(true);
    for (const Case& entry : cases) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .metallic = entry.metallic, .roughness = entry.roughness});
        static_cast<void>(world->add({.mesh = wall, .materials = {material}, .layers = 1}));
        static_cast<void>(world->addLight(entry.light));
        if (entry.sun) {
            static_cast<void>(world->addLight({.intensity = kPi, .direction = kDown}));
        }

        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), entry.expected, std::max(entry.expected * 0.08F, 0.004F)) << entry.name;
    }
}

// A picture whose only white quarter lies at its top left lights the same quarter of a wall seen straight on, as bright as the light without it, through the cone of a spot light, the tile of a directional light and the panorama around a point light that looks at the wall.
TEST_P(GpuRenderer3DTest, ShinesThroughTheCookieOfEachKindOfLight) {
    using Type = lighting3d::Light3D::Type;
    constexpr int kSide = 64;
    graphics::Image picture(kSide, kSide, math::Color::black());
    for (int index = 0; index < kSide * kSide / 4; ++index) {
        picture.setPixel(index % (kSide / 2), index / (kSide / 2), math::Color::white());
    }

    const graphics::Texture cookie = fixture->engine().getGraphics().createTexture(picture, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const std::array<std::pair<std::string_view, lighting3d::Light3D>, 3> cases{{
        {"spot", {.type = Type::Spot, .intensity = 40.0F, .position = {0.0F, 0.0F, 4.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 100.0F}},
        {"directional", {.type = Type::Directional, .intensity = 2.0F, .direction = {0.0F, 0.0F, -1.0F}, .size = {8.0F, 8.0F}}},
        {"point", {.type = Type::Point, .intensity = 40.0F, .position = {0.0F, 0.0F, 4.0F}, .range = 100.0F, .widthAxis = {0.0F, 0.0F, -1.0F}}},
    }};

    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F})}}));
    const graphics3d::LightInstance3D light = world->addLight({});
    for (const auto& [name, options] : cases) {
        world->setLight(light, options);
        const graphics::Image bare = readScene();
        lighting3d::Light3D shaped = options;
        shaped.cookie = cookie;
        world->setLight(light, shaped);
        const graphics::Image shown = readScene();
        for (const auto& [x, y] : {std::pair{kSize / 4, kSize / 4}, std::pair{kSize * 3 / 4, kSize / 4}, std::pair{kSize / 4, kSize * 3 / 4}, std::pair{kSize * 3 / 4, kSize * 3 / 4}}) {
            const bool lit = x < kSize / 2 && y < kSize / 2;
            const float whole = readLight(bare, x, y);
            EXPECT_GT(whole, 0.05F) << name;
            EXPECT_NEAR(readLight(shown, x, y), lit ? whole : 0.0F, 0.02F) << name << " at " << x << ", " << y;
        }
    }
}

// The chunks of three levels and more that a terrain of hills picks around a viewer at its corner meet without cracks, so the clear color behind the terrain shows through no pixel of a view from above.
TEST_P(GpuRenderer3DTest, DrawsTheChunksOfATerrainOfMixedLevelsWithoutCracks) {
    constexpr int kResolution = 65;
    terrain3d::Terrain3D hills({.resolution = kResolution, .size = 16.0F, .height = 4.0F, .position = {-8.0F, 0.0F, -8.0F}, .chunkCells = 4});
    std::vector<float> heights;
    heights.reserve(static_cast<std::size_t>(kResolution * kResolution));
    for (int row = 0; row < kResolution; ++row) {
        for (int column = 0; column < kResolution; ++column) {
            heights.push_back(2.0F + std::sin(static_cast<float>(column) * 0.37F) * std::cos(static_cast<float>(row) * 0.29F) * 1.5F);
        }
    }

    hills.setHeights(heights);
    const std::array tiles{terrain3d::TerrainLod3D::Tile{.terrain = &hills}};
    terrain3d::TerrainLod3D lod;
    const std::span<const terrain3d::TerrainLod3D::Chunk> chunks = lod.select(tiles, {-8.0F, 3.0F, -8.0F}, {});
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    std::set<int> levels;
    int stitched = 0;
    for (const terrain3d::TerrainLod3D::Chunk& chunk : chunks) {
        levels.insert(chunk.level);
        stitched += chunk.stitches != 0 ? 1 : 0;
        const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), terrain3d::TerrainLod3D::buildMesh(tiles, chunk));
        const math::Mat4 place = math::Mat4::compose(terrain3d::TerrainLod3D::getOrigin(hills, chunk), math::Quat::identity(), {1.0F, 1.0F, 1.0F});
        static_cast<void>(world->add({.mesh = mesh, .materials = {white}, .transform = place}));
    }

    EXPECT_GE(levels.size(), 3U);
    EXPECT_GT(stitched, 0);
    camera.clearColor = {1.0F, 0.0F, 0.0F, 1.0F};
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 15.0F;
    camera.position = {0.0F, 20.0F, 0.0F};
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F);
    camera.farPlane = 50.0F;
    const graphics::Image image = readScene();

    int cracks = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            cracks += image.getPixel(x, y).g < 0.5F ? 1 : 0;
        }
    }

    EXPECT_EQ(cracks, 0);
}

// The ground of a terrain component looks the same right before and right after its four chunks take the place of the one of the next level, since their vertices already travelled to its surface, while the same chunks show other hills where they keep their own shape.
TEST_P(GpuRenderer3DTest, ChangesTheLevelOfATerrainWithoutShowingIt) {
    constexpr int kResolution = 65;
    constexpr float kSide = 64.0F;
    const auto hills = std::make_shared<terrain3d::Terrain3D>(terrain3d::Terrain3D::Options{.resolution = kResolution, .size = kSide, .height = 12.0F, .chunkCells = 8});
    std::vector<float> heights;
    for (int row = 0; row < kResolution; ++row) {
        for (int column = 0; column < kResolution; ++column) {
            heights.push_back(6.0F + std::sin(static_cast<float>(column) * 0.31F) * std::cos(static_cast<float>(row) * 0.27F) * 5.0F);
        }
    }
    hills->setHeights(heights);

    core::Engine& engine = fixture->engine();
    auto& graphics = engine.getService<graphics3d::Graphics3DPlugin>();
    auto& terrains = engine.getService<terrain3d::Terrain3DPlugin>();
    const std::shared_ptr<nodes::World> nodes = engine.getService<nodes::NodesPlugin>().createWorld();
    nodes::Component ground = nodes->getTree<nodes3d::NodeTree3D>()->add({}).addComponent(terrains.getTerrainType());
    graphics3d::Material3D::Options options;
    options.shader = graphics.getShaders().getSurface("terrain");
    terrains.setMaterial(ground, graphics3d::Material3D::create(options));
    terrains.setTerrain(ground, hills);
    world = graphics.getRenderWorld(*nodes);
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.4F, -1.0F, -0.6F}}));

    camera.position = {32.0F, 100.0F, 150.0F};
    camera.fieldOfView = 0.45F;
    camera.lookAt({32.0F, 4.0F, 32.0F});
    const terrain3d::Terrain3D::Range& range = hills->getRange(hills->getLevelCount() - 1, 0, 0);
    const math::Box3D box{.min = {0.0F, range.minimum, 0.0F}, .max = {kSide, range.maximum, kSide}};
    const float sides = math::Vec3::distance(camera.position, box.clamp(camera.position)) / kSide;

    // clang-format off
    const auto drawAt = [&](float lodDistance, std::size_t chunks) {
        ground.set("lodDistance", core::Variant::fromNumber(lodDistance));
        // A chunk joins the world hidden until its programs compiled, so the wait ends once the view drew every chunk.
        EXPECT_TRUE(fixture->frameUntil([&] { return readStats().instances == chunks && world->size() == chunks; }, test::EngineFixture::kCompileTimeout)) << "The terrain draws " << world->size() << " chunks instead of " << chunks << ".";
        return readScene();
    };
    // clang-format on
    const graphics::Image before = drawAt(sides * 0.999F, 1);
    const graphics::Image after = drawAt(sides * 1.001F, 4);
    const graphics::Image detailed = drawAt(sides * 1.95F, 4);

    int changed = 0;
    int shaped = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float middle = before.getPixel(x, y).g;
            changed += std::fabs(after.getPixel(x, y).g - middle) > 0.02F ? 1 : 0;
            shaped += std::fabs(detailed.getPixel(x, y).g - middle) > 0.02F ? 1 : 0;
        }
    }

    EXPECT_LE(changed, kSize * kSize / 100);
    EXPECT_GT(shaped, kSize * kSize / 10);
}

// The copies of a batch draw at the places of their matrices, each in the tint of its copy times the color of its material, and nothing draws between them.
TEST_P(GpuRenderer3DTest, DrawsEveryCopyOfABatchAtItsPlaceInItsTint) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const graphics3d::MeshInstance3D squares = world->add({.mesh = wall, .materials = {white}});
    const std::vector<math::Mat4> copies{math::Mat4::compose({-1.0F, 0.0F, 0.0F}, math::Quat::identity(), {0.05F, 0.05F, 1.0F}), math::Mat4::compose({1.0F, 0.0F, 0.0F}, math::Quat::identity(), {0.05F, 0.05F, 1.0F})};
    world->setBatch(squares, graphics3d::Copies3D{.transforms = copies, .tints = {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}}});
    const graphics::Image image = readScene();

    expectColor(image, 18, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
    expectColor(image, 45, kSize / 2, {0.0F, 0.0F, 1.0F, 1.0F});
    expectColor(image, kSize / 2, kSize / 2, math::Color::black());
}

// A box is its own mirror image, so a box whose scale is negative on one axis or on three shows the same faces in the same light as the box itself, in every way that a surface draws and casts its shadow, while a box drawn inside out would show its far faces.
TEST_P(GpuRenderer3DTest, DrawsMirroredInstancesWithTheirFacesOut) {
    using Alpha = graphics3d::Material3D::AlphaMode;
    using Method = lighting3d::Light3D::ShadowMethod;
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}), {.shadowVolume = true});
    const graphics3d::Mesh3D floor = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::plane({.size = {20.0F, 20.0F}}));
    const std::array<graphics3d::Material3D::Options, 5> looks{{
        {.baseColor = kGray},
        {.baseColor = kGray, .doubleSided = true},
        {.baseColor = kGray, .alphaMode = Alpha::Mask},
        {.baseColor = {.r = 0.8F, .g = 0.3F, .b = 0.2F, .a = 0.5F}, .alphaMode = Alpha::Blend},
        {.baseColor = {.r = 0.8F, .g = 0.3F, .b = 0.2F, .a = 0.5F}, .alphaMode = Alpha::Blend, .doubleSided = true},
    }};
    camera.position = {0.0F, 2.5F, 3.0F};
    camera.lookAt({0.0F, 0.5F, 0.0F});
    // clang-format off
    const auto draw = [&](const graphics3d::Material3D::Options& look, Method method, math::Vec3 scale) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addLit(floor, math::Mat4::identity());
        static_cast<void>(world->add({.mesh = box, .materials = {graphics3d::Material3D::create(look)}, .transform = math::Mat4::compose({0.0F, 0.75F, 0.0F}, math::Quat::identity(), scale)}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {-0.4F, -1.0F, -0.3F}, .castsShadows = castsShadows(), .shadowMethod = method}));
        return readScene();
    };
    // clang-format on
    for (std::size_t look = 0; look < looks.size(); ++look) {
        for (const Method method : {Method::Map, Method::Volume, Method::Planar}) {
            const graphics::Image plain = draw(looks[look], method, {1.0F, 1.0F, 1.0F});
            ASSERT_GT(readLight(plain, kSize / 2, kSize / 2), 0.02F);
            for (const math::Vec3 scale : {math::Vec3{-1.0F, 1.0F, 1.0F}, math::Vec3{-1.0F, -1.0F, -1.0F}}) {
                SCOPED_TRACE(std::format("look {}, method {}, scale on y {}", look, static_cast<int>(method), scale.y));
                const graphics::Image mirrored = draw(looks[look], method, scale);
                for (int y = 2; y < kSize; y += 5) {
                    for (int x = 2; x < kSize; x += 5) {
                        expectColor(mirrored, x, y, plain.getPixel(x, y));
                    }
                }
            }
        }
    }
}

// A mesh whose faces wind the wrong way shows its far inside instead of its near side, so every primitive looks the same with and without its back faces, lit from the camera.
TEST_P(GpuRenderer3DTest, DrawsEveryPrimitiveWithItsFacesOut) {
    using Primitives = graphics3d::Primitives3D;
    const std::vector<std::vector<math::Vec2>> frame{{{-0.5F, -0.5F}, {0.5F, -0.5F}, {0.5F, 0.5F}, {-0.5F, 0.5F}}, {{-0.2F, -0.2F}, {-0.2F, 0.2F}, {0.2F, 0.2F}, {0.2F, -0.2F}}};
    const std::vector<math::Vec2> vase{{0.0F, -0.5F}, {0.4F, -0.4F}, {0.2F, 0.2F}, {0.3F, 0.5F}, {0.0F, 0.5F}};
    const std::vector<math::Vec2> square{{-0.2F, -0.2F}, {0.2F, -0.2F}, {0.2F, 0.2F}, {-0.2F, 0.2F}};
    const math::Spline3D curve({{-0.6F, -0.3F, 0.0F}, {-0.2F, 0.3F, 0.2F}, {0.2F, -0.3F, -0.2F}, {0.6F, 0.3F, 0.0F}});
    const std::string drawing = R"(<svg viewBox="0 0 100 100"><rect width="100" height="100" fill="#ffffff"/><circle cx="50" cy="50" r="30" fill="#c0c0c0"/></svg>)";
    const graphics::VectorImage logo = graphics::VectorFormats().open({reinterpret_cast<const std::uint8_t*>(drawing.data()), drawing.size()});
    const auto letters = fixture->engine().getService<text::FontLibrary>().getDefaultFont()->layout("Ag", {.size = 80.0F, .bold = true, .underline = true});
    // clang-format off
    const std::vector<std::pair<std::string_view, graphics3d::MeshData3D>> primitives{
        {"box", Primitives::box({})},
        {"roundedBox", Primitives::roundedBox({})},
        {"sphere", Primitives::sphere({})},
        {"icosphere", Primitives::icosphere({})},
        {"capsule", Primitives::capsule({.radius = 0.3F, .height = 1.2F})},
        {"cylinder", Primitives::cylinder({})},
        {"cone", Primitives::cylinder({.topRadius = 0.0F})},
        {"prism", Primitives::prism({})},
        {"plane", Primitives::plane({})},
        {"quad", Primitives::quad({})},
        {"ring", Primitives::ring({})},
        {"torus", Primitives::torus({})},
        {"torusKnot", Primitives::torusKnot({})},
        {"tetrahedron", Primitives::tetrahedron({})},
        {"octahedron", Primitives::octahedron({})},
        {"dodecahedron", Primitives::dodecahedron({})},
        {"icosahedron", Primitives::icosahedron({.subdivisions = 2})},
        {"shape", Primitives::shape(frame, {})},
        {"extrude", Primitives::extrude(frame, {.depth = 0.4F, .steps = 2, .bevelThickness = 0.05F, .bevelSize = 0.05F})},
        {"lathe", Primitives::lathe(vase, {})},
        {"tube", Primitives::tube(curve, {.capped = true})},
        {"sweep", Primitives::sweep(square, curve, {})},
        {"text", Primitives::text(*letters, {.extrude = {.depth = 0.2F}})},
        {"vectorImage", Primitives::vectorImage(logo, {.extrude = {.depth = 0.2F}}).mesh},
    };
    // clang-format on
    camera.position = {1.0F, 1.2F, 1.8F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    // Each pixel shows one face, since the test asks which face shows and not how much of a pixel an outline covers.
    camera.samples = 1;
    // clang-format off
    const auto draw = [&](const graphics3d::Mesh3D& mesh, bool doubleSided) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F, .doubleSided = doubleSided});
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {material, material}}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = -camera.position}));
        return readScene();
    };
    // clang-format on
    for (const auto& [name, data] : primitives) {
        SCOPED_TRACE(name);
        const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
        const graphics::Image faces = draw(mesh, false);
        const graphics::Image both = draw(mesh, true);
        int lit = 0;
        int different = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                lit += readLight(faces, x, y) > 0.02F ? 1 : 0;
                different += std::abs(readLight(faces, x, y) - readLight(both, x, y)) > 0.02F ? 1 : 0;
            }
        }

        EXPECT_GT(lit, kSize) << "The primitive shows no face that the light of the camera reaches.";
        EXPECT_LE(different, lit / 100) << "Its back faces show where its front faces should.";
    }
}

// The copies of a batch show their front faces whether their matrices mirror them or not, each in its own tint, and a mirrored instance of the batch turns all of them over and still shows their front faces.
TEST_P(GpuRenderer3DTest, DrawsMirroredCopiesBesideTheOthersOfABatch) {
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const graphics3d::MeshInstance3D squares = world->add({.mesh = makeWall(false), .materials = {white}});
    const std::vector<math::Mat4> copies{math::Mat4::compose({-1.0F, 0.0F, 0.0F}, math::Quat::identity(), {-0.05F, 0.05F, 1.0F}), math::Mat4::compose({1.0F, 0.0F, 0.0F}, math::Quat::identity(), {0.05F, 0.05F, 1.0F})};
    world->setBatch(squares, graphics3d::Copies3D{.transforms = copies, .tints = {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}}});
    const graphics::Image image = readScene();
    expectColor(image, 18, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
    expectColor(image, 45, kSize / 2, {0.0F, 0.0F, 1.0F, 1.0F});

    world->setTransform(squares, math::Mat4::compose({}, math::Quat::identity(), {-1.0F, 1.0F, 1.0F}));
    const graphics::Image turned = readScene();
    expectColor(turned, 18, kSize / 2, {0.0F, 0.0F, 1.0F, 1.0F});
    expectColor(turned, 45, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
}

// A node of a glTF file whose scale is negative on one axis shows the mirror image of the node beside it.
TEST_P(GpuRenderer3DTest, DrawsAGltfNodeOfANegativeScaleAsAMirrorImage) {
    const std::array<float, 9> corners{0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};
    const auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(corners)>>(corners);
    fixture->package().setFile("content/halves.bin", std::vector<std::uint8_t>(bytes.begin(), bytes.end()));
    // clang-format off
    constexpr std::string_view kDocument = R"({
        "asset": {"version": "2.0"},
        "buffers": [{"uri": "halves.bin", "byteLength": 36}],
        "bufferViews": [{"buffer": 0, "byteLength": 36}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0, 0, 0], "max": [1, 1, 0]}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0}}]}],
        "nodes": [{"mesh": 0}, {"mesh": 0, "scale": [-1, 1, 1]}],
        "scenes": [{"nodes": [0, 1]}],
        "scene": 0
    })";
    // clang-format on
    fixture->package().setFile("content/halves.gltf", std::vector<std::uint8_t>(kDocument.begin(), kDocument.end()));

    auto& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
    const std::shared_ptr<nodes::World> nodes = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
    const auto model = fixture->engine().getAssets().load<graphics3d::Model3D>("model3d", "halves.gltf");
    static_cast<void>(graphics.instantiate(model, *nodes->getTree<nodes3d::NodeTree3D>(), {}, {}));
    world = graphics.getRenderWorld(*nodes);
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
    camera.position = {0.0F, 0.4F, 2.0F};
    const graphics::Image image = readScene();
    EXPECT_GT(readLight(image, kSize / 2 + 6, kSize / 2), 0.1F);
    for (int x = 2; x < kSize / 2; x += 3) {
        expectColor(image, x, kSize / 2, image.getPixel(kSize - 1 - x, kSize / 2));
    }
}

// The surface shader that the build compiles from a procedural graph shows the colors of the texture that the engine paints from the same graph, those of the image that the graph reads among them, and keeps the edge between two squares sharp up close, where the painted texture blurs.
TEST_P(GpuRenderer3DTest, KeepsTheEdgesOfACompiledProceduralGraphSharpUpClose) {
    const std::span<const std::uint8_t> file = core::EmbeddedFiles::getProceduralWallModel();
    core::Json document = core::Json::parse(file.begin(), file.end());
    document["extensionsUsed"].push_back("HAYLEN_material_shader");
    document["materials"][0]["extensions"]["HAYLEN_material_shader"] = core::Json::parse(R"({"uri": "wall.shader", "textures": [{"name": "image0", "color": true, "texture": {"index": 0}}]})");
    const std::string compiled = document.dump();
    const std::span<const std::uint8_t> shader = core::EmbeddedFiles::getProceduralWallShader();
    fixture->package().setFile("content/painted.gltf", std::vector<std::uint8_t>(file.begin(), file.end()));
    fixture->package().setFile("content/compiled.gltf", std::vector<std::uint8_t>(compiled.begin(), compiled.end()));
    fixture->package().setFile("content/wall.shader", std::vector<std::uint8_t>(shader.begin(), shader.end()));

    // The view shows 6 centimeters of the wall around the edge between a blue square and an orange one, where a texel of the painted texture covers a quarter of its width.
    camera.position = {-0.25F, 0.375F, 1.0F};
    camera.fieldOfView = 0.06F;
    const std::array<std::pair<const char*, bool>, 2> kModels{{{"painted.gltf", false}, {"compiled.gltf", true}}};
    for (const auto& [name, isSharp] : kModels) {
        SCOPED_TRACE(name);
        auto& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
        const std::shared_ptr<nodes::World> nodes = fixture->engine().getService<nodes::NodesPlugin>().createWorld();
        const auto model = fixture->engine().getAssets().load<graphics3d::Model3D>("model3d", name, core::Json{{"proceduralSize", 64}});
        static_cast<void>(graphics.instantiate(model, *nodes->getTree<nodes3d::NodeTree3D>(), {}, {}));
        world = graphics.getRenderWorld(*nodes);

        const graphics::Image image = readScene();
        expectColor(image, 2, kSize / 2, math::Color::fromRgba8(0, 0, 255));
        expectColor(image, kSize - 3, kSize / 2, math::Color::fromRgba8(255, 128, 0));
        int blended = 0;
        for (int x = 0; x < kSize; ++x) {
            const float blue = image.getPixel(x, kSize / 2).b;
            blended += blue > 0.1F && blue < 0.9F ? 1 : 0;
        }

        if (isSharp) {
            EXPECT_LE(blended, 1);
        } else {
            EXPECT_GE(blended, 8);
        }
    }
}

// A hundred thousand copies in two batches tile a region of the view without a gap, in a handful of draw calls instead of one for each copy.
TEST_P(GpuRenderer3DTest, DrawsAHundredThousandCopiesInTwoBatchesWithoutADrawForEach) {
    constexpr int kColumns = 400;
    constexpr int kCopies = 50000;
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    for (int batch = 0; batch < 2; ++batch) {
        std::vector<math::Mat4> copies;
        copies.reserve(kCopies);
        for (int index = 0; index < kCopies; ++index) {
            const int cell = batch * kCopies + index;
            const math::Vec3 place{static_cast<float>(cell % kColumns) * 0.01F - 2.0F, static_cast<float>(cell / kColumns) * 0.01F - 1.25F, 0.0F};
            copies.push_back(math::Mat4::compose(place, math::Quat::identity(), {0.0006F, 0.0006F, 1.0F}));
        }

        const graphics3d::MeshInstance3D squares = world->add({.mesh = wall, .materials = {white}});
        world->setBatch(squares, copies);
    }

    const graphics::Image image = readScene();

    int gaps = 0;
    for (int y = 18; y <= 46; ++y) {
        for (int x = 8; x <= 56; ++x) {
            gaps += readLight(image, x, y) < 0.9F ? 1 : 0;
        }
    }

    EXPECT_EQ(gaps, 0);
    EXPECT_LE(readStats().drawCalls, 8U);
}

// A particle faces the camera at its place, and an additive one adds its light to the wall behind it, while one of the normal blend covers the wall.
TEST_P(GpuRenderer3DTest, AddsTheLightOfAnAdditiveParticleToTheWallBehindIt) {
    addAt(makeWall(false), -1.0F, {0.0F, 1.0F, 0.0F, 1.0F});
    for (const auto& [blend, green] : {std::pair{graphics3d::Material3D::Blend::Additive, 1.0F}, std::pair{graphics3d::Material3D::Blend::Normal, 0.0F}}) {
        const std::shared_ptr<particles3d::ParticleEmitter3D> spark = addSpark(makeGlow(blend));
        const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
        EXPECT_NEAR(seen.r, 0.5F, kLightTolerance) << "with a green of " << green;
        EXPECT_NEAR(seen.g, green, kLightTolerance) << "with a green of " << green;
        world->removePart(*spark);
    }
}

// The quad of a particle stands to the camera, stretches along its velocity, lies flat on the ground or stands upright, and a mesh takes its place with the material of its own.
TEST_P(GpuRenderer3DTest, TurnsParticlesByTheirFacing) {
    using Facing = particles3d::EmitterConfig3D::Facing;
    struct Look {
        particles3d::EmitterConfig3D config;
        bool above;
        bool beside;
    };

    const math::FloatRange size{1.0F, 1.0F};
    const std::array looks{
        Look{{.startSize = size, .endSize = size}, true, false}, Look{{.speed = {1.0F, 1.0F}, .direction = {1.0F, 0.0F, 0.0F}, .spread = 0.0F, .startSize = {0.2F, 0.2F}, .endSize = {0.2F, 0.2F}, .stretch = 2.5F, .facing = Facing::Velocity}, false, true}, Look{{.startSize = size, .endSize = size, .facing = Facing::Horizontal}, false, false}, Look{{.startSize = size, .endSize = size, .facing = Facing::Vertical}, true, false}, Look{{.startSize = {0.5F, 0.5F}, .endSize = {0.5F, 0.5F}, .mesh = makeWall(false), .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit})}}, true, true},
    };
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (std::size_t index = 0; index < looks.size(); ++index) {
        const std::shared_ptr<particles3d::ParticleEmitter3D> spark = addSpark(looks[index].config);
        const graphics::Image image = readScene();
        const math::Vec3 above = camera.project({0.0F, 0.4F, 0.0F}, destination);
        const math::Vec3 beside = camera.project({0.8F, 0.0F, 0.0F}, destination);
        EXPECT_EQ(readLight(image, static_cast<int>(above.x), static_cast<int>(above.y)) > 0.5F, looks[index].above) << "for the look " << index;
        EXPECT_EQ(readLight(image, static_cast<int>(beside.x), static_cast<int>(beside.y)) > 0.5F, looks[index].beside) << "for the look " << index;
        world->removePart(*spark);
    }
}

// An emitter that simulates on the GPU draws the same particles as one on the CPU while nothing about them is random: they fall, bounce off the floor, follow an attractor of the world, draw trails, leave others behind as they die and stay in place with their trails as the origin of the world moves. They also bounce off the ball of a distance field while the wind of a vector field carries them.
TEST_P(GpuRenderer3DTest, SimulatesParticlesOnTheGpuAsTheCpuDoes) {
    using Config = particles3d::EmitterConfig3D;
    particles3d::Particles3DPlugin& plugin = fixture->engine().getService<particles3d::Particles3DPlugin>();
    if (const particles3d::Particles3DPlugin::Support support = plugin.getSupport(); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    // Every simulation of the engine shares the programs.
    core::Engine& engine = fixture->engine();
    particles3d::GpuSimulation3D simulations(engine.getGraphics(), engine.getFrameComposer(), engine.getService<graphics3d::Graphics3DPlugin>().getShaders());
    ASSERT_TRUE(fixture->frameUntil([&simulations] { return simulations.isReady(true); }, std::chrono::seconds(60))) << "The programs of the simulation never compiled.";

    static constexpr float kStep = 1.0F / 60.0F;
    const math::DVec3 far{100.0, 0.0, 0.0};
    const auto ember = std::make_shared<Config>(Config{.rate = 0.0F, .maxParticles = 64, .lifetime = {1.0F, 1.0F}, .speed = {0.5F, 0.5F}, .spread = 0.0F, .startSize = {0.3F, 0.3F}, .endSize = {0.3F, 0.3F}, .colors = {math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}}});
    Config config{.rate = 0.0F, .maxParticles = 64, .lifetime = {0.41F, 0.41F}, .speed = {4.0F, 4.0F}, .direction = {1.0F, 0.0F, 0.0F}, .spread = 0.0F, .gravity = {0.0F, -9.81F, 0.0F}, .attractors = {{.position = {100.0F, 1.0F, 0.0F}, .strength = 4.0F, .radius = 20.0F, .space = Config::Attractor::Space::World}}, .collision = {.type = Config::Collision::Type::Floor, .y = -0.5F, .bounce = 0.8F}, .startSize = {0.2F, 0.2F}, .endSize = {0.4F, 0.4F}, .colors = {math::Color::white(), math::Color{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}}, .subEmitters = {{.config = ember, .trigger = Config::SubEmitter::Trigger::Death, .count = {1, 1}}}, .trail = {.length = 8, .lifetime = 0.2F, .widthStart = 0.2F, .widthEnd = 0.1F, .colors = {math::Color::white(), math::Color{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F}}}};

    const auto ball = std::make_shared<procedural3d::DistanceField3D>(procedural3d::DistanceField3D::Options{.width = 21, .height = 21, .depth = 21, .spacing = 0.1F, .origin = {-1.0F, -1.0F, -1.0F}});
    ball->apply({.shape = {.radius = 0.6F}});
    const auto wind = std::make_shared<particles3d::VectorField3D>(particles3d::VectorField3D::Options{.width = 8, .height = 8, .depth = 8, .area = {{-3.0F, -3.0F, -3.0F}, {3.0F, 3.0F, 3.0F}}}, [](math::Vec3 point) { return math::Vec3{3.0F, point.x, 0.0F}; });

    for (const bool inFields : {false, true}) {
        if (inFields) {
            config.attractors.clear();
            config.collision.type = Config::Collision::Type::Field;
        }

        std::array<graphics::Image, 2> images;
        for (const Config::Simulation simulation : {Config::Simulation::Cpu, Config::Simulation::Gpu}) {
            world->setOrigin({});
            config.simulation = simulation;
            const std::shared_ptr<particles3d::ParticleEmitter3D> emitter = plugin.makeEmitter(config, 7);
            if (inFields) {
                emitter->setCollisionField({.field = ball, .position = {100.0F, -0.5F, 0.0F}});
                emitter->setVectorField({.field = wind, .position = {100.0F, 0.0F, 0.0F}, .grip = 2.0F});
            }

            world->addPart(emitter);
            for (int step = 0; step < 36; ++step) {
                if (step == 20) {
                    world->setOrigin(far);
                }

                const math::Vec3 at{98.5F + static_cast<float>(step) * 0.02F, 0.5F, 0.0F};
                emitter->setPosition(step < 20 ? at : far.rebase(at));
                if (step % 4 == 0) {
                    emitter->burst(1);
                }

                emitter->update(kStep);
            }

            images[static_cast<std::size_t>(simulation)] = readScene();
            EXPECT_EQ(emitter->getSimulation(), simulation);
            EXPECT_TRUE(fixture->frameUntil([&emitter] { return emitter->getCount() == 6; })) << "The emitter counted " << emitter->getCount() << " particles.";
            world->removePart(*emitter);
        }

        int different = 0;
        int lit = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const math::Color expected = images[0].getPixel(x, y);
                const math::Color seen = images[1].getPixel(x, y);
                different += std::max({std::fabs(expected.r - seen.r), std::fabs(expected.g - seen.g), std::fabs(expected.b - seen.b)}) > 0.05F ? 1 : 0;
                lit += std::max({expected.r, expected.g, expected.b}) > 0.5F ? 1 : 0;
            }
        }

        EXPECT_GT(lit, 0) << "with fields " << inFields;
        EXPECT_LE(different, lit / 20) << "with fields " << inFields;
    }
}

// A particle on the GPU that flies toward a wall stays in front of it where it hits the depth that the view drew, and goes on behind the wall, out of sight, without it.
TEST_P(GpuRenderer3DTest, StopsParticlesOnTheSurfacesThatTheViewShows) {
    using Collision = particles3d::EmitterConfig3D::Collision;
    core::Engine& engine = fixture->engine();
    particles3d::Particles3DPlugin& plugin = engine.getService<particles3d::Particles3DPlugin>();
    if (const particles3d::Particles3DPlugin::Support support = plugin.getSupport(); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    particles3d::GpuSimulation3D simulations(engine.getGraphics(), engine.getFrameComposer(), engine.getService<graphics3d::Graphics3DPlugin>().getShaders());
    ASSERT_TRUE(fixture->frameUntil([&simulations] { return simulations.isReady(true); }, std::chrono::seconds(60))) << "The programs of the simulation never compiled.";

    const math::Color blue{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F};
    const math::Color red{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    static_cast<void>(addSquare({kSize * 0.5F, kSize * 0.5F}, 28.0F, blue));
    for (const Collision::Type type : {Collision::Type::None, Collision::Type::Depth}) {
        const std::shared_ptr<particles3d::ParticleEmitter3D> emitter = plugin.makeEmitter({.rate = 0.0F, .maxParticles = 8, .simulation = particles3d::EmitterConfig3D::Simulation::Gpu, .lifetime = {10.0F, 10.0F}, .speed = {3.0F, 3.0F}, .direction = {0.0F, 0.0F, -1.0F}, .spread = 0.0F, .collision = {.type = type, .result = Collision::Result::Stick}, .startSize = {0.4F, 0.4F}, .endSize = {0.4F, 0.4F}, .colors = {red}});
        emitter->setPosition(getPlace({44.0F, 22.0F}) + math::Vec3{0.0F, 0.0F, 1.0F});
        world->addPart(emitter);
        static_cast<void>(readScene());
        emitter->burst(1);
        for (int step = 0; step < 40; ++step) {
            emitter->update(1.0F / 60.0F);
            static_cast<void>(readStats());
        }

        expectColor(readScene(), 44, 22, type == Collision::Type::Depth ? red : blue);
        world->removePart(*emitter);
    }
}

// The compute program of a module carries a particle to the side and keeps it young, so the particle shows where the module took it long after its lifetime.
TEST_P(GpuRenderer3DTest, MovesParticlesWithTheComputeProgramsOfModules) {
    using Simulation = particles3d::EmitterConfig3D::Simulation;
    core::Engine& engine = fixture->engine();
    particles3d::Particles3DPlugin& plugin = engine.getService<particles3d::Particles3DPlugin>();
    if (const particles3d::Particles3DPlugin::Support support = plugin.getSupport(); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    test::ParticleDrift3D drift;
    const std::span<const std::uint8_t> package = core::EmbeddedFiles::getParticleDrift3DShader();
    drift.package.assign(package.begin(), package.end());
    const core::LifetimesClient lifetimes = engine.getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    engine.getClient<particles3d::Modules3DClient>().add("test.drift", drift.getClient(), owner);
    const math::Color red{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    const std::shared_ptr<particles3d::ParticleEmitter3D> emitter = plugin.makeEmitter({.rate = 0.0F, .maxParticles = 8, .simulation = Simulation::Gpu, .lifetime = {0.2F, 0.2F}, .speed = {0.0F, 0.0F}, .startSize = {0.5F, 0.5F}, .endSize = {0.5F, 0.5F}, .colors = {red}, .modules = {plugin.findModule("test.drift")}});
    emitter->setPosition(getPlace({22.0F, 32.0F}));
    world->addPart(emitter);
    emitter->burst(1);

    // Updates without time run the module as soon as every program compiled, and the particle then moves by a meter, which is 14 pixels.
    // clang-format off
    const bool born = fixture->frameUntil([&emitter] {
        emitter->update(0.0F);
        return emitter->getCount() == 1;
    }, std::chrono::seconds(60));
    // clang-format on
    ASSERT_TRUE(born) << "The particle was never born.";
    for (int step = 0; step < 40; ++step) {
        emitter->update(1.0F / 60.0F);
        static_cast<void>(readStats());
    }

    const graphics::Image image = readScene();
    expectColor(image, 36, 32, red);
    expectColor(image, 22, 32, math::Color::black());
    world->removePart(*emitter);
    lifetimes.end(owner);
}

// A view whose camera clears only its depth lays its surfaces over the 2D under it, which shows where they do not cover it, and adds to that 2D the light that an additive particle adds, while the same particle of the normal blend covers the 2D with its color.
TEST_P(GpuRenderer3DTest, AddsTheLightOfAnAdditiveParticleToThe2DUnderAViewThatClearsOnlyItsDepth) {
    camera.clear = graphics3d::Camera3D::Clear::Depth;

    for (const auto& [blend, blue] : {std::pair{graphics3d::Material3D::Blend::Additive, 1.0F}, std::pair{graphics3d::Material3D::Blend::Normal, 0.0F}}) {
        const std::shared_ptr<particles3d::ParticleEmitter3D> spark = addSpark(makeGlow(blend));
        // clang-format off
        const graphics::Image image = readScene([](graphics2d::Renderer2D& renderer) {
            renderer.beginScreen({.order = -1});
            renderer.drawRect({-10000.0F, -10000.0F, 20000.0F, 20000.0F}, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
        });
        // clang-format on
        const math::Color seen = image.getPixel(kSize / 2, kSize / 2).getLinear();
        EXPECT_NEAR(seen.r, 0.5F, kLightTolerance) << "with a blue of " << blue;
        EXPECT_NEAR(seen.b, blue, kLightTolerance) << "with a blue of " << blue;
        expectColor(image, 1, 1, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
        world->removePart(*spark);
    }
}

// The post materials of the display and the output of a view whose camera clears only its depth take the light that an additive particle adds to the 2D under the view as they take its colors, so a material that keeps the colors keeps that light, half of the colors of the display halves its linear red and half of the colors of the output halves its encoded red, while the 2D under the view stays as it is.
TEST_P(GpuRenderer3DTest, RunsThePostMaterialsOfTheDisplayAndTheOutputOnTheLightAddedToThe2D) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getPostScanlinesShader());
    const auto display = std::make_shared<graphics3d::PostMaterial3D>(graphics, graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Display});
    const auto output = std::make_shared<graphics3d::PostMaterial3D>(graphics, graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Output});
    const core::Connection displayConnection = renderer.addPostEffect("display", display);
    const core::Connection outputConnection = renderer.addPostEffect("output", output);

    static_cast<void>(addSpark(makeGlow(graphics3d::Material3D::Blend::Additive)));
    camera.clear = graphics3d::Camera3D::Clear::Depth;
    camera.post.toneMapping = "none";

    const float halfEncoded = math::Color::fromLinear({0.5F, 0.0F, 0.0F, 1.0F}).r * 0.5F;
    const float outputRed = math::Color{.r = halfEncoded, .g = 0.0F, .b = 0.0F, .a = 1.0F}.getLinear().r;
    const std::array cases{
        std::tuple{"display", math::Color::white(), 0.5F},
        std::tuple{"output", math::Color::white(), 0.5F},
        std::tuple{"display", math::Color{0.5F, 0.5F, 0.5F, 1.0F}, 0.25F},
        std::tuple{"output", math::Color{0.5F, 0.5F, 0.5F, 1.0F}, outputRed},
    };
    for (const auto& [name, tint, red] : cases) {
        display->set("tint", tint);
        output->set("tint", tint);
        camera.post.effects = {{name}};
        // clang-format off
        const graphics::Image image = readScene([](graphics2d::Renderer2D& renderer2d) {
            renderer2d.beginScreen({.order = -1});
            renderer2d.drawRect({-10000.0F, -10000.0F, 20000.0F, 20000.0F}, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
        });
        // clang-format on
        const math::Color seen = image.getPixel(kSize / 2, kSize / 2).getLinear();
        EXPECT_NEAR(seen.r, red, kLightTolerance) << "with the material of the " << name << " and a tint of " << tint.r;
        EXPECT_NEAR(seen.b, 1.0F, kLightTolerance) << "with the material of the " << name << " and a tint of " << tint.r;
        expectColor(image, 1, 1, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
    }
}

// The bloom of a view whose camera clears only its depth spreads the glow of a bright opaque surface over the 2D around it, where no surface of the view covers that 2D, and leaves the 2D far from it as it is.
TEST_P(GpuRenderer3DTest, SpreadsTheBloomOfABrightSurfaceOverThe2DUnderAViewThatClearsOnlyItsDepth) {
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .emissiveColor = math::Color::white(), .emissiveStrength = 50.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {glow}, .transform = math::Mat4::compose({}, math::Quat::identity(), {0.02F, 0.02F, 1.0F})}));
    camera.clear = graphics3d::Camera3D::Clear::Depth;
    camera.post.effects = {{"bloom"}};
    // clang-format off
    const graphics::Image glowing = readScene([](graphics2d::Renderer2D& renderer) {
        renderer.beginScreen({.order = -1});
        renderer.drawRect({-10000.0F, -10000.0F, 20000.0F, 20000.0F}, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
    });
    // clang-format on

    const int near = kSize / 2 + 6;
    const int far = kSize / 2 + 18;
    EXPECT_GT(readLight(glowing, near, kSize / 2), 0.05F);
    EXPECT_GT(readLight(glowing, near, kSize / 2), readLight(glowing, far, kSize / 2));
    EXPECT_GT(glowing.getPixel(near, kSize / 2).getLinear().b, 0.9F);
    EXPECT_LT(readLight(glowing, 0, 0), 0.05F);
    EXPECT_GT(glowing.getPixel(0, 0).getLinear().b, 0.9F);
    expectColor(glowing, kSize / 2, kSize / 2, math::Color::white());
}

// A surface shader of the app draws with the value of its uniform times its texture, and a texture taken away leaves a white texel in its place.
TEST_P(GpuRenderer3DTest, DrawsASurfaceShaderWithTheValuesOfItsUniformAndTexture) {
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getPushedSurfaceShader());
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    const std::array tint{1.0F, 0.5F, 0.0F, 1.0F};
    material.set("test_tint", tint);
    material.setTexture("test_texture", makeFlat({0.5F, 1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {material}}));

    const math::Color textured = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(textured.r, 0.5F, kLightTolerance);
    EXPECT_NEAR(textured.g, 0.5F, kLightTolerance);
    EXPECT_NEAR(textured.b, 0.0F, kLightTolerance);

    material.setTexture("test_texture", {});
    const math::Color plain = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(plain.r, 1.0F, kLightTolerance);
    EXPECT_NEAR(plain.g, 0.5F, kLightTolerance);
}

// The hooks of a blended surface read the normal and the distance of the opaque surface behind it, a wall that turns 30 degrees around the axis that points up, and those of a transmissive one the light of the view, whose left half is red and whose right half is blue, from the other side of the view.
TEST_P(GpuRenderer3DTest, ReadsTheSceneBehindASurfaceInItsHooks) {
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the hooks of surfaces read.";
    }

    constexpr float kTurn = math::Math::kPi / 6.0F;
    camera.samples = 1;
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    const graphics3d::MeshInstance3D wall = world->add({.mesh = makeWall(true), .materials = {white}, .transform = math::Mat4::compose({0.0F, 0.0F, -2.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), kTurn), {1.0F, 1.0F, 1.0F})});
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit, .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .softDistance = 0.1F};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getSceneSurfaceShader());
    const math::Mat4 before = math::Mat4::compose({0.0F, 0.0F, 1.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const graphics3d::MeshInstance3D pane = world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create(options)}, .transform = before});
    const math::Color read = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(read.r, std::sin(kTurn) * 0.5F + 0.5F, 0.02F);
    EXPECT_NEAR(read.g, std::cos(kTurn) * 0.5F + 0.5F, 0.02F);
    EXPECT_NEAR(read.b, (camera.position.z + 2.0F) * 0.1F, 0.02F);

    world->remove(pane);
    world->remove(wall);
    addSplitWall(0.0F);
    options.model = graphics3d::Material3D::Model::Lit;
    options.alphaMode = graphics3d::Material3D::AlphaMode::Opaque;
    options.softDistance = 0.0F;
    options.transmission = 1.0F;
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create(options)}, .transform = before}));
    const graphics::Image mirrored = readScene();
    expectColor(mirrored, kSize / 4, kSize / 2, {0.0F, 0.0F, 1.0F, 1.0F});
    expectColor(mirrored, kSize * 3 / 4, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
}

// The surface shader reads the attributes of each copy, whose first moves it and whose second paints it, and an instance without a batch reads its own, while the hidden copy between the others draws nothing.
TEST_P(GpuRenderer3DTest, DrawsEachCopyWithItsOwnAttributes) {
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getAttributesSurfaceShader());
    const graphics3d::Material3D material = graphics3d::Material3D::create(options);
    const math::Mat4 square = math::Mat4::compose({}, math::Quat::identity(), {0.05F, 0.05F, 1.0F});
    const math::Vec4 left{-1.0F, 0.0F, 0.0F, 0.0F};
    const math::Vec4 right{1.0F, 0.0F, 0.0F, 0.0F};
    const math::Vec4 red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Vec4 blue{0.0F, 0.0F, 1.0F, 1.0F};
    const graphics3d::MeshInstance3D squares = world->add({.mesh = makeWall(false), .materials = {material}});
    world->setBatch(squares, graphics3d::Copies3D{.transforms = {square, square, square}, .attributes = {left, red, {}, red, right, blue}, .visible = {1, 0, 1}});
    const graphics::Image batched = readScene();
    expectColor(batched, 18, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
    expectColor(batched, 45, kSize / 2, {0.0F, 0.0F, 1.0F, 1.0F});
    expectColor(batched, kSize / 2, kSize / 2, math::Color::black());

    world->clearBatch(squares);
    world->setTransform(squares, square);
    world->setAttributes(squares, std::array{right, red});
    const graphics::Image alone = readScene();
    expectColor(alone, 18, kSize / 2, math::Color::black());
    expectColor(alone, 45, kSize / 2, {1.0F, 0.0F, 0.0F, 1.0F});
}

// The blocks of a surface shader take the parameters of the scene and of the camera of each view, so one change paints every surface, and a camera that reveals the middle of the wall shows the light of its steps there alone.
TEST_P(GpuRenderer3DTest, DrawsASurfaceShaderWithTheParametersOfTheSceneAndOfTheCamera) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getParametersSurfaceShader());
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {graphics3d::Material3D::create(options)}}));
    renderer.setParameters("look", "test_paint", std::array{0.25F, 0.5F, 1.0F});
    const math::Color painted = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(painted.r, 0.25F, kLightTolerance);
    EXPECT_NEAR(painted.g, 0.5F, kLightTolerance);
    EXPECT_NEAR(painted.b, 1.0F, kLightTolerance);

    camera.parameters.set("reveal", "test_reveal", std::array{0.0F, 0.0F, 0.0F, 0.2F});
    camera.parameters.set("reveal", "test_rings", std::array{0.1F, 0.2F, 0.3F, 0.05F});
    camera.parameters.set("reveal", "test_steps", std::array{2.0F});
    const graphics::Image revealed = readScene();
    const math::Color middle = revealed.getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(middle.r, 0.8F, kLightTolerance);
    EXPECT_NEAR(middle.g, 0.5F, kLightTolerance);
    EXPECT_NEAR(middle.b, 0.0F, kLightTolerance);
    EXPECT_NEAR(revealed.getPixel(1, 1).getLinear().b, 1.0F, kLightTolerance);

    camera.parameters.remove("reveal");
    renderer.setParameters("ground", "test_shift", std::array{1000.0F, 0.0F, 0.0F});
    EXPECT_LT(readScene().getPixel(kSize / 2, kSize / 2).getLinear().b, 0.5F) << "The wall moves out of the view.";
}

// Each ready material shows the look that names it on a wall that fills the view: two colors of a pattern, the colors of a map along its values, what a dissolve, a cut and an opening take away, the darker color of a wet surface and the light of a hit.
TEST_P(GpuRenderer3DTest, ShowsTheLookOfEachReadyMaterial) {
    using Preset = graphics3d::MaterialPresets3D::Preset;
    const graphics3d::Shaders3D& shaders = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders();
    constexpr int kMiddle = kSize / 2;
    const graphics3d::Mesh3D wall = makeWall(true);
    graphics3d::MeshInstance3D shown;
    // clang-format off
    const auto show = [&](graphics3d::Material3D material, bool lit = false) {
        if (!lit) {
            material.setOption<&graphics3d::Material3D::Options::model>(graphics3d::Material3D::Model::Unlit);
        }
        world->remove(shown);
        shown = world->add({.mesh = wall, .materials = {material}});
        return readScene();
    };
    const auto countBright = [](const graphics::Image& image) {
        int bright = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                bright += image.getPixel(x, y).g > 0.4F ? 1 : 0;
            }
        }
        return bright;
    };
    // clang-format on
    constexpr int kPixels = kSize * kSize;
    camera.post.toneMapping = "none";

    // The cells of the checker share the wall in two, light and dark, and the other patterns, large enough for the pixels of this small image, show more than one color.
    EXPECT_NEAR(countBright(show(graphics3d::MaterialPresets3D::create(Preset::Checker, shaders))), kPixels / 2, kPixels / 8);
    const std::array<std::pair<Preset, math::Vec3>, 4> patterns{{{Preset::Brick, {2.4F, 0.8F, 2.4F}}, {Preset::Lava, {0.7F, 0.7F, 0.7F}}, {Preset::Marble, {1.0F, 1.0F, 1.0F}}, {Preset::Wood, {0.6F, 0.6F, 0.6F}}}};
    for (const auto& [preset, size] : patterns) {
        graphics3d::Material3D pattern = graphics3d::MaterialPresets3D::create(preset, shaders);
        pattern.set("pattern_size", size);
        const graphics::Image image = show(pattern);
        float darkest = 1.0F;
        float brightest = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                darkest = std::min(darkest, image.getPixel(x, y).r);
                brightest = std::max(brightest, image.getPixel(x, y).r);
            }
        }

        EXPECT_GT(brightest - darkest, 0.1F) << core::EnumNames<Preset>::name(preset);
    }

    // The rainbow runs from blue at the low end of the values to red at the high one, here over the texture coordinates that the view shows.
    graphics3d::Material3D map = graphics3d::MaterialPresets3D::create(Preset::ColorMap, shaders);
    map.set("color_map_source", 1.0F);
    map.set("color_map_range", math::Vec2{0.4F, 0.6F});
    const graphics::Image colors = show(map);
    EXPECT_GT(colors.getPixel(2, kMiddle).b, colors.getPixel(2, kMiddle).r + 0.3F);
    EXPECT_GT(colors.getPixel(kSize - 3, kMiddle).r, colors.getPixel(kSize - 3, kMiddle).b + 0.3F);

    // A dissolve takes nothing at 0, everything at 1 and a part of the wall between them, here with a noise large enough for the pixels of this small image.
    graphics3d::Material3D dissolve = graphics3d::MaterialPresets3D::create(Preset::Dissolve, shaders);
    dissolve.set("dissolve_size", 1.0F);
    dissolve.set("dissolve_amount", 0.0F);
    EXPECT_EQ(countBright(show(dissolve)), kPixels);
    dissolve.set("dissolve_amount", 0.5F);
    const int left = countBright(show(dissolve));
    EXPECT_GT(left, kPixels / 10);
    EXPECT_LT(left, kPixels * 9 / 10);
    dissolve.set("dissolve_amount", 1.0F);
    EXPECT_EQ(countBright(show(dissolve)), 0);

    // The cut keeps what lies under its plane.
    graphics3d::Material3D cut = graphics3d::MaterialPresets3D::create(Preset::Cut, shaders);
    cut.set("cut_plane", math::Color{0.0F, 1.0F, 0.0F, 0.0F});
    const graphics::Image kept = show(cut);
    expectColor(kept, kMiddle, kMiddle - 8, math::Color::black());
    expectColor(kept, kMiddle, kMiddle + 8, math::Color::white());

    // The wall opens around what the camera follows behind it, and nowhere else.
    camera.parameters.set("see_through", "see_through_target", std::array{0.0F, 0.0F, -4.0F, 1.0F});
    const graphics::Image opened = show(graphics3d::MaterialPresets3D::create(Preset::SeeThrough, shaders));
    expectColor(opened, kMiddle, kMiddle, math::Color::black());
    expectColor(opened, 2, 2, math::Color::white());
    camera.parameters.remove("see_through");

    // The ring of a hit lights the shield around its point, at one moment that the frames of the test hold.
    world->setTimeScale(0.0F);
    world->setTime(1.1);
    graphics3d::Material3D shield = graphics3d::MaterialPresets3D::create(Preset::Shield, shaders);
    const float calm = show(shield).getPixel(kMiddle, kMiddle).r;
    graphics3d::ShieldHits3D::add(shield, {}, 1.0F);
    EXPECT_GT(show(shield).getPixel(kMiddle, kMiddle).r, calm + 0.2F);

    // The water darkens the wall that soaks it up.
    static_cast<void>(world->addLight({.intensity = 2.0F, .direction = math::Vec3{0.0F, -1.0F, -1.0F}.getNormalized()}));
    graphics3d::Material3D wet = graphics3d::MaterialPresets3D::create(Preset::Wet, shaders);
    const float soaked = show(wet, true).getPixel(kMiddle, kMiddle).g;
    wet.set("wet_amount", 0.0F);
    EXPECT_LT(soaked, show(wet, true).getPixel(kMiddle, kMiddle).g - 0.1F);
}

// A post material multiplies the image by the parameters of the scene and of its camera.
TEST_P(GpuRenderer3DTest, RunsAPostMaterialWithTheParametersOfTheSceneAndOfTheCamera) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getPostParametersShader());
    const auto material = std::make_shared<graphics3d::PostMaterial3D>(fixture->engine().getGraphics(), graphics3d::PostMaterial3D::Options{.shader = shader, .stage = graphics3d::PostEffect3D::Stage::Output});
    material->set("share", std::array{1.0F});
    const core::Connection connection = renderer.addPostEffect("parameters", material);
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {white}}));
    camera.post.toneMapping = "none";
    camera.post.effects = {{"parameters"}};
    renderer.setParameters("weather", "wash", math::Color{1.0F, 0.5F, 1.0F, 1.0F});
    camera.parameters.set("lens", "lens", math::Color{0.5F, 1.0F, 1.0F, 1.0F});
    expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromHex(0xFF8080FFU));
}

// A raw shader of the app draws its color as it is with the value of its uniform times its texture and moves its vertices by the value of the uniform of its vertex stage, and a texture taken away leaves a white texel in its place.
TEST_P(GpuRenderer3DTest, DrawsARawShaderWithTheValuesOfItsUniformsAndTexture) {
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getRawPatternShader());
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    const std::array tint{1.0F, 0.5F, 0.0F, 1.0F};
    material.set("test_tint", tint);
    material.setTexture("test_texture", makeFlat({0.5F, 1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {material}}));

    const math::Color textured = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(textured.r, 0.5F, kLightTolerance);
    EXPECT_NEAR(textured.g, 0.5F, kLightTolerance);
    EXPECT_NEAR(textured.b, 0.0F, kLightTolerance);

    material.setTexture("test_texture", {});
    const math::Color plain = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(plain.r, 1.0F, kLightTolerance);
    EXPECT_NEAR(plain.g, 0.5F, kLightTolerance);

    // The wall of 20 meters moved 10 meters along x starts in the middle of the view and leaves its left half to the black of the clear color.
    const std::array push{10.0F, 0.0F, 0.0F, 0.0F};
    material.set("test_push", push);
    const graphics::Image moved = readScene();
    EXPECT_NEAR(moved.getPixel(kSize - 2, kSize / 2).getLinear().r, 1.0F, kLightTolerance);
    EXPECT_NEAR(moved.getPixel(1, kSize / 2).getLinear().r, 0.0F, kLightTolerance) << "The vertex stage moves the wall by the uniform.";
}

// A masked surface shader that moves its vertices casts the shadow of the part its texture keeps where its vertex hook moved it, so the floor stays lit under the part it cuts and under the place it moved from.
TEST_P(GpuRenderer3DTest, CastsTheShadowOfAMovedAndCutSurfaceWhereItShows) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());

    // A square of 2 meters facing up whose texture keeps its half of the smaller x and cuts the other half.
    graphics3d::MeshData3D squareData;
    squareData.positions = {{-1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, -1.0F}};
    squareData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    squareData.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    squareData.indices = {0, 1, 2, 0, 2, 3};
    graphics::Image halves(2, 1, math::Color::white());
    halves.setPixel(1, 0, math::Color::transparent());
    graphics3d::Material3D::Options options{.alphaMode = graphics3d::Material3D::AlphaMode::Mask, .doubleSided = true};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getPushedSurfaceShader());
    graphics3d::Material3D cut = graphics3d::Material3D::create(options);
    const std::array tint{0.5F, 0.5F, 0.5F, 1.0F};
    const std::array push{1.0F, 0.0F, 0.0F, 0.0F};
    cut.set("test_tint", tint);
    cut.set("test_push", push);
    cut.setTexture("test_texture", fixture->engine().getGraphics().createTexture(halves, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false}));
    const graphics3d::Mesh3D square = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), squareData);
    static_cast<void>(world->add({.mesh = square, .materials = {cut}, .transform = math::Mat4::compose({-3.5F, 2.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const graphics::Image image = readScene();

    // The sun moves a shadow 2 meters along x from a height of 2 meters, so the kept half from -3.5 to -2.5 shades the floor from -1.5 to -0.5.
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    // clang-format off
    const auto lightAt = [&](float x) {
        const math::Vec3 pixel = camera.project({x, 0.0F, 0.0F}, destination);
        return readLight(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y));
    };
    // clang-format on
    EXPECT_LT(lightAt(-1.0F), 0.01F);
    EXPECT_GT(lightAt(0.0F), 0.1F) << "The half that the texture cuts casts a shadow.";
    EXPECT_GT(lightAt(-2.0F), 0.1F) << "The square casts its shadow from where its vertex hook moved it from.";
}

// A square over a lit floor that a clip plane halves keeps its whole shadow, and casts that of the half it keeps once its material clips its shadows.
TEST_P(GpuRenderer3DTest, CutsTheShadowOfASurfaceByItsClipPlanesWhenItsMaterialAsksForIt) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D squareData;
    squareData.positions = {{-1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, -1.0F}};
    squareData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    squareData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D square = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), squareData);
    addLit(square, math::Mat4::compose({}, math::Quat::identity(), {20.0F, 1.0F, 20.0F}));
    graphics3d::Material3D::Options options{.baseColor = kGray, .roughness = 1.0F, .doubleSided = true, .clipPlanes = {{.normal = {-1.0F, 0.0F, 0.0F}, .distance = 2.0F}}};
    graphics3d::Material3D material = graphics3d::Material3D::create(options);
    static_cast<void>(world->add({.mesh = square, .materials = {material}, .transform = math::Mat4::compose({-2.0F, 2.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});

    // The sun moves a shadow 2 meters along x from a height of 2 meters, so the whole square shades the floor from -1 to 1 and the half it keeps from -1 to 0.
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const bool clipsShadows : {false, true}) {
        options.clipShadows = clipsShadows;
        material.setOptions(options);
        const graphics::Image image = readScene();
        const math::Vec3 kept = camera.project({-0.5F, 0.0F, 0.0F}, destination);
        const math::Vec3 cut = camera.project({0.5F, 0.0F, 0.0F}, destination);
        EXPECT_LT(readLight(image, static_cast<int>(kept.x), static_cast<int>(kept.y)), 0.01F);
        const float light = readLight(image, static_cast<int>(cut.x), static_cast<int>(cut.y));
        if (clipsShadows) {
            EXPECT_GT(light, 0.1F);
        } else {
            EXPECT_LT(light, 0.01F);
        }
    }
}

// An opaque surface whose coverage hook cuts half of it and whose vertex hook moves it shows and casts the shadow of the half it keeps where it moved it, and its light hook takes the place of the standard light, so a sun that reaches its face at 45 degrees gives it the base color times the color of the sun, where the standard model would give it the cosine of that angle.
TEST_P(GpuRenderer3DTest, ShadesAndCutsASurfaceByItsHooks) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    addLit(graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), math::Mat4::identity());

    // A square of 2 meters facing up whose coverage hook keeps its half of the smaller x.
    graphics3d::MeshData3D squareData;
    squareData.positions = {{-1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, -1.0F}};
    squareData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    squareData.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    squareData.indices = {0, 1, 2, 0, 2, 3};
    graphics3d::Material3D::Options options{.doubleSided = true};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getHookedSurfaceShader());
    graphics3d::Material3D hooked = graphics3d::Material3D::create(options);
    const std::array tint{0.1F, 0.1F, 0.1F, 1.0F};
    const std::array push{1.0F, 0.0F, 0.0F, 0.0F};
    hooked.set("test_tint", tint);
    hooked.set("test_push", push);
    const graphics3d::Mesh3D square = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), squareData);
    static_cast<void>(world->add({.mesh = square, .materials = {hooked}, .transform = math::Mat4::compose({-3.5F, 2.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{1.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const graphics::Image image = readScene();

    // The kept half lies from -3.5 to -2.5 once moved, and the sun moves its shadow 2 meters along x, from -1.5 to -0.5.
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    // clang-format off
    const auto lightAt = [&](math::Vec3 point) {
        const math::Vec3 pixel = camera.project(point, destination);
        return readLight(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y));
    };
    // clang-format on
    EXPECT_NEAR(lightAt({-3.0F, 2.0F, 0.0F}), 0.1F * math::Math::kPi, kLightTolerance) << "The light hook gives the base color times the color of the sun.";
    EXPECT_LT(lightAt({-1.0F, 0.0F, 0.0F}), 0.01F);
    EXPECT_GT(lightAt({0.0F, 0.0F, 0.0F}), 0.1F) << "The half that the coverage hook cuts casts a shadow.";
    EXPECT_GT(lightAt({-2.0F, 0.0F, 0.0F}), 0.1F) << "The square casts its shadow from where its vertex hook moved it from.";
}

// A surface shader and a raw shader that march the ray of the view to a sphere inside their mesh write the depth of the sphere, so a wall that cuts the sphere covers the part of the sphere behind it, which the front face of the mesh, in front of the wall, would show otherwise.
TEST_P(GpuRenderer3DTest, WritesTheDepthOfThePointsThatAShaderMarchesTo) {
    for (const auto& [kind, shader] : getMarchedSphereShaders()) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addAt(makeWall(false), 0.9F, math::Color{0.0F, 1.0F, 0.0F, 1.0F});
        static_cast<void>(world->add({.mesh = makeCube(2.0F), .materials = {makeMarchedSphere(shader, math::Color{1.0F, 0.0F, 0.0F, 1.0F}, {}, 1.0F)}}));
        const graphics::Image image = readScene();

        // The sphere reaches 1 meter toward the camera at its middle, in front of the wall, and its point 0.6 meters toward the camera lies behind the wall, where the front face of the cube lies in front of it.
        const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
        const math::Vec3 middle = camera.project({0.0F, 0.0F, 1.0F}, destination);
        const math::Vec3 behind = camera.project({0.8F, 0.0F, 0.6F}, destination);
        const math::Color front = image.getPixel(static_cast<int>(middle.x), static_cast<int>(middle.y)).getLinear();
        const math::Color cut = image.getPixel(static_cast<int>(behind.x), static_cast<int>(behind.y)).getLinear();
        EXPECT_NEAR(front.r, 1.0F, kLightTolerance) << "with the " << kind << " shader";
        EXPECT_NEAR(front.g, 0.0F, kLightTolerance) << "with the " << kind << " shader";
        EXPECT_NEAR(cut.r, 0.0F, kLightTolerance) << "The sphere of the " << kind << " shader shows through the wall at the depth of the face of its mesh.";
        EXPECT_NEAR(cut.g, 1.0F, kLightTolerance) << "with the " << kind << " shader";
    }
}

// A camera that moves sideways sees a sphere that a shader marches to move over the screen as a mesh of the same sphere does, not as fast as the closer face of the mesh around it, so what gathers light over the frames finds the sphere where it was.
TEST_P(GpuRenderer3DTest, MovesTheSphereThatAShaderMarchesToAsAMeshOfIt) {
    camera.debugView = graphics3d::DebugView3D::Velocity;
    // clang-format off
    const auto motionOf = [&](const graphics3d::RenderWorld3D::InstanceOptions& sphere) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add(sphere));
        camera.position.x = -0.4F;
        static_cast<void>(readScene());
        playScene([&](core::Engine& engine) {
            camera.position.x += 0.2F;
            engine.getFrameComposer().beginCapture(target);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            engine.getFrameComposer().endCapture();
        }, 2);
        return readTarget(target).getPixel(kSize / 2, kSize / 2);
    };
    // clang-format on
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const math::Color mesh = motionOf({.mesh = makeSphere(0.5F), .materials = {red}});
    EXPECT_GT(std::max({mesh.r, mesh.g, mesh.b}), 0.2F) << "The mesh does not move over the screen.";
    for (const auto& [kind, shader] : getMarchedSphereShaders()) {
        const math::Color marched = motionOf({.mesh = makeCube(4.0F), .materials = {makeMarchedSphere(shader, math::Color{1.0F, 0.0F, 0.0F, 1.0F}, {}, 0.5F)}});
        EXPECT_NEAR(marched.r, mesh.r, kTolerance) << "with the " << kind << " shader";
        EXPECT_NEAR(marched.g, mesh.g, kTolerance) << "with the " << kind << " shader";
        EXPECT_NEAR(marched.b, mesh.b, kTolerance) << "with the " << kind << " shader";
    }
}

// A surface shader and a raw shader that march the ray of each pass to a sphere inside their mesh cast the shadow of the sphere, whose depth the shadow map takes along the rays of the light, so the floor that the sphere rises through stays lit where the light passes over the sphere, inside the shadow that the faces of the mesh would cast.
TEST_P(GpuRenderer3DTest, CastsTheShadowOfThePointsThatAShaderMarchesTo) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D floor = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData);
    camera.position = {2.0F, 6.0F, 8.0F};
    camera.lookAt({3.0F, 0.0F, 0.0F});
    for (const auto& [kind, shader] : getMarchedSphereShaders()) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addLit(floor, math::Mat4::identity());

        // A sphere of 2 meters whose center lies 0.6 meters under the floor, inside a cube of 4 meters around it, and a low sun along x.
        const math::Vec3 center{0.0F, -0.6F, 0.0F};
        const graphics3d::Material3D sphere = makeMarchedSphere(shader, kGray, center, 2.0F);
        static_cast<void>(world->add({.mesh = makeCube(4.0F), .materials = {sphere}, .transform = math::Mat4::compose(center, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{2.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true}));
        const graphics::Image image = readScene();

        // The light that passes over the sphere reaches the floor from 3.27 meters along x, so the floor at 4 meters takes the light of the floor at 6 meters, which nothing shades. The floor at (-1.8, 0, 1.5) lies inside the cube and outside the sphere, 0.22 meters behind the face of the cube that the light crosses first and 0.58 meters in front of the sphere along the light, so only the depth of the sphere leaves it lit.
        const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
        // clang-format off
        const auto lightAt = [&](math::Vec3 point) {
            const math::Vec3 pixel = camera.project(point, destination);
            EXPECT_TRUE(destination.contains(math::Vec2{pixel.x, pixel.y}));
            return readLight(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y));
        };
        // clang-format on
        const float full = lightAt({6.0F, 0.0F, 0.0F});
        EXPECT_GT(full, 0.05F) << "with the " << kind << " shader";
        EXPECT_LT(lightAt({2.6F, 0.0F, 0.0F}), full * 0.1F) << "with the " << kind << " shader";
        EXPECT_NEAR(lightAt({4.0F, 0.0F, 0.0F}), full, full * 0.1F) << "with the " << kind << " shader";
        EXPECT_NEAR(lightAt({-1.8F, 0.0F, 1.5F}), full, full * 0.1F) << "The sphere of the " << kind << " shader casts the depth of the faces of its mesh.";
    }
}

// A panel that its shader cuts by the direction that the camera sees it from casts the shadow of what an orthographic view shows of it far from its middle, where the rays run as they do in the middle and not toward the place of the camera.
TEST_P(GpuRenderer3DTest, CastsTheShadowOfWhatAnOrthographicViewShowsOfAPanelFarFromItsMiddle) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 14.0F;
    camera.position = {0.0F, 6.0F, 4.0F};
    camera.lookAt({});
    graphics3d::MeshData3D data;
    data.positions = {{-1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 1.0F}, {1.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, -1.0F}};
    data.normals.assign(4, {0.0F, 1.0F, 0.0F});
    data.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Mesh3D panel = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
    addLit(panel, math::Mat4::compose({}, math::Quat::identity(), {20.0F, 1.0F, 20.0F}));

    // The sun comes from the right at 45 degrees, so the panel 2 meters over the floor at 5 meters along x shades the floor at 3 meters.
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit, .doubleSided = true};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getFacingSurfaceShader());
    const math::Vec3 place{5.0F, 2.0F, 0.0F};
    static_cast<void>(world->add({.mesh = panel, .materials = {graphics3d::Material3D::create(options)}, .transform = math::Mat4::compose(place, math::Quat::identity(), {0.8F, 1.0F, 0.8F})}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-1.0F, -1.0F, 0.0F}.getNormalized(), .castsShadows = true}));
    const graphics::Image image = readScene();

    // clang-format off
    const auto lightAt = [&](math::Vec3 point) {
        const math::Vec3 pixel = camera.project(point, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
        return readLight(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y));
    };
    // clang-format on
    const float full = lightAt({-3.0F, 0.0F, 0.0F});
    EXPECT_GT(full, 0.05F);
    EXPECT_LT(lightAt(place), full * 0.1F) << "The view does not show the panel, which is red.";
    EXPECT_LT(lightAt({3.0F, 0.0F, 0.0F}), full * 0.1F) << "The panel casts no shadow.";
}

// A shader that marches to a sphere writes the depth and the normal of its points into the G-buffer, so the ambient occlusion of every method and that of an effect material darken the floor beside the sphere inside its cube as they darken the floor beside a mesh of the same sphere. The sphere is red and the light is read in green, so the floor there shows only when the depth of the sphere, not the faces of its cube, hides it, and the radius of the occlusion reaches past the side of the sphere, whose points the horizons weigh less toward the end of the radius.
TEST_P(GpuRenderer3DTest, DarkensTheFloorBesideTheSphereThatAShaderMarchesTo) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    camera.position = {0.0F, 5.0F, 0.5F};
    camera.lookAt({});
    camera.samples = 1;
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    graphics::Device& graphics = fixture->engine().getGraphics();
    for (const auto method : {graphics3d::AmbientOcclusion3D::Method::Hemisphere, graphics3d::AmbientOcclusion3D::Method::Horizons}) {
        methods.push_back(renderer.addEffect(std::string(core::EnumNames<graphics3d::AmbientOcclusion3D::Method>::name(method)), std::make_shared<graphics3d::AmbientOcclusion3D>(graphics, graphics3d::AmbientOcclusion3D::Options{.radius = 1.0F, .method = method})));
    }

    const auto material = std::make_shared<graphics3d::EffectMaterial3D>(graphics, graphics3d::EffectMaterial3D::Options{.shader = graphics::Shader::parse(core::EmbeddedFiles::getEffectCornersShader()), .passes = {{.features = {}, .scale = 2}}, .denoise = graphics3d::Denoiser3D::Options{}});
    const std::array one{1.0F};
    material->set("radius", one);
    material->set("strength", one);
    methods.push_back(renderer.addEffect("material", material));

    // A sphere of 0.4 meters that rests on the floor, once as a mesh and once marched inside a cube of 1.2 meters, whose faces cover the floor 0.2 meters past the side of the sphere.
    const math::Vec3 center{0.0F, 0.4F, 0.0F};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)};
    const math::Vec3 beside = camera.project({0.55F, 0.0F, 0.0F}, destination);
    // clang-format off
    const auto lightBeside = [&](const graphics3d::RenderWorld3D::InstanceOptions& sphere, std::string_view method) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        addLit(makeWall(true), math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));
        static_cast<void>(world->add(sphere));
        camera.effects.clear();
        if (!method.empty()) {
            camera.effects = {std::string(method)};
        }
        return readLight(readScene({}, kSettleFrames), static_cast<int>(beside.x), static_cast<int>(beside.y));
    };
    // clang-format on
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    const graphics3d::RenderWorld3D::InstanceOptions mesh{.mesh = makeSphere(0.4F), .materials = {red}, .transform = math::Mat4::compose(center, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    for (const auto& [kind, shader] : getMarchedSphereShaders()) {
        const graphics3d::RenderWorld3D::InstanceOptions marched{.mesh = makeCube(1.2F), .materials = {makeMarchedSphere(shader, math::Color{1.0F, 0.0F, 0.0F, 1.0F}, center, 0.4F)}, .transform = mesh.transform};
        const float open = lightBeside(marched, {});
        EXPECT_GT(open, 0.1F) << "The floor beside the sphere of the " << kind << " shader does not show through its cube.";
        for (const std::string_view method : {"hemisphere", "horizons", "material"}) {
            const float occluded = lightBeside(marched, method);
            EXPECT_LT(occluded, open * 0.95F) << "by " << method << " with the " << kind << " shader";
            EXPECT_NEAR(occluded, lightBeside(mesh, method), 0.01F) << "by " << method << " with the " << kind << " shader";
        }
    }
}

// An orthographic view sees the top of a floor that lies higher than its camera, since its rays run side by side, and an open floor keeps all of its light under the ambient occlusion of every method.
TEST_P(GpuRenderer3DTest, KeepsTheLightOfAnOpenFloorAboveAnOrthographicCamera) {
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 8.0F;
    camera.position = {};
    camera.lookAt({0.0F, -1.0F, -1.0F});
    camera.samples = 1;
    addMethods();
    addLit(makeWall(true), math::Mat4::compose({0.0F, 0.5F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = math::Math::kPi}));

    const math::Vec3 seen = camera.project({0.0F, 0.5F, -3.5F}, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    const float open = readLight(readScene(), static_cast<int>(seen.x), static_cast<int>(seen.y));
    ASSERT_GT(open, 0.1F) << "The view does not show the floor.";
    for (const std::string_view method : {"hemisphere", "horizons"}) {
        camera.effects = {std::string(method)};
        EXPECT_GT(readLight(readScene({}, kSettleFrames), static_cast<int>(seen.x), static_cast<int>(seen.y)), open * 0.95F) << "by " << method;
    }
}

// A blade of the foliage surface of the engine leans in the wind of the scene and away from a bender by its height, so its top leaves its place and its root stays.
TEST_P(GpuRenderer3DTest, LeansTheTopOfABladeOfFoliageInTheWindAndAwayFromABender) {
    graphics3d::MeshData3D bladeData;
    bladeData.positions = {{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0F}, {-0.5F, 1.0F, 0.0F}};
    bladeData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::MeshData3D blade = graphics3d::MeshTools3D::tessellate(bladeData, 0.1F);
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit, .doubleSided = true};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("foliage");
    graphics3d::Material3D grass = graphics3d::Material3D::create(options);
    const std::array ones{1.0F, 1.0F, 1.0F, 1.0F};
    grass.set("foliage_color", ones);
    grass.set("foliage_bend", ones);
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), blade), .materials = {grass}}));
    camera.position = {0.0F, 0.5F, 4.0F};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 besideTop = camera.project({-0.65F, 0.75F, 0.0F}, destination);
    const math::Vec3 besideRoot = camera.project({-0.65F, 0.05F, 0.0F}, destination);

    const graphics3d::Wind3D still{.direction = {-1.0F, 0.0F, 0.0F}, .strength = 0.0F, .gustStrength = 0.0F, .flutter = 0.0F};
    graphics3d::Wind3D blowing = still;
    blowing.strength = 0.5F;
    graphics3d::Wind3D pushed = still;
    pushed.benders[3] = {.center = {0.5F, 0.5F, 0.0F}, .radius = 1.0F};
    graphics3d::Wind3D passedAbove = still;
    passedAbove.benders[3] = {.center = {0.5F, 2.5F, 0.0F}, .radius = 1.0F};
    graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    for (const auto& [name, wind, leans] : {std::tuple{"a still air", still, false}, std::tuple{"a wind", blowing, true}, std::tuple{"a bender beside the blade", pushed, true}, std::tuple{"a bender above the blade", passedAbove, false}}) {
        wind.writeTo(renderer);
        const graphics::Image image = readScene();
        EXPECT_EQ(readLight(image, static_cast<int>(besideTop.x), static_cast<int>(besideTop.y)) > 0.5F, leans) << "in " << name;
        EXPECT_LT(readLight(image, static_cast<int>(besideRoot.x), static_cast<int>(besideRoot.y)), 0.01F) << "in " << name;
    }
}

// A beam that the bend surface of the engine lays along a curve in the vertex stage covers the pixels of the beam that the mesh tools bend on the CPU.
TEST_P(GpuRenderer3DTest, BendsAMeshAlongACurveAsTheMeshToolsDo) {
    const math::Spline3D curve({{-1.0F, -0.8F, 0.0F}, {-0.3F, 0.7F, -0.3F}, {0.4F, -0.5F, 0.2F}, {1.0F, 0.6F, 0.0F}});
    const graphics3d::MeshData3D beam = graphics3d::MeshTools3D::tessellate(graphics3d::Primitives3D::box({.size = {0.15F, 0.15F, 1.0F}, .tangents = false}), 0.03F);
    const graphics3d::MeshTools3D::BendOptions bend{.stretch = true};
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("bend");
    graphics3d::Material3D bending = graphics3d::Material3D::create(options);
    bending.set("bend_color", math::Color::white());
    graphics::Device& device = fixture->engine().getGraphics();
    graphics3d::Mesh3D straight = graphics3d::Mesh3D::create(device, beam);
    straight.setBounds(graphics3d::Bend3D::write(bending, beam.box, curve, bend));
    camera.position = {0.0F, 0.0F, 3.0F};

    const graphics3d::MeshInstance3D onGpu = world->add({.mesh = straight, .materials = {bending}});
    const graphics::Image shaderImage = readScene();
    world->remove(onGpu);
    const graphics3d::Material3D plain = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(device, graphics3d::MeshTools3D::bend(beam, curve, bend)), .materials = {plain}}));
    const graphics::Image toolImage = readScene();

    // The two curves differ by less than a pixel, so only pixels on the outline may differ.
    int covered = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            covered += readLight(toolImage, x, y) > 0.5F ? 1 : 0;
        }
    }

    ASSERT_GT(covered, 20);
    EXPECT_LE(countDifferences(shaderImage, toolImage), covered / 5);
}

// The shells of the fur surface of the engine grow a coat out of the skin of its mesh, for the instances that share a draw and for the copies of a batch alike, while one shell shows the skin alone.
TEST_P(GpuRenderer3DTest, GrowsACoatOfFurOutOfEveryCopyOfItsMesh) {
    const graphics3d::Mesh3D ball = makeSphere(0.25F, true);
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit, .alphaMode = graphics3d::Material3D::AlphaMode::Mask};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("fur");
    graphics3d::Material3D coat = graphics3d::Material3D::create(options);

    // Strands far thinner than a pixel show the body of the coat, which fills three quarters of its length.
    graphics3d::Fur3D fur;
    fur.length = 0.3F;
    fur.lengthVariation = 0.0F;
    fur.density = {4000.0F, 4000.0F};
    fur.droop = 0.0F;
    fur.rootShade = 0.0F;
    fur.shadeVariation = 0.0F;
    fur.writeTo(coat);

    const auto place = [](float x, float y) { return math::Mat4::compose({x, y, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}); };
    static_cast<void>(world->add({.mesh = ball, .materials = {coat}, .transform = place(-1.0F, -1.0F)}));
    static_cast<void>(world->add({.mesh = ball, .materials = {coat}, .transform = place(1.0F, -1.0F)}));
    const graphics3d::MeshInstance3D batch = world->add({.mesh = ball, .materials = {coat}});
    const std::array copies{place(-1.0F, 1.0F), place(1.0F, 1.0F)};
    world->setBatch(batch, copies);

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const int shells : {1, 16}) {
        options.shells = shells;
        coat.setOptions(options);
        const graphics::Image image = readScene();
        for (const math::Vec2 center : {math::Vec2{-1.0F, -1.0F}, math::Vec2{1.0F, -1.0F}, math::Vec2{-1.0F, 1.0F}, math::Vec2{1.0F, 1.0F}}) {
            const math::Vec3 skin = camera.project({center.x, center.y, 0.0F}, destination);
            const math::Vec3 above = camera.project({center.x, center.y + 0.4F, 0.0F}, destination);
            EXPECT_GT(readLight(image, static_cast<int>(skin.x), static_cast<int>(skin.y)), 0.5F) << "at " << center.x << ", " << center.y << " with " << shells << " shells";
            EXPECT_EQ(readLight(image, static_cast<int>(above.x), static_cast<int>(above.y)) > 0.5F, shells > 1) << "at " << center.x << ", " << center.y << " with " << shells << " shells";
        }
        EXPECT_LT(readLight(image, kSize / 2, kSize / 2), 0.01F);
    }
}

// Each instance of a crowd shows the frames of its own clip at its own time, moved and lit in the vertex stage as the mesh that the CPU poses at the same moment is.
TEST_P(GpuRenderer3DTest, MovesEveryInstanceOfACrowdAsTheCpuPosesIt) {
    using Sequence = graphics3d::VertexAnimationData3D::Sequence;
    graphics::Device& device = fixture->engine().getGraphics();
    const graphics3d::MeshData3D box = graphics3d::Primitives3D::box({.size = {0.5F, 1.2F, 0.3F}, .tangents = false});
    // clang-format off
    const auto pose = [&box](float angle, float x) {
        const math::Mat4 place = math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3{0.2F, 0.5F, 1.0F}.getNormalized(), angle), {1.0F, 1.0F, 1.0F});
        return graphics3d::VertexAnimationData3D::Frame::fromMesh(graphics3d::MeshTools3D::merge(std::vector{box}, std::vector{place}));
    };
    // clang-format on
    const std::vector<Sequence> clips{{.name = "Lean", .framesPerSecond = 2.0F, .frames = {pose(0.0F, 0.0F), pose(0.5F, 0.1F), pose(0.9F, 0.2F)}}, {.name = "Fall", .framesPerSecond = 4.0F, .loop = false, .frames = {pose(0.0F, 0.0F), pose(-1.2F, -0.2F)}}};
    const auto data = graphics3d::VertexAnimationData3D::fromFrames(box, clips);
    const auto animation = graphics3d::VertexAnimation3D::create(device, data);
    const graphics3d::Material3D plain = graphics3d::Material3D::create({.baseColor = kGray, .roughness = 1.0F});
    const graphics3d::Material3D crowd = animation.makeMaterial(fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("vertexAnimation"), plain);
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {-0.3F, -0.4F, -0.8F}}));
    world->setTimeScale(0.0F);
    world->setTime(100.0);

    // Between two frames, between the last frame and the first, and past the end of a clip that holds it.
    struct Person {
        std::size_t clip = 0;
        float seconds = 0.0F;
        float x = 0.0F;
    };
    constexpr std::array<Person, 3> kPeople{{{.clip = 0, .seconds = 0.35F, .x = -1.1F}, {.clip = 0, .seconds = 1.25F, .x = 0.0F}, {.clip = 1, .seconds = 3.0F, .x = 1.1F}}};
    std::vector<graphics3d::MeshInstance3D> instances;
    for (const Person& person : kPeople) {
        const math::Mat4 place = math::Mat4::compose({person.x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
        instances.push_back(world->add({.mesh = animation.getMesh(), .materials = {crowd}, .transform = place, .customData = animation.getCustomData({.clip = person.clip, .speed = 1.5F, .time = person.seconds, .worldTime = 100.0})}));
    }

    const graphics::Image moved = readScene();
    for (const graphics3d::MeshInstance3D instance : instances) {
        world->remove(instance);
    }

    for (const Person& person : kPeople) {
        graphics3d::MeshData3D posed = data.getMesh();
        for (std::size_t vertex = 0; vertex < posed.getVertexCount(); ++vertex) {
            const graphics3d::VertexAnimationData3D::Vertex sampled = data.sample(person.clip, person.seconds, vertex);
            posed.positions[vertex] = sampled.position;
            posed.normals[vertex] = sampled.normal;
        }

        posed.recomputeBounds();
        static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(device, posed), .materials = {plain}, .transform = math::Mat4::compose({person.x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    const graphics::Image posed = readScene();
    int covered = 0;
    int differences = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            covered += readLight(posed, x, y) > 0.01F ? 1 : 0;
            differences += std::abs(moved.getPixel(x, y).g - posed.getPixel(x, y).g) > 0.03F ? 1 : 0;
        }
    }

    // The places of the vertices differ by less than a pixel, so only pixels on the outline may differ.
    EXPECT_GT(covered, 100);
    EXPECT_LE(differences, covered / 20);
}

// The wind of the scene, which the renderer keeps, leans a strand of fur to its side, so the bright tip of a thick strand that grows out of the middle of a wall leaves the middle.
TEST_P(GpuRenderer3DTest, LeansTheStrandsOfFurInTheWindOfTheScene) {
    graphics3d::MeshData3D skin;
    skin.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    skin.normals.assign(4, {0.0F, 0.0F, 1.0F});
    skin.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    skin.indices = {0, 1, 2, 0, 2, 3};
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .shells = 32};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("fur");
    graphics3d::Material3D coat = graphics3d::Material3D::create(options);

    // One strand as thick as its cell stands in the middle of the wall, black at its root and white at its tip.
    graphics3d::Fur3D fur;
    fur.length = 1.0F;
    fur.lengthVariation = 0.0F;
    fur.density = {1.0F, 1.0F};
    fur.thickness = 1.0F;
    fur.droop = 0.0F;
    fur.rootShade = 1.0F;
    fur.shadeVariation = 0.0F;
    fur.writeTo(coat);
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), skin), .materials = {coat}}));

    camera.position = {0.0F, 0.0F, 4.0F};
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 left = camera.project({-0.25F, 0.0F, 0.0F}, destination);
    const math::Vec3 right = camera.project({0.25F, 0.0F, 0.0F}, destination);
    graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    for (const auto& [strength, leans] : {std::pair{0.0F, false}, std::pair{2.0F, true}}) {
        graphics3d::Wind3D wind{.direction = {-1.0F, 0.0F, 0.0F}, .strength = strength, .gustStrength = 0.0F, .flutter = 0.0F};
        wind.writeTo(renderer);
        const graphics::Image image = readScene();
        const float tilt = readLight(image, static_cast<int>(left.x), static_cast<int>(left.y)) - readLight(image, static_cast<int>(right.x), static_cast<int>(right.y));
        EXPECT_EQ(tilt > 0.15F, leans) << "a tilt of " << tilt << " with a strength of " << strength;
    }
}

// An impostor of the engine turns toward the camera and shows the frame of its atlas taken from the side the camera looks from: the first frame from the positive z axis of the model and the opposite frame from behind it.
TEST_P(GpuRenderer3DTest, ShowsTheFrameOfAnImpostorThatFacesTheCamera) {
    graphics::Image frames(4, 1, math::Color::white());
    frames.setPixel(0, 0, {1.0F, 0.0F, 0.0F, 1.0F});
    frames.setPixel(1, 0, {0.0F, 1.0F, 0.0F, 1.0F});
    frames.setPixel(2, 0, {0.0F, 0.0F, 1.0F, 1.0F});
    frames.setPixel(3, 0, {1.0F, 1.0F, 0.0F, 1.0F});
    graphics3d::Material3D::Options options{.model = graphics3d::Material3D::Model::Unlit};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("impostor");
    graphics3d::Material3D tree = graphics3d::Material3D::create(options);
    const std::array white{1.0F, 1.0F, 1.0F, 1.0F};
    const std::array count{4.0F, 0.0F, 0.0F, 0.0F};
    tree.set("impostor_color", white);
    tree.set("impostor_frames", count);
    tree.setTexture("impostor_atlas", fixture->engine().getGraphics().createTexture(frames, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false}));
    const graphics3d::Mesh3D quad = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Impostor3D::makeQuad());
    static_cast<void>(world->add({.mesh = quad, .materials = {tree}, .transform = math::Mat4::compose({}, math::Quat::identity(), {2.0F, 2.0F, 2.0F})}));

    for (const auto& [z, expected] : {std::pair{4.0F, math::Color{1.0F, 0.0F, 0.0F, 1.0F}}, std::pair{-4.0F, math::Color{0.0F, 0.0F, 1.0F, 1.0F}}}) {
        camera.position = {0.0F, 1.0F, z};
        camera.lookAt({0.0F, 1.0F, 0.0F});
        expectColor(readScene(), kSize / 2, kSize / 2, expected);
    }
}

// The impostor that a model file holds looks like the model from every side: its outline, its colors, its light and the place where it stands behind and before other surfaces, such as a wall that cuts through it.
TEST_P(GpuRenderer3DTest, DrawsTheImpostorOfAModelFileLikeTheModel) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    graphics3d::MeshData3D ball = getSphereData(1.0F);
    for (const math::Vec3 position : ball.positions) {
        ball.colors.push_back(getBallColor(position));
    }

    const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(graphics, ball);
    const graphics3d::Material3D paint = graphics3d::Material3D::create({.metallic = 0.0F, .roughness = 1.0F});
    const graphics3d::Model3D impostor = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createModel(graphics, getBallImpostor());
    expectSameLook({.mesh = mesh, .materials = {paint}}, {.mesh = impostor.getMeshes()[0], .materials = {impostor.getMeshMaterials(0)[0]}});
}

// A model that the app made while it runs, such as a tree that it grew, bakes its impostor on the GPU, which shows as the last level of detail of the model itself and looks like the model from every side.
TEST_P(GpuRenderer3DTest, BakesTheImpostorOfAMeshThatLooksLikeTheMesh) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    graphics3d::MeshData3D ball = getSphereData(1.0F, true);
    for (const math::Vec3 position : ball.positions) {
        ball.colors.push_back(getBallColor(position));
    }

    const graphics3d::Material3D paint = graphics3d::Material3D::create({.metallic = 0.0F, .roughness = 1.0F});
    const graphics3d::Mesh3D plain = graphics3d::Mesh3D::create(graphics, ball);
    const std::uint32_t slot = graphics3d::Impostor3D::addLevel(ball, 0.95F);
    ASSERT_EQ(slot, 1U);

    const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(graphics, ball);
    std::optional<graphics3d::Impostor3D::Baked> baked;
    std::string failure;
    const core::LifetimeSource baking;
    auto& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    // clang-format off
    renderer.bakeImpostor(mesh, {paint}, {.viewSize = 64}, [&baked, &failure](const core::Result<graphics3d::Impostor3D::Baked>& made) {
        if (made.isOk()) {
            baked = made.getValue();
        } else {
            failure = made.getFailure().message;
        }
    }, baking.getLifetime());
    // clang-format on
    ASSERT_TRUE(fixture->frameUntil([&baked, &failure] { return baked.has_value() || !failure.empty(); })) << "The bake never finished.";
    ASSERT_TRUE(baked.has_value()) << failure;

    expectSameLook({.mesh = plain, .materials = {paint}}, {.mesh = mesh, .materials = {paint, baked->material}});
}

// A trail of the trail surface of the engine draws a strip of its width through the points its head dropped, turned toward the camera.
TEST_P(GpuRenderer3DTest, DrawsATrailThroughThePointsItsHeadDropped) {
    const std::shared_ptr<particles3d::Trail3D> trail = fixture->engine().getService<particles3d::Particles3DPlugin>().makeTrail({.lifetime = 10.0F, .widthStart = 0.4F, .widthEnd = 0.4F, .colors = {math::Color::white()}});
    for (int step = 0; step <= 20; ++step) {
        trail->setPosition({-1.5F + static_cast<float>(step) * 0.15F, 0.0F, 0.0F});
        trail->update(0.01F);
    }

    world->addPart(trail);
    const graphics::Image image = readScene();

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const float x : {-1.0F, 0.0F, 1.0F}) {
        const math::Vec3 on = camera.project({x, 0.0F, 0.0F}, destination);
        const math::Vec3 above = camera.project({x, 0.5F, 0.0F}, destination);
        EXPECT_GT(readLight(image, static_cast<int>(on.x), static_cast<int>(on.y)), 0.9F) << "at " << x;
        EXPECT_LT(readLight(image, static_cast<int>(above.x), static_cast<int>(above.y)), 0.01F) << "at " << x;
    }
}

// A trail stretches its texture over its length however unevenly its points lie, tiles it by the meters of its way in one place while its oldest points go, takes its width through the points of its curve and changes its colors at their times.
TEST_P(GpuRenderer3DTest, ShapesATrailByItsTextureItsWidthCurveAndTheTimesOfItsColors) {
    using Trail3D = particles3d::Trail3D;
    struct Sample {
        math::Vec2 at{};
        math::Color color{};
    };
    struct Case {
        std::string_view name;
        Trail3D::Options options;
        std::vector<Sample> samples;
    };

    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    const math::Color white = math::Color::white();
    const math::Color black = math::Color::black();
    graphics::Image halves(2, 1, red);
    halves.setPixel(1, 0, blue);
    graphics::Texture::Options sampling{.filter = graphics::Texture::Filter::Nearest, .mipmaps = false};
    sampling.setWrap(graphics::Texture::Wrap::Repeat);
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(halves, sampling);

    // clang-format off
    const std::array<Case, 4> cases{{
        {"stretched", {.lifetime = 10.0F, .minDistance = 0.01F, .widthStart = 0.4F, .widthEnd = 0.4F, .colors = {white}, .texture = texture}, {{{-1.2F, 0.0F}, red}, {{-0.4F, 0.0F}, red}, {{0.4F, 0.0F}, blue}, {{1.2F, 0.0F}, blue}}},
        {"tiled", {.lifetime = 10.0F, .minDistance = 0.01F, .maxPoints = 10, .widthStart = 0.4F, .widthEnd = 0.4F, .colors = {white}, .texture = texture, .textureMode = Trail3D::TextureMode::Tile, .facing = Trail3D::Facing::Aligned, .alignment = {0.0F, 0.0F, 1.0F}}, {{{-0.75F, 0.0F}, black}, {{0.25F, 0.0F}, blue}, {{0.75F, 0.0F}, red}, {{1.25F, 0.0F}, blue}}},
        {"width curve", {.lifetime = 1.0F, .minDistance = 0.01F, .widthStart = 0.1F, .widthEnd = 1.1F, .widthCurve = math::EasingCurve::points({{0.0F, 0.0F}, {0.5F, 1.0F}, {1.0F, 0.0F}}), .colors = {white}}, {{{-1.4F, 0.35F}, black}, {{-0.8F, 0.35F}, white}, {{1.3F, 0.35F}, black}}},
        {"color times", {.lifetime = 1.0F, .minDistance = 0.01F, .widthStart = 0.4F, .widthEnd = 0.4F, .colors = {red, blue}, .colorTimes = {0.7F, 0.8F}}, {{{-1.4F, 0.0F}, blue}, {{-1.0F, 0.0F}, red}, {{0.5F, 0.0F}, red}}},
    }};
    // clang-format on

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const Case& shown : cases) {
        SCOPED_TRACE(shown.name);
        const std::shared_ptr<Trail3D> trail = fixture->engine().getService<particles3d::Particles3DPlugin>().makeTrail(shown.options);

        // Two thirds of the points lie in the first third of the 3 meters from the left to the right.
        for (int step = 0; step <= 30; ++step) {
            const float x = step <= 20 ? static_cast<float>(step) * 0.05F - 1.5F : static_cast<float>(step - 20) * 0.2F - 0.5F;
            trail->setPosition({x, 0.0F, 0.0F});
            trail->update(1.0F / 32.0F);
        }

        world->addPart(trail);
        const graphics::Image image = readScene();
        world->removePart(*trail);
        for (const Sample& sample : shown.samples) {
            SCOPED_TRACE(sample.at.x);
            const math::Vec3 pixel = camera.project({sample.at.x, sample.at.y, 0.0F}, destination);
            expectColor(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y), sample.color);
        }
    }
}

// A lit trail that adds its light turns toward a camera that looks down at it as its head circles under a sun, and brightens the points its head passed while it leaves the middle of its circle dark.
TEST_P(GpuRenderer3DTest, DrawsALitTrailThatAddsItsLightAlongTheCircleOfItsHead) {
    const std::shared_ptr<particles3d::Trail3D> trail = fixture->engine().getService<particles3d::Particles3DPlugin>().makeTrail({.lifetime = 1.2F, .widthStart = 0.4F, .colors = {{4.0F, 4.0F, 4.0F, 1.0F}, {1.0F, 1.0F, 4.0F, 0.0F}}, .blend = graphics3d::Material3D::Blend::Additive, .lit = true});
    constexpr float kRadius = 1.5F;
    for (int step = 0; step <= 40; ++step) {
        const float angle = static_cast<float>(step) * 0.04F;
        trail->setPosition({std::cos(angle) * kRadius, 0.0F, std::sin(angle) * kRadius});
        trail->update(1.0F / 60.0F);
    }

    world->addPart(trail);
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.4F, -1.0F, -0.5F}.getNormalized()}));
    camera.position = {0.0F, 3.0F, 4.0F};
    camera.lookAt({0.0F, 0.0F, 0.6F});
    const graphics::Image image = readScene();

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const float angle : {0.4F, 0.9F, 1.4F}) {
        const math::Vec3 on = camera.project({std::cos(angle) * kRadius, 0.0F, std::sin(angle) * kRadius}, destination);
        EXPECT_GT(readLight(image, static_cast<int>(on.x), static_cast<int>(on.y)), 0.5F) << "at " << angle;
    }

    const math::Vec3 middle = camera.project({0.0F, 0.0F, 0.0F}, destination);
    EXPECT_LT(readLight(image, static_cast<int>(middle.x), static_cast<int>(middle.y)), 0.01F);
}

// The water surface of the engine covers the whole view with the light of its waves from above and from below its surface, without holes between its waves or pixels that lose their light.
TEST_P(GpuRenderer3DTest, ShowsWaterFromAboveAndBelowItsWavesWithoutHoles) {
    constexpr int kCells = 64;
    constexpr float kSide = 40.0F;
    graphics3d::Material3D sea = addSea(kCells, kSide);
    const std::array color{0.05F, 0.3F, 0.4F, 1.0F};
    const std::array foam{0.9F, 0.95F, 1.0F, 0.6F};
    const std::array waterSurface{0.1F, 0.1F, 2.0F, 0.5F};
    const std::array clear{0.0F, 1.0F, 10.0F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_foam", foam);
    sea.set("water_surface", waterSurface);
    sea.set("water_transmission", clear);
    const math::GerstnerWaves3D waves({{.direction = {1.0F, 0.3F}, .wavelength = 6.0F, .amplitude = 0.3F}, {.direction = {-0.4F, 1.0F}, .wavelength = 3.0F, .amplitude = 0.1F}});
    static_cast<void>(addWater(sea, waves));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.2F, 0.5F, 0.3F, 1.0F}, .intensity = 1.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-0.3F, -1.0F, -0.2F}.getNormalized()}));
    camera.clearColor = {1.0F, 0.0F, 0.0F, 1.0F};

    for (const auto& [eye, side] : {std::pair{math::Vec3{0.0F, 8.0F, 2.0F}, "above"}, std::pair{math::Vec3{0.0F, -3.0F, 1.0F}, "below"}}) {
        camera.position = eye;
        camera.lookAt({});
        const graphics::Image image = readScene();
        int holes = 0;
        float darkest = 1.0F;
        float brightest = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const math::Color pixel = image.getPixel(x, y);
                holes += pixel.r > 0.5F && pixel.g < 0.1F ? 1 : 0;
                darkest = std::min(darkest, pixel.g);
                brightest = std::max(brightest, pixel.g);
            }
        }

        EXPECT_EQ(holes, 0) << "from " << side;
        EXPECT_GT(darkest, 0.01F) << "from " << side;
        EXPECT_GT(brightest - darkest, 0.01F) << "The waves shade the water from " << side << ".";
    }
}

// Still water shows what stands behind it upside down in each of two views from eyes of their own, by a mirrored view and by a search over the screen, and the dark sky alone without them.
TEST_P(GpuRenderer3DTest, MirrorsWhatStandsBehindTheWaterInEveryView) {
    struct Case {
        graphics3d::Water3D::Reflections reflections;
        float transmission;
    };

    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    const graphics3d::Material3D red = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = box, .materials = {red}, .transform = math::Mat4::compose({0.0F, 1.2F, -3.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));

    // Both cameras look at the place under the water where the front of the box shows upside down.
    const math::Vec3 image{0.0F, -1.2F, -2.5F};
    camera.position = {0.0F, 1.0F, 6.0F};
    camera.lookAt(image);
    camera.viewport = {0.0F, 0.0F, 0.5F, 1.0F};
    graphics3d::Camera3D second = camera;
    second.position = {1.5F, 1.4F, 6.0F};
    second.lookAt(image);
    second.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    const auto drawSecond = [&](graphics2d::Renderer2D&) { fixture->engine().getService<haylen::graphics3d::Renderer3D>().render(world, second); };

    const std::array color{0.0F, 0.0F, 0.0F, 1.0F};
    const std::array foam{1.0F, 1.0F, 1.0F, 10.0F};
    const std::array calm{0.0F, 0.0F, 1.0F, 0.0F};
    for (const Case& each : {Case{graphics3d::Water3D::Reflections::Sky, 0.0F}, Case{graphics3d::Water3D::Reflections::Planar, 0.0F}, Case{graphics3d::Water3D::Reflections::Planar, 1.0F}, Case{graphics3d::Water3D::Reflections::Screen, 1.0F}}) {
        graphics3d::Material3D sea = addSea(4, 40.0F, each.transmission);
        sea.set("water_color", color);
        sea.set("water_foam", foam);
        sea.set("water_surface", calm);
        const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
        water->setReflections(each.reflections);
        if (const graphics3d::ViewEffect3D::Support support = water->getSupport(graphics3d::Water3D::Feature::Reflections); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
            EXPECT_FALSE(support.reason.empty());
            GTEST_SKIP() << support.reason;
        }

        const graphics::Image shown = readScene(drawSecond);
        const std::string_view name = core::EnumNames<graphics3d::Water3D::Reflections>::name(each.reflections);
        for (const int column : {kSize / 4, kSize * 3 / 4}) {
            const float light = shown.getPixel(column, kSize / 2).getLinear().r;
            if (each.reflections == graphics3d::Water3D::Reflections::Sky) {
                EXPECT_LT(light, 0.01F) << name << " at " << column;
            } else {
                EXPECT_GT(light, 0.05F) << name << " at " << column;
            }
        }

        // A second view from the same eye that looks elsewhere sees past the mirrored world of the first.
        if (each.reflections == graphics3d::Water3D::Reflections::Planar) {
            const graphics3d::Camera3D kept = second;
            second = camera;
            second.viewport = kept.viewport;
            camera.lookAt({-6.0F, -1.2F, -2.5F});
            EXPECT_GT(readScene(drawSecond).getPixel(kSize * 3 / 4, kSize / 2).getLinear().r, 0.05F) << "from the eye of the first view";
            camera.lookAt(image);
            second = kept;
        }

        world->removePart(*water);
        world->remove(lastSea);
    }
}

// From under still water the sky shows only within about 49 degrees of straight up, and past that the surface mirrors the dark depths of the water. Water that transmits light shows what the view drew over it, its white background here, and other water the light of the sky.
TEST_P(GpuRenderer3DTest, ShowsTheSkyFromBelowTheWaterOnlyThroughItsWindow) {
    for (const float transmission : {0.0F, 1.0F}) {
        graphics3d::Material3D sea = addSea(4, 60.0F, transmission);
        const std::array color{0.0F, 0.02F, 0.02F, 1.0F};
        const std::array foam{1.0F, 1.0F, 1.0F, 10.0F};
        const std::array calm{0.0F, 0.0F, 1.0F, 0.0F};
        sea.set("water_color", color);
        sea.set("water_foam", foam);
        sea.set("water_surface", calm);
        const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
        water->setUnderwater(false);
        const graphics3d::LightInstance3D sky = world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {1.0F, 1.0F, 1.0F, 1.0F}, .groundColor = {1.0F, 1.0F, 1.0F, 1.0F}, .intensity = math::Math::kPi});
        camera.clearColor = math::Color::white();
        camera.position = {0.0F, -3.0F, 0.0F};
        // clang-format off
        const auto readToward = [&](float degrees) {
            const float angle = degrees * math::Math::kPi / 180.0F;
            camera.lookAt({3.0F * std::tan(angle), 0.0F, 0.0F});
            return readLight(readScene(), kSize / 2, kSize / 2);
        };
        // clang-format on
        EXPECT_GT(readToward(30.0F), 0.6F) << "with a transmission of " << transmission;
        EXPECT_LT(readToward(65.0F), 0.1F) << "with a transmission of " << transmission;
        world->removePart(*water);
        world->remove(lastSea);
        world->removeLight(sky);
    }
}

// A lens half under water sees a white wall as it is over the line and in the color of the water under it, and a camera that looks away from the wall sees the light of the sky that the deep water gives off, fainter the deeper it dives. In a cave whose light probes hold no light, neither the water around the lens nor the surface over it shines with the sky outside.
TEST_P(GpuRenderer3DTest, SeesThroughTheWaterFromUnderItsLineAlone) {
    graphics3d::Material3D sea = addSea(4, 80.0F);
    sea.set("water_color", std::array{0.25F, 0.5F, 0.9F, 1.0F});
    sea.set("water_foam", std::array{1.0F, 1.0F, 1.0F, 10.0F});
    sea.set("water_surface", std::array{0.0F, 0.0F, 1.0F, 0.0F});
    sea.set("water_transmission", std::array{0.0F, 1.0F, 2.0F, 0.0F});
    const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
    if (const graphics3d::ViewEffect3D::Support support = water->getSupport(graphics3d::Water3D::Feature::Underwater); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        EXPECT_FALSE(support.reason.empty());
        GTEST_SKIP() << support.reason;
    }

    // The front of the wall stands 2 meters ahead, the distance at which the water keeps the share of its color.
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    static_cast<void>(world->add({.mesh = box, .materials = {white}, .transform = math::Mat4::compose({0.0F, 0.0F, -2.5F}, math::Quat::identity(), {40.0F, 40.0F, 1.0F})}));
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    const graphics::Image half = readScene();
    const math::Color over = half.getPixel(kSize / 2, kSize / 8).getLinear();
    const math::Color under = half.getPixel(kSize / 2, kSize * 7 / 8).getLinear();
    EXPECT_GT(over.r, 0.95F);
    EXPECT_GT(under.r, 0.12F);
    EXPECT_LT(under.r, 0.35F);
    EXPECT_GT(under.b, 0.8F);

    // Three meters down, the light of a sky of 1 comes back as the color of the water, which the way down takes away again.
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {1.0F, 1.0F, 1.0F, 1.0F}, .groundColor = {1.0F, 1.0F, 1.0F, 1.0F}, .intensity = math::Math::kPi}));
    camera.position = {0.0F, -3.0F, 0.0F};
    camera.lookAt({0.0F, -3.0F, 1.0F});
    const math::Color deep = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(deep.g, std::pow(0.5F, 2.5F), 0.04F);
    EXPECT_NEAR(deep.b, std::pow(0.9F, 2.5F), 0.06F);
    if (!bakesEnvironments()) {
        return;
    }

    // Seventy degrees from straight up, the surface mirrors the depths alone.
    const math::Vec3 mirror{0.0F, 0.0F, 3.0F * std::tan(70.0F * math::Math::kPi / 180.0F)};
    water->setUnderwater(false);
    camera.lookAt(mirror);
    EXPECT_GT(readScene().getPixel(kSize / 2, kSize / 2).getLinear().b, 0.5F);

    lighting3d::LightProbes3D::Options dark{.counts = {2, 2, 2}};
    dark.harmonics.resize(8);
    static_cast<void>(world->addLightProbeGrid({.position = {0.0F, -3.0F, 0.0F}, .size = {40.0F, 20.0F, 40.0F}, .probes = lighting3d::LightProbes3D(dark)}));
    EXPECT_LT(readScene().getPixel(kSize / 2, kSize / 2).getLinear().b, 0.02F);
    water->setUnderwater(true);
    camera.lookAt({0.0F, -3.0F, 1.0F});
    EXPECT_LT(readScene().getPixel(kSize / 2, kSize / 2).getLinear().b, 0.02F);
}

// The waves gather the light of a sun into bright lines on the bed and take it from the places between them, so the bed keeps its light as a whole, while what stands over the water takes the light as it is. The world shows the caustics of one water at a time.
TEST_P(GpuRenderer3DTest, GathersTheLightOfASunIntoLinesUnderTheWaterAlone) {
    const std::shared_ptr<graphics3d::Water3D> water = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = addSea(4, 40.0F), .time = 1.0, .caustics = true, .causticsArea = 2.0F, .causticsDepth = 4.0F, .underwater = false});
    world->addPart(water);
    if (const graphics3d::ViewEffect3D::Support support = water->getSupport(graphics3d::Water3D::Feature::Caustics); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        EXPECT_FALSE(support.reason.empty());
        GTEST_SKIP() << support.reason;
    }

    // The caustics keep up to eight times the mean light of a place, so a bed of 0.1 draws its brightest line at 0.8, inside what the image holds.
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    const graphics3d::Material3D gray = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Lambert, .baseColor = math::Color::fromLinear({0.1F, 0.1F, 0.1F, 1.0F})});
    static_cast<void>(world->add({.mesh = box, .materials = {gray}, .transform = math::Mat4::compose({0.0F, -4.5F, 0.0F}, math::Quat::identity(), {40.0F, 1.0F, 40.0F})}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}}));
    camera.position = {0.0F, -0.5F, 0.01F};
    camera.lookAt({0.0F, -4.0F, 0.0F});

    // clang-format off
    const auto measure = [&](const graphics::Image& image) {
        float sum = 0.0F;
        float most = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                const float light = image.getPixel(x, y).getLinear().g;
                sum += light;
                most = std::max(most, light);
            }
        }
        return std::pair{sum / static_cast<float>(kSize * kSize), most};
    };
    // clang-format on
    const graphics::Image lines = readScene();
    const auto [mean, most] = measure(lines);

    // The sampler blends the encoded texels that the light reads, which takes about 5 % of the light of lines as thin as these, and the cut at eight times the mean takes less than 1 % at the mip level of this view, so the mean lies near 0.094.
    EXPECT_NEAR(mean, 0.1F, 0.01F);
    EXPECT_GT(most, 0.3F);

    // The lines wander with the time of the water alone.
    water->setTime(1.5);
    const graphics::Image moved = readScene();
    EXPECT_GT(countChangedPixels(moved, lines), kSize * kSize / 4);
    EXPECT_NEAR(measure(moved).first, 0.1F, 0.01F);

    water->setLevel(-8.0F);
    const auto [plain, highest] = measure(readScene());
    EXPECT_NEAR(plain, 0.1F, 0.0033F);
    EXPECT_NEAR(highest, 0.1F, 0.0033F);

    const std::shared_ptr<graphics3d::Water3D> second = addWater(addSea(4, 40.0F));
    second->setCaustics(true);
    static_cast<void>(readScene());
    EXPECT_EQ(second->getSupport(graphics3d::Water3D::Feature::Caustics).state, graphics3d::ViewEffect3D::Support::State::Unsupported);
}

// The fog under the water takes the light of the sun through the caustics, so lines stand in it as shafts, while the fog as a whole keeps its light.
TEST_P(GpuRenderer3DTest, ShinesThroughTheCausticsIntoTheFogUnderTheWater) {
    if (!gathersFog()) {
        GTEST_SKIP() << kNoFogGrid;
    }

    const std::shared_ptr<graphics3d::Water3D> water = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = addSea(4, 40.0F), .time = 1.0, .caustics = true, .causticsArea = 2.0F, .causticsDepth = 3.0F, .underwater = false});
    world->addPart(water);
    if (const graphics3d::ViewEffect3D::Support support = water->getSupport(graphics3d::Water3D::Feature::Caustics); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        GTEST_SKIP() << support.reason;
    }

    takeFogCells(8);
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    static_cast<void>(world->add({.mesh = box, .materials = {black}, .transform = math::Mat4::compose({0.0F, -4.5F, 0.0F}, math::Quat::identity(), {40.0F, 1.0F, 40.0F})}));
    static_cast<void>(world->addLight({.intensity = 10.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::black(), .density = 0.1F, .scattering = 1.0F, .anisotropy = 0.0F, .volumetric = true, .volumetricDistance = 6.0F}));
    camera.position = {0.0F, -2.0F, 0.01F};
    camera.lookAt({0.0F, -4.0F, 0.0F});

    const graphics::Image lines = readScene();
    water->setCaustics(false);
    const graphics::Image plain = readScene();
    float lit = 0.0F;
    float even = 0.0F;
    float most = 0.0F;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float light = readLight(lines, x, y);
            const float without = readLight(plain, x, y);
            ASSERT_GT(without, 0.05F) << x << ' ' << y;
            lit += light;
            even += without;
            most = std::max(most, light / without);
        }
    }

    EXPECT_NEAR(lit, even, even * 0.25F);
    EXPECT_GT(most, 1.1F);
}

// The water fades out each wave that its grid has too few cells along to follow, and each ripple that a pixel spans a radian or more of in any direction, so they draw the flat water instead of false lines and specks, while the waves and ripples that its cells and pixels follow still shade it.
TEST_P(GpuRenderer3DTest, FadesTheWavesAndRipplesThatItsGridAndPixelsCannotFollow) {
    constexpr int kCells = 20;
    constexpr float kSide = 40.0F;
    graphics3d::Material3D sea = addSea(kCells, kSide);
    const std::array color{0.05F, 0.3F, 0.4F, 1.0F};
    const std::array foam{0.9F, 0.95F, 1.0F, 10.0F};
    const std::array grid{kSide / kCells, 0.0F, 0.0F, 0.0F};
    const std::array calm{0.6F, 0.0F, 1.0F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_foam", foam);
    sea.set("water_grid", grid);
    sea.set("water_surface", calm);
    const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.2F, 0.5F, 0.3F, 1.0F}, .intensity = 1.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-0.3F, -1.0F, -0.2F}.getNormalized()}));
    camera.position = {0.0F, 8.0F, 2.0F};
    camera.lookAt({});
    const graphics::Image flat = readScene();

    // A wave of 3 meters on cells of 2 meters fades out, while a wave of 16 meters moves the water.
    water->setWaves(math::GerstnerWaves3D({{.direction = {1.0F, 0.3F}, .wavelength = 3.0F, .amplitude = 0.3F}}));
    expectSameImage(readScene(), flat);
    water->setWaves(math::GerstnerWaves3D({{.direction = {1.0F, 0.3F}, .wavelength = 16.0F, .amplitude = 0.5F}}));
    EXPECT_GT(countChangedPixels(readScene(), flat), kSize * kSize / 4);

    // Ripples of 2 centimeters under pixels of tens of centimeters fade out, while ripples of 8 meters tilt the water.
    water->setWaves({});
    const std::array fine{0.6F, 0.5F, 0.02F, 0.0F};
    sea.set("water_surface", fine);
    expectSameImage(readScene(), flat);
    const std::array broad{0.6F, 0.5F, 8.0F, 0.0F};
    sea.set("water_surface", broad);
    EXPECT_GT(countChangedPixels(readScene(), flat), kSize * kSize / 4);

    // A low eye that looks along the crests of a ripple sees each of its pixels span far more water away from it than across, and the ripple fades with the others instead of running to the horizon as straight lines.
    camera.position = {0.0F, 2.0F, 18.0F};
    camera.lookAt({0.0F, 0.0F, 3.0F});
    camera.fieldOfView = 0.0785F;
    sea.set("water_surface", calm);
    const graphics::Image still = readScene();
    const std::array narrow{0.6F, 0.5F, 0.12F, 0.0F};
    sea.set("water_surface", narrow);
    expectSameImage(readScene(), still);
}

// White water under a white sky over a black ground sends the same light back from every pixel, whatever its ripples and waves, so water that leans away from a low eye neither turns gray nor shows the ground of the sky.
TEST_P(GpuRenderer3DTest, ShowsNoDarkPatchesOnTheWaterThatLeansAwayFromTheEye) {
    const lighting3d::Environment3D::Gradient sky{.zenithColor = math::Color::white(), .horizonColor = math::Color::white(), .groundColor = math::Color::black()};
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Gradient, .gradient = sky, .ambient = lighting3d::Environment3D::Ambient::Color, .resolution = 128}));

    graphics3d::Material3D sea = addSea(80, 40.0F);
    const std::array color{1.0F, 1.0F, 1.0F, 1.0F};
    const std::array foam{1.0F, 1.0F, 1.0F, 10.0F};
    const std::array ripples{0.04F, 0.16F, 2.4F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_foam", foam);
    sea.set("water_surface", ripples);
    static_cast<void>(addWater(sea, math::GerstnerWaves3D({{.direction = {0.0F, 1.0F}, .wavelength = 6.0F, .amplitude = 0.1F, .steepness = 0.0F}})));
    camera.position = {0.0F, 1.5F, 15.0F};
    camera.lookAt({0.0F, 0.0F, 7.0F});

    // The narrow view keeps the ripples wide on the screen, since a pixel that spans many normals mirrors a wide part of the sky, which also takes the ground near the horizon.
    camera.fieldOfView = 0.1F;

    const graphics::Image image = readScene();
    float darkest = 1.0F;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            darkest = std::min(darkest, readLight(image, x, y));
        }
    }

    EXPECT_GT(darkest, 0.95F);
}

// The short waves of a wind that the GPU sums stand as high as the spectrum says, move with the time and come back as they were with it, and the water without them keeps its long waves, so a wrong sum or a lost band shows at once.
TEST_P(GpuRenderer3DTest, RaisesTheShortWavesOfAWindAsHighAsItsSpectrumSays) {
    const graphics3d::Material3D sea = addSea(8, 40.0F);
    const math::WaveSpectrum3D spectrum({.direction = {1.0F, 0.5F}, .windSpeed = 9.0F});
    const std::shared_ptr<graphics3d::Water3D> water = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = sea, .spectrum = spectrum, .time = 3.0});
    world->addPart(water);
    if (const graphics3d::ViewEffect3D::Support support = water->getSupport(graphics3d::Water3D::Feature::Detail); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        EXPECT_FALSE(support.reason.empty());
        EXPECT_EQ(water->getDetailHeight(), 0.0F);
        GTEST_SKIP() << support.reason;
    }

    // clang-format off
    const auto readHeights = [&] {
        std::vector<float> heights;
        const int first = static_cast<int>(sea.get("water_layers").front());
        for (int square = 0; square < 3; ++square) {
            bool done = false;
            const core::LifetimeSource reading;
            fixture->engine().getGraphics().readTextureLight(sea.getTexture("water_displacement"), {.layer = first + square}, [&](core::Result<graphics::Device::TargetLight> read) {
                EXPECT_TRUE(read.isOk()) << read.getFailure().message;
                for (std::size_t texel = 1; read.isOk() && texel < read.getValue().values.size(); texel += 4) {
                    heights.push_back(read.getValue().values[texel]);
                }

                done = true;
            }, reading.getLifetime());
            EXPECT_TRUE(fixture->frameUntil([&done] { return done; }));
        }

        return heights;
    };
    // clang-format on
    static_cast<void>(drawScene({}, std::nullopt));
    waitForView();
    ASSERT_TRUE(sea.getTexture("water_displacement").isValid());
    const std::vector<float> heights = readHeights();
    ASSERT_FALSE(heights.empty());

    // The squares hold as many texels each, so the energy of the waves of all three is three times the mean of the squares of their heights.
    double energy = 0.0;
    for (const float height : heights) {
        energy += static_cast<double>(height) * static_cast<double>(height);
    }

    const float raised = 4.0F * static_cast<float>(std::sqrt(3.0 * energy / static_cast<double>(heights.size())));
    EXPECT_NEAR(raised, spectrum.getDetailHeight(), spectrum.getDetailHeight() * 0.15F);

    water->setTime(4.0);
    fixture->frames(1);
    EXPECT_NE(readHeights(), heights);
    water->setTime(3.0);
    fixture->frames(1);
    EXPECT_EQ(readHeights(), heights);
}

// A splash runs away as a ring that stays in its place while the square of the wake follows the camera, and a current carries its foam along, so a wake never slides with the camera or runs against the water.
TEST_P(GpuRenderer3DTest, LeavesWakesInTheirPlaceAndCarriesThemWithTheCurrent) {
    constexpr int kSide = 128;
    constexpr int kSteps = 30;
    constexpr float kTexel = 0.1F;
    struct Wake {
        std::vector<float> values{};
        int column = 0;
        int row = 0;

        // The height, the speed and the foam at a place counted in texels from the zero of the world.
        [[nodiscard]] const float* at(int across, int along) const {
            return values.data() + static_cast<std::ptrdiff_t>(((along - row) * kSide + across - column) * 4);
        }
    };

    static_cast<void>(drawScene({}, std::nullopt));

    // Something falls into calm water in the second frame, and the square moves a texel in both directions in every second step when it follows.
    // clang-format off
    const auto run = [&](bool follows, math::Vec2 velocity, bool waits) {
        const graphics3d::Material3D sea = addSea(8, 40.0F);
        const std::shared_ptr<graphics3d::Water3D> water = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = sea, .time = 0.0, .flow = {.velocity = velocity}, .wakeSize = kSide, .wakeArea = kTexel * static_cast<float>(kSide), .wakeCenter = math::Vec3{}});
        world->addPart(water);
        fixture->frames(1);
        water->setPushers({{.center = {}, .radius = 0.5F, .depth = 0.2F}});

        double time = 0.0;
        const auto advance = [&] {
            time += 0.01667;
            water->setTime(time);
            fixture->frames(1);
        };
        if (waits) {
            EXPECT_TRUE(fixture->frameUntil([&] {
                advance();
                return sea.getTexture("water_wake_map").isValid() && !fixture->engine().getFrameComposer().isFollowingSimulations();
            })) << "The wake never ran.";
        }

        for (int step = 0; step < kSteps; ++step) {
            const float moved = follows ? (static_cast<float>(step / 2) + 0.5F) * kTexel : 0.5F * kTexel;
            water->setWakeCenter(math::Vec3{moved, 0.0F, moved});
            advance();
        }

        const std::vector<float> place = sea.get("water_wake");
        Wake wake{.column = static_cast<int>(std::lround(-place[1] * static_cast<float>(kSide))), .row = static_cast<int>(std::lround(-place[2] * static_cast<float>(kSide)))};
        bool done = false;
        const core::LifetimeSource reading;
        fixture->engine().getGraphics().readTextureLight(sea.getTexture("water_wake_map"), {}, [&](core::Result<graphics::Device::TargetLight> read) {
            EXPECT_TRUE(read.isOk()) << read.getFailure().message;
            wake.values = read.isOk() ? std::move(read).getValue().values : std::vector<float>{};
            done = true;
        }, reading.getLifetime());
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; }));
        world->removePart(*water);
        return wake;
    };
    // clang-format on

    const std::shared_ptr<graphics3d::Water3D> asked = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().createWater({.material = addSea(1, 1.0F)});
    if (const graphics3d::ViewEffect3D::Support support = asked->getSupport(graphics3d::Water3D::Feature::Wake); support.state != graphics3d::ViewEffect3D::Support::State::Supported) {
        EXPECT_FALSE(support.reason.empty());
        GTEST_SKIP() << support.reason;
    }

    // The programs of the wake compile in the background, so a first wake waits until its simulation runs, which takes longer than its map to exist, and those that follow run every step.
    static_cast<void>(run(false, {}, true));
    const Wake still = run(false, {}, false);
    const Wake moving = run(true, {}, false);
    const Wake carried = run(false, {1.2F, 0.0F}, false);
    ASSERT_EQ(still.values.size(), static_cast<std::size_t>(kSide * kSide * 4));
    ASSERT_EQ(moving.values.size(), still.values.size());
    ASSERT_EQ(carried.values.size(), still.values.size());
    ASSERT_EQ(moving.column - still.column, kSteps / 2 - 1);
    ASSERT_EQ(moving.row - still.row, kSteps / 2 - 1);

    float highest = 0.0F;
    float apart = 0.0F;
    float foam = 0.0F;
    float across = 0.0F;
    for (int row = -30; row < 30; ++row) {
        for (int column = -30; column < 30; ++column) {
            if (row * row + column * column > 14 * 14) {
                highest = std::max(highest, std::abs(still.at(column, row)[0]));
            }

            apart = std::max(apart, std::abs(still.at(column, row)[0] - moving.at(column, row)[0]));
            foam += carried.at(column, row)[2];
            across += carried.at(column, row)[2] * (static_cast<float>(column) + 0.5F);
        }
    }

    // The ring is centimeters high past what fell, and the foam travelled for 29 steps of 2 centimeters.
    EXPECT_GT(highest, 0.02F);
    EXPECT_LT(apart, 1e-3F);
    ASSERT_GT(foam, 0.0F);
    EXPECT_NEAR(across / foam * kTexel, 0.58F, 0.05F);
}

// The water foams only on the crests whose lift passes where its foam starts, which its noise breaks into patches, so a swell whose crests stay under it draws the same whatever the color of its foam.
TEST_P(GpuRenderer3DTest, FoamsOnlyTheCrestsThatPassWhereItsFoamStarts) {
    constexpr int kCells = 40;
    constexpr float kSide = 40.0F;
    graphics3d::Material3D sea = addSea(kCells, kSide);
    const std::array color{0.05F, 0.3F, 0.4F, 1.0F};
    const std::array grid{kSide / kCells, 0.0F, 0.0F, 0.0F};
    const std::array ripples{0.1F, 0.5F, 4.0F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_grid", grid);
    sea.set("water_surface", ripples);
    static_cast<void>(addWater(sea, math::GerstnerWaves3D({{.direction = {1.0F, 0.3F}, .wavelength = 16.0F, .amplitude = 0.5F, .steepness = 0.3F}})));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.2F, 0.5F, 0.3F, 1.0F}, .intensity = 1.0F}));
    camera.position = {0.0F, 12.0F, 3.0F};
    camera.lookAt({});

    // The crests of the swell lift its normal by at most its steepness of 0.3, under the 0.35 where the foam starts, so it draws as water that never foams.
    const std::array never{1.0F, 1.0F, 1.0F, 10.0F};
    sea.set("water_foam", never);
    const graphics::Image unfoamed = readScene();
    const std::array above{1.0F, 1.0F, 1.0F, 0.35F};
    sea.set("water_foam", above);
    expectSameImage(readScene(), unfoamed);

    // Where the foam starts at 0.2, the crests foam.
    const std::array lower{1.0F, 1.0F, 1.0F, 0.2F};
    sea.set("water_foam", lower);
    EXPECT_GT(countChangedPixels(readScene(), unfoamed), kSize * kSize / 20);
}

// A crest far sharper than where the foam starts foams whole, as a whitecap, while a mild one shows foam only in patches of its noise, so the foam never keeps a fixed pattern of holes whatever the crest.
TEST_P(GpuRenderer3DTest, FoamsTheSharpestCrestsWholeAndTheMildOnesInPatches) {
    constexpr int kCells = 16;
    constexpr float kSide = 40.0F;
    graphics3d::Material3D sea = addSea(kCells, kSide);
    const std::array color{0.05F, 0.3F, 0.4F, 1.0F};
    const std::array ripples{0.1F, 0.5F, 4.0F, 0.0F};
    const std::array never{1.0F, 1.0F, 1.0F, 10.0F};
    sea.set("water_color", color);
    sea.set("water_surface", ripples);
    sea.set("water_foam", never);
    static_cast<void>(addWater(sea));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.2F, 0.5F, 0.3F, 1.0F}, .intensity = 1.0F}));
    camera.position = {0.0F, 12.0F, 3.0F};
    camera.lookAt({});
    const graphics::Image unfoamed = readScene();

    // A flat sea has a sharpness of 0 everywhere, so a start far under 0 makes every point a sharp crest and a start a little under 0 a mild one, past the thin film that the foam starts as.
    const std::array starts{-10.0F, -0.12F};
    std::array<int, 2> foamPixels{};
    for (std::size_t index = 0; index < starts.size(); ++index) {
        const std::array foam{1.0F, 1.0F, 1.0F, starts[index]};
        sea.set("water_foam", foam);
        const graphics::Image foamed = readScene();
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                foamPixels[index] += foamed.getPixel(x, y).g - unfoamed.getPixel(x, y).g > 0.1F ? 1 : 0;
            }
        }
    }

    EXPECT_GT(foamPixels[0], kSize * kSize * 9 / 10);
    EXPECT_GT(foamPixels[1], kSize * kSize / 50);
    EXPECT_LT(foamPixels[1], kSize * kSize * 9 / 10);
}

// Water whose time stands still shows the same ripples, foam and current while the time of its world goes on, as a game that pauses its water alone shows them, and moves them once its own time goes on.
TEST_P(GpuRenderer3DTest, MovesTheRipplesTheFoamAndTheCurrentByTheTimeOfTheWater) {
    graphics3d::Material3D sea = addSea(16, 40.0F);
    const std::array ripples{0.1F, 0.5F, 4.0F, 2.0F};
    const std::array foam{1.0F, 1.0F, 1.0F, -0.12F};
    sea.set("water_surface", ripples);
    sea.set("water_foam", foam);
    const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
    water->setFlow({.velocity = {1.0F, 0.0F}});
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.2F, 0.5F, 0.3F, 1.0F}, .intensity = 1.0F}));
    camera.position = {0.0F, 12.0F, 3.0F};
    camera.lookAt({});

    world->setTime(10.0);
    const graphics::Image before = readScene();
    world->setTime(10.7);
    expectSameImage(readScene(), before);

    water->setTime(1.7);
    EXPECT_GT(countChangedPixels(readScene(), before), kSize * kSize / 20);
}

// The threads of the foam are finer than the pixels of a far view, which then shows their mean, so the same stretch of sea holds as much foam from far as from close up and never loses it as the camera moves away.
TEST_P(GpuRenderer3DTest, KeepsTheFoamOfTheSeaAsTheCameraMovesAway) {
    constexpr float kFar = 12.0F;
    constexpr float kNear = 3.0F;
    graphics3d::Material3D sea = addSea(16, 80.0F);
    const std::array color{0.05F, 0.3F, 0.4F, 1.0F};
    const std::array still{0.1F, 0.0F, 2.0F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_surface", still);
    static_cast<void>(addWater(sea));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 1.0F, 1.0F}, .groundColor = {0.2F, 0.5F, 0.3F, 1.0F}, .intensity = 1.0F}));

    // The mean light that the foam of a mild crest adds to the water that a camera sees around a point from a height.
    // clang-format off
    const auto readFoam = [&](math::Vec3 point, float height) {
        camera.position = point + math::Vec3{0.0F, height, height * 0.25F};
        camera.lookAt(point);
        const std::array never{1.0F, 1.0F, 1.0F, 10.0F};
        sea.set("water_foam", never);
        const graphics::Image unfoamed = readScene();
        const std::array mild{1.0F, 1.0F, 1.0F, -0.12F};
        sea.set("water_foam", mild);
        const graphics::Image foamed = readScene();

        float light = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                light += readLight(foamed, x, y) - readLight(unfoamed, x, y);
            }
        }

        return light / static_cast<float>(kSize * kSize);
    };
    // clang-format on

    // The sixteen close views stand side by side over the stretch of sea that the far one shows.
    constexpr int kViews = 4;
    constexpr float kStep = 3.6F;
    float near = 0.0F;
    for (int row = 0; row < kViews; ++row) {
        for (int column = 0; column < kViews; ++column) {
            near += readFoam({(static_cast<float>(column) - 1.5F) * kStep, 0.0F, (static_cast<float>(row) - 1.5F) * kStep}, kNear);
        }
    }

    // One level of the 8 bits of the image is 0.0015 at the light of this water, so foam that adds less than that level over the tolerance would pass or fail by rounding alone.
    near /= static_cast<float>(kViews * kViews);
    constexpr float kRelativeTolerance = 0.2F;
    constexpr float kLevel = 0.0015F;
    ASSERT_GT(near, kLevel / kRelativeTolerance);
    EXPECT_NEAR(readFoam({}, kFar) / near, 1.0F, kRelativeTolerance);
}

// The water never shows inside a box that keeps it out, such as the dry hold of a boat, so the floor under the box shows through the water around it, and soft water fades by the depth of the water over what lies under it, so a shallow bed shows through it while the deep water keeps its color.
TEST_P(GpuRenderer3DTest, CutsTheWaterAwayInsideItsExclusionsAndFadesItOverTheShallows) {
    graphics3d::MeshData3D shallowData;
    shallowData.positions = {{-10.0F, -10.0F, -0.2F}, {0.0F, -10.0F, -0.2F}, {0.0F, 10.0F, -0.2F}, {-10.0F, 10.0F, -0.2F}};
    shallowData.indices = {0, 1, 2, 0, 2, 3};
    graphics3d::MeshData3D deepData;
    deepData.positions = {{0.0F, -20.0F, -5.0F}, {20.0F, -20.0F, -5.0F}, {20.0F, 20.0F, -5.0F}, {0.0F, 20.0F, -5.0F}};
    deepData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Material3D bed = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {1.0F, 0.0F, 0.0F, 1.0F}});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), shallowData), .materials = {bed}}));
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), deepData), .materials = {bed}}));

    graphics3d::Material3D::Options options{.alphaMode = graphics3d::Material3D::AlphaMode::Blend};
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("water");
    graphics3d::Material3D sea = graphics3d::Material3D::create(options);
    const std::array color{0.0F, 0.3F, 0.4F, 1.0F};
    const std::array foam{1.0F, 1.0F, 1.0F, 10.0F};
    const std::array waterSurface{0.5F, 0.0F, 1.0F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_foam", foam);
    sea.set("water_surface", waterSurface);
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {sea}, .castsShadows = false}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {1.0F, 1.0F, 1.0F, 1.0F}, .groundColor = {1.0F, 1.0F, 1.0F, 1.0F}, .intensity = 1.0F}));

    // Without a box or a soft edge, the water covers the whole bed with its own color, which the light of the sky that it reflects tints a little red.
    const int middle = kSize / 2;
    const int shallow = kSize / 4;
    const int deep = kSize * 3 / 4;
    const graphics::Image covered = readScene();
    const float waterRed = covered.getPixel(deep, middle).r;
    EXPECT_LT(waterRed, 0.5F);
    EXPECT_GT(covered.getPixel(deep, middle).b, 0.05F);
    EXPECT_NEAR(covered.getPixel(middle, middle).r, waterRed, 0.05F);
    EXPECT_NEAR(covered.getPixel(shallow, middle).r, waterRed, 0.05F);

    // A box around the middle of the surface cuts the water away there and leaves it everywhere else.
    const std::shared_ptr<graphics3d::Water3D> water = addWater(sea);
    water->setExclusions({{.center = {0.25F, 0.0F, 0.0F}, .rotation = math::Quat::identity(), .halfExtents = {0.5F, 0.5F, 0.5F}}});
    const graphics::Image cut = readScene();
    EXPECT_GT(cut.getPixel(middle + 1, middle).r, 0.95F);
    EXPECT_NEAR(cut.getPixel(shallow, middle).r, waterRed, 0.05F);
    EXPECT_NEAR(cut.getPixel(deep, kSize / 8).r, waterRed, 0.05F);

    // Soft water a meter deep in its fade shows most of the bed 20 centimeters under it and none of the bed 5 meters under it.
    water->setExclusions({});
    options.softDistance = 1.0F;
    sea.setOptions(options);
    const graphics::Image soft = readScene();
    EXPECT_GT(soft.getPixel(shallow, middle).r, 0.6F);
    EXPECT_NEAR(soft.getPixel(deep, middle).r, waterRed, 0.05F);
}

// A surface shader that gives a share of transmission keeps the light it scatters in full when its material draws it outside the transmissive pass, since no other pass draws the light behind it.
TEST_P(GpuRenderer3DTest, KeepsTheScatteredLightOfASurfaceOutsideTheTransmissivePass) {
    graphics3d::MeshData3D squareData;
    squareData.positions = {{-2.0F, 0.0F, -2.0F}, {2.0F, 0.0F, -2.0F}, {-2.0F, 0.0F, 2.0F}, {2.0F, 0.0F, 2.0F}};
    squareData.normals = {{0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
    squareData.indices = {0, 2, 1, 1, 2, 3};
    graphics3d::Material3D::Options options;
    options.shader = fixture->engine().getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface("water");
    graphics3d::Material3D sea = graphics3d::Material3D::create(options);
    const std::array color{0.3F, 0.5F, 0.6F, 1.0F};
    const std::array foam{1.0F, 1.0F, 1.0F, 10.0F};
    const std::array waterSurface{0.5F, 0.0F, 1.0F, 0.0F};
    sea.set("water_color", color);
    sea.set("water_foam", foam);
    sea.set("water_surface", waterSurface);
    static_cast<void>(addWater(sea));
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), squareData), .materials = {sea}}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{0.0F, -1.0F, 0.0F}}));
    camera.position = {0.0F, 3.0F, 0.01F};
    camera.lookAt({});

    const std::array opaque{0.0F, 1.0F, 1.0F, 0.0F};
    sea.set("water_transmission", opaque);
    const float scattered = readLight(readScene(), kSize / 2, kSize / 2);
    const std::array clear{0.85F, 1.0F, 1.0F, 0.0F};
    sea.set("water_transmission", clear);
    const float kept = readLight(readScene(), kSize / 2, kSize / 2);

    EXPECT_GT(scattered, 0.2F);
    EXPECT_NEAR(kept, scattered, 0.01F);
}

// A view into a render target that keeps its depth writes the depth of its surfaces there, with one sample or with several resolved into its depth texture, which a 2D material of an app reads as gray: the clear depth where nothing lies and the depth of the triangle, a sixth or five sixths of the way between the near and far planes as the device keeps depth, in the middle, while the color of the target shows the triangle.
TEST_P(GpuRenderer3DTest, WritesTheDepthOfItsViewIntoARenderTargetThatKeepsIt) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const Device::Capabilities& able = graphics.getGpu().getCapabilities();
    const Device::PixelFormat depthFormat = renderer.getDepthFormat();
    if (!able.getFormat(depthFormat).sample) {
        GTEST_SKIP() << "This device samples no depth image of the format of the views, so no material reads the depth of a target.";
    }

    triangle = makeTriangle();
    addAt(triangle, 0.0F, math::Color::fromHex(0xFFFF0000U));
    camera.nearPlane = 1.0F;
    camera.farPlane = 10.0F;
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getTargetDepthShader());
    const bool reversed = renderer.getDepthConvention().reversedDepth;
    const float cleared = reversed ? 0.0F : 1.0F;
    const float drawn = reversed ? 1.0F / 6.0F : 5.0F / 6.0F;
    for (const int samples : {1, 4}) {
        const bool resolves = able.hasDepthResolve(Device::DepthResolve::SampleZero) && (able.getFormat(depthFormat).sampleCounts & static_cast<unsigned>(samples)) != 0;
        if (samples > 1 && !resolves) {
            continue;
        }

        const graphics::RenderTarget scene = graphics.createRenderTarget(kSize, kSize, {}, {.depthFormat = depthFormat, .sampleCount = samples, .depthTexture = true});
        graphics2d::Material2D depthView(shader);
        depthView.setTexture("scene_depth", scene.getDepthTexture());
        const math::Rect2D visible = fixture->engine().getService<graphics::Viewport>().getVisibleRect();
        // clang-format off
        playScene([this, &scene, &depthView, visible](core::Engine& engine) {
            engine.getFrameComposer().beginCapture(scene);
            engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
            engine.getFrameComposer().endCapture();
            engine.getFrameComposer().beginCapture(target);
            graphics2d::Renderer2D& flat = engine.getService<haylen::graphics2d::Renderer2D>();
            flat.beginScreen();
            flat.draw({.texture = scene.getTexture(), .position = visible.getCenter(), .size = {visible.width, visible.height}, .order = {.material = depthView}});
            engine.getFrameComposer().endCapture();
        }, 2);
        // clang-format on

        const graphics::Image depth = readTarget(target);
        EXPECT_NEAR(depth.getPixel(2, 2).r, cleared, kTolerance) << samples << " samples";
        EXPECT_NEAR(depth.getPixel(kSize / 2, kSize / 2).r, drawn, 0.01F) << samples << " samples";
        const graphics::Image color = readTarget(scene);
        expectColor(color, kSize / 2, kSize / 2, math::Color::fromHex(0xFFFF0000U));
        expectColor(color, 2, 2, math::Color::black());
    }
}

// A view of linear colors without tone mapping keeps the light above 1 in a render target of half floats, which an unlit material reads as light: a glow of 3 times white at a quarter of its strength shows as three quarters of white, not as a quarter.
TEST_P(GpuRenderer3DTest, KeepsTheHighDynamicRangeOfAViewInARenderTargetOfFloats) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const Device::FormatSupport& halves = graphics.getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.filter) {
        GTEST_SKIP() << "This device draws or filters no images of half floats.";
    }

    const graphics::RenderTarget light = graphics.createRenderTarget(kSize, kSize, {}, {.colorFormats = {Device::PixelFormat::Rgba16Float}});
    const std::shared_ptr<graphics3d::RenderWorld3D> glowing = std::make_shared<graphics3d::RenderWorld3D>();
    const graphics3d::Material3D glow = graphics3d::Material3D::create({.baseColor = math::Color::black(), .roughness = 1.0F, .emissiveColor = math::Color::white(), .emissiveStrength = 3.0F});
    static_cast<void>(glowing->add({.mesh = makeWall(true), .materials = {glow}}));
    graphics3d::Camera3D linear = camera;
    linear.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    const graphics3d::Material3D screen = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::fromLinear({0.25F, 0.25F, 0.25F, 1.0F}), .baseColorTexture = light.getTexture()});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {screen}}));
    // clang-format off
    playScene([this, &light, &glowing, &linear](core::Engine& engine) {
        graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
        engine.getFrameComposer().beginCapture(light);
        renderer.render(glowing, linear);
        engine.getFrameComposer().endCapture();
        engine.getFrameComposer().beginCapture(target);
        renderer.render(world, camera);
        engine.getFrameComposer().endCapture();
    }, 3);
    // clang-format on
    expectColor(readTarget(target), kSize / 2, kSize / 2, math::Color::fromLinear({0.75F, 0.75F, 0.75F, 1.0F}));
}

// The subcameras of a group camera that split its view in two halves through frustum projections draw the image that the group camera draws alone, its lights and the shadows of its sun alike, since the group sees the world for both.
TEST_P(GpuRenderer3DTest, DrawsTheImageOfOneCameraThroughTheSubcamerasOfAGroup) {
    addLit(makeWall(true), math::Mat4::compose({0.0F, -1.0F, 0.0F}, math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, -math::Math::kPi * 0.5F), {1.0F, 1.0F, 1.0F}));
    addLit(makeCube(1.0F), math::Mat4::compose({0.3F, -0.5F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = math::Vec3{-1.0F, -1.0F, -0.5F}.getNormalized(), .castsShadows = true}));
    const graphics::Image alone = readScene();

    const float half = camera.fieldOfView * 0.5F;
    graphics3d::Camera3D left = camera;
    left.projection = graphics3d::Camera3D::Projection::Frustum;
    left.edges = {.left = -half, .right = 0.0F, .bottom = -half, .top = half};
    left.viewport = {0.0F, 0.0F, 0.5F, 1.0F};
    graphics3d::Camera3D right = left;
    right.edges = {.left = 0.0F, .right = half, .bottom = -half, .top = half};
    right.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    const std::array<const graphics3d::Camera3D*, 2> subcameras{&left, &right};
    // clang-format off
    playScene([this, &subcameras](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        engine.getService<haylen::graphics3d::Renderer3D>().renderGroup(world, camera, subcameras);
        engine.getFrameComposer().endCapture();
    }, 2);
    // clang-format on
    const graphics::Image grouped = readTarget(target);
    for (int y = 0; y < kSize; y += 3) {
        for (int x = 0; x < kSize; x += 3) {
            expectColor(grouped, x, y, alone.getPixel(x, y));
        }
    }
}

// A mirror whose unlit material reads the render target of its reflected camera shows what stands in front of it as a mirror does, upright on every graphics API: a red square high at the right of the camera shows high at the right of the mirror and a blue one low at its left, while the camera sees only their backs, which no face draws.
TEST_P(GpuRenderer3DTest, ReflectsWhatStandsInFrontOfAMirrorUpright) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::RenderTarget reflection = graphics.createRenderTarget(kSize, kSize);
    graphics3d::MeshData3D glass;
    glass.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {-1.0F, 1.0F, 0.0F}};
    glass.uv0 = {{1.0F, 1.0F}, {0.0F, 1.0F}, {0.0F, 0.0F}, {1.0F, 0.0F}};
    glass.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Material3D mirrored = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = reflection.getTexture()});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(graphics, glass), .materials = {mirrored}}));

    // Squares that face the mirror, away from the camera.
    graphics3d::MeshData3D square;
    square.positions = {{-0.4F, -0.4F, 0.0F}, {0.4F, -0.4F, 0.0F}, {0.4F, 0.4F, 0.0F}, {-0.4F, 0.4F, 0.0F}};
    square.indices = {0, 2, 1, 0, 3, 2};
    const graphics3d::Mesh3D facing = graphics3d::Mesh3D::create(graphics, square);
    for (const auto& [place, color] : {std::pair{math::Vec3{0.5F, 0.4F, 2.0F}, math::Color::fromHex(0xFFFF0000U)}, std::pair{math::Vec3{-0.5F, -0.4F, 2.0F}, math::Color::fromHex(0xFF0000FFU)}}) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color});
        static_cast<void>(world->add({.mesh = facing, .materials = {material}, .transform = math::Mat4::compose(place, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    const graphics3d::Camera3D::Screen mirror{.lowerLeft = {-1.0F, -1.0F, 0.0F}, .lowerRight = {1.0F, -1.0F, 0.0F}, .upperLeft = {-1.0F, 1.0F, 0.0F}};
    std::optional<graphics3d::Camera3D> reflected = graphics3d::PlanarCamera3D::reflect(camera, mirror);
    ASSERT_TRUE(reflected.has_value());
    reflected->clearColor = math::Color::fromHex(0xFF00FF00U);
    // clang-format off
    const auto draw = [this, &reflection, &reflected](core::Engine& engine) {
        graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
        engine.getFrameComposer().beginCapture(reflection);
        renderer.render(world, *reflected);
        engine.getFrameComposer().endCapture();
        engine.getFrameComposer().beginCapture(target);
        renderer.render(world, camera);
        engine.getFrameComposer().endCapture();
    };
    // clang-format on
    playScene(draw, 3);

    // The squares stand 6 meters from the eye in the mirror, so their middles show at two thirds of their place from the middle of the mirror plane, about 4.6 pixels across and 3.7 pixels up or down, and the sky of the reflection fills the corners of the mirror where a mirror upside down would show them.
    const graphics::Image image = readTarget(target);
    const math::Color sky = math::Color::fromHex(0xFF00FF00U);
    expectColor(image, kSize / 2 + 5, kSize / 2 - 4, math::Color::fromHex(0xFFFF0000U));
    expectColor(image, kSize / 2 - 6, kSize / 2 + 4, math::Color::fromHex(0xFF0000FFU));
    expectColor(image, kSize / 2 + 5, kSize / 2 + 4, sky);
    expectColor(image, kSize / 2 - 6, kSize / 2 - 4, sky);
    expectColor(image, kSize / 2, kSize / 2 - 10, sky);
    expectColor(image, 2, 2, math::Color::black());

    // The fog of the 6 meters from the square over the mirror to the eye counts once, in part in the view of the mirror, which starts at its plane, and in part in front of the mirror.
    constexpr float kDensity = 0.1F;
    world->setFog(lighting3d::Fog3D::create({.color = math::Color::fromHex(0xFF0000FFU), .density = kDensity}));
    playScene(draw, 3);
    const math::Color seen = readTarget(target).getPixel(kSize / 2 + 5, kSize / 2 - 4).getLinear();
    const float passes = std::exp(-kDensity * 6.0F);
    EXPECT_NEAR(seen.r, passes, 0.02F);
    EXPECT_NEAR(seen.b, 1.0F - passes, 0.02F);
}

// A panorama from inside a box whose six walls each have a color of their own shows each wall where its layout looks: the equirectangular image looks ahead at its middle column, to the right at three quarters, to the left at a quarter, behind at its edges, up at its top row and down at its bottom row, the faces of a cube show the walls of positive x, negative x, positive y, negative y, positive z and negative z in that order, and each eye of a stereo panorama shows the walls in its half of the image.
TEST_P(GpuRenderer3DTest, DrawsEveryDirectionAroundTheCameraIntoAPanorama) {
    const graphics3d::Mesh3D wall = makeWall(false);
    const math::Color right = math::Color::fromHex(0xFFFF0000U);
    const math::Color left = math::Color::fromHex(0xFF00FFFFU);
    const math::Color up = math::Color::fromHex(0xFF00FF00U);
    const math::Color down = math::Color::fromHex(0xFFFF00FFU);
    const math::Color behind = math::Color::fromHex(0xFF0000FFU);
    const math::Color ahead = math::Color::fromHex(0xFFFFFF00U);
    const std::array<std::tuple<math::Vec3, math::Vec3, float, math::Color>, 6> walls{{
        {{5.0F, 0.0F, 0.0F}, math::Vec3::up(), -math::Math::kPi * 0.5F, right},
        {{-5.0F, 0.0F, 0.0F}, math::Vec3::up(), math::Math::kPi * 0.5F, left},
        {{0.0F, 5.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, math::Math::kPi * 0.5F, up},
        {{0.0F, -5.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, -math::Math::kPi * 0.5F, down},
        {{0.0F, 0.0F, 5.0F}, math::Vec3::up(), math::Math::kPi, behind},
        {{0.0F, 0.0F, -5.0F}, math::Vec3::up(), 0.0F, ahead},
    }};
    for (const auto& [place, axis, angle, color] : walls) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = color});
        static_cast<void>(world->add({.mesh = wall, .materials = {material}, .transform = math::Mat4::compose(place, math::Quat::fromAxisAngle(axis, angle), {1.0F, 1.0F, 1.0F})}));
    }

    camera.position = {};
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    // clang-format off
    const auto draw = [this, &renderer](const graphics3d::Renderer3D::PanoramaOptions& options) {
        std::optional<graphics3d::Renderer3D::Capture> captured;
        std::string failure;
        const core::LifetimeSource owner;
        renderer.capturePanorama(world, camera, options, [&captured, &failure](core::Result<graphics3d::Renderer3D::Capture> capture) {
            if (capture.isOk()) {
                captured = std::move(capture).getValue();
            } else {
                failure = capture.getFailure().message;
            }
        }, owner.getLifetime());
        EXPECT_TRUE(fixture->frameUntil([&captured, &failure] { return captured.has_value() || !failure.empty(); }, std::chrono::seconds(60)));
        EXPECT_TRUE(failure.empty()) << failure;
        return captured ? std::move(captured->image) : graphics::Image(1, 1, math::Color::transparent());
    };
    // clang-format on

    const graphics::Image sphere = draw({.layout = graphics3d::Renderer3D::PanoramaLayout::Equirectangular, .size = 32});
    ASSERT_EQ(sphere.getWidth(), 64);
    expectColor(sphere, 32, 16, ahead);
    expectColor(sphere, 48, 16, right);
    expectColor(sphere, 16, 16, left);
    expectColor(sphere, 0, 16, behind);
    expectColor(sphere, 63, 16, behind);
    expectColor(sphere, 32, 0, up);
    expectColor(sphere, 32, 31, down);

    const graphics::Image cube = draw({.layout = graphics3d::Renderer3D::PanoramaLayout::Cube, .size = 16});
    ASSERT_EQ(cube.getWidth(), 96);
    for (const auto& [face, color] : {std::pair{0, right}, std::pair{1, left}, std::pair{2, up}, std::pair{3, down}, std::pair{4, behind}, std::pair{5, ahead}}) {
        expectColor(cube, face * 16 + 8, 8, color);
    }

    camera.stereo = graphics3d::Camera3D::Stereo{};
    const graphics::Image eyes = draw({.size = 32});
    ASSERT_EQ(eyes.getHeight(), 64);
    for (const int top : {0, 32}) {
        expectColor(eyes, 32, top + 16, ahead);
        expectColor(eyes, 48, top + 16, right);
        expectColor(eyes, 32, top + 1, up);
        expectColor(eyes, 32, top + 30, down);
    }
}

// The view measures from the depth of its G-buffer how much of each anchor it sees: an anchor behind a wall reads hidden a frame or more later, while one in front of the wall and one on its surface read seen, and an anchor right of the view and one behind the camera read unseen, since the view cannot see them. A crowd of anchors before them leaves none of them out.
TEST_P(GpuRenderer3DTest, MeasuresHowMuchOfEachAnchorTheViewSees) {
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the occlusion of anchors reads.";
    }

    addWall(makeWall(true), {});
    const graphics3d::Anchor3D::Options fading{.occlusion = graphics3d::Anchor3D::Occlusion::Fade};
    const auto hidden = std::make_shared<graphics3d::Anchor3D>(camera, math::Vec3{0.0F, 0.0F, -1.0F}, fading);
    const auto shown = std::make_shared<graphics3d::Anchor3D>(camera, math::Vec3{0.0F, 0.0F, 1.0F}, fading);
    const auto touching = std::make_shared<graphics3d::Anchor3D>(camera, math::Vec3{0.5F, 0.5F, 0.0F}, fading);
    const auto aside = std::make_shared<graphics3d::Anchor3D>(camera, math::Vec3{20.0F, 0.0F, 1.0F}, fading);
    const auto behind = std::make_shared<graphics3d::Anchor3D>(camera, math::Vec3{0.0F, 0.0F, 8.0F}, fading);
    std::vector<std::shared_ptr<graphics3d::Anchor3D>> crowd;
    for (int index = 0; index < 100; ++index) {
        crowd.push_back(std::make_shared<graphics3d::Anchor3D>(camera, math::Vec3{0.0F, 0.0F, -1.0F}, fading));
        renderer.addAnchor(crowd.back());
    }
    for (const std::shared_ptr<graphics3d::Anchor3D>& anchor : {hidden, shown, touching, aside, behind}) {
        renderer.addAnchor(anchor);
    }

    drawScene({}, std::nullopt);
    EXPECT_TRUE(fixture->frameUntil([&hidden] { return hidden->getVisibility() < 0.01F; })) << "The anchor behind the wall never read hidden.";
    EXPECT_FLOAT_EQ(shown->getVisibility(), 1.0F);
    EXPECT_FLOAT_EQ(touching->getVisibility(), 1.0F);
    EXPECT_FLOAT_EQ(aside->getVisibility(), 0.0F);
    EXPECT_FLOAT_EQ(behind->getVisibility(), 0.0F);
    EXPECT_FLOAT_EQ(crowd.front()->getVisibility(), 0.0F);
}

// A mesh that a skin of two joints bends and a morph target pushes draws on the GPU as the CPU poses it, and so does a mesh whose top follows the last joint of a palette of 300 joints, whose other joints would throw it out of the view.
TEST_P(GpuRenderer3DTest, BendsAndMorphsAMeshOnTheGpuAsTheCpuPosesIt) {
    graphics::Device& graphics = fixture->engine().getGraphics();
    const math::Mat4 foot = math::Mat4::compose({0.05F, -0.1F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const math::Mat4 bend = math::Mat4::compose({0.6F, -0.2F, 0.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 0.35F), {1.0F, 1.0F, 1.0F});
    const std::array weights{0.8F};
    for (const std::uint16_t top : {std::uint16_t{1}, std::uint16_t{299}}) {
        SCOPED_TRACE(std::format("A palette of {} joints.", top + 1));
        std::vector<math::Mat4> palette(top + 1U, math::Mat4::compose({5.0F, 5.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
        palette.front() = foot;
        palette.back() = bend;
        const graphics3d::MeshData3D bar = makeBar(top);
        const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(graphics, bar);
        EXPECT_EQ(mesh.getDeformation().jointCount, top + 1U);

        // clang-format off
        const graphics::Image deformed = readMesh(mesh, [this, &palette, &weights](graphics3d::MeshInstance3D instance) {
            world->setPalette(instance, palette);
            world->setMorphWeights(instance, weights);
        });
        // clang-format on
        const graphics::Image posed = readMesh(graphics3d::Mesh3D::create(graphics, graphics3d::MeshTools3D::pose(bar, weights, palette)));
        const graphics::Image rest = readMesh(mesh);
        expectSameImage(deformed, posed);
        EXPECT_GT(countDifferences(posed, rest), 20);
    }
}

// A skin of 8 influences, whose weights spread each vertex over eight joints, draws on the GPU where the blend of the eight matrices of the palette puts each vertex.
TEST_P(GpuRenderer3DTest, BlendsEightInfluencesOfASkinOnTheGpu) {
    graphics3d::MeshData3D bar = makeBar(1);
    bar.joints.clear();
    bar.weights.clear();
    bar.morphTargets.clear();
    std::vector<std::uint16_t> joints;
    std::vector<float> shares;
    std::array<math::Mat4, 8> palette{};
    for (std::uint16_t joint = 0; joint < 8; ++joint) {
        const float step = static_cast<float>(joint);
        palette[joint] = math::Mat4::compose({step * 0.1F - 0.35F, step * 0.05F, 0.0F}, math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, step * 0.05F), {1.0F, 1.0F, 1.0F});
    }

    // The shares of a vertex are 1 to 8 thirty-sixths, which add up to one, in an order that turns from vertex to vertex.
    for (std::size_t vertex = 0; vertex < bar.positions.size(); ++vertex) {
        for (std::uint16_t joint = 0; joint < 8; ++joint) {
            joints.push_back(joint);
            shares.push_back(static_cast<float>(1 + (vertex + joint) % 8) / 36.0F);
        }
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const animation3d::SkinWeights3D skin(8, joints, shares, 8);
    graphics3d::MeshData3D reference = bar;
    animation3d::Skinning3D::applyLinear(skin, palette, {.positions = bar.positions, .skinnedPositions = reference.positions});
    const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(graphics, bar, {.skinWeights = &skin});
    EXPECT_EQ(mesh.getDeformation().influenceCount, 8U);
    const graphics::Image deformed = readMesh(mesh, [this, &palette](graphics3d::MeshInstance3D instance) { world->setPalette(instance, palette); });
    const graphics::Image posed = readMesh(graphics3d::Mesh3D::create(graphics, reference));
    expectSameImage(deformed, posed);
    EXPECT_GT(countDifferences(posed, readMesh(graphics3d::Mesh3D::create(graphics, bar))), 20);
}

// A bar that its palette moves a tenth of a meter in each frame leaves no trail under temporal antialiasing, since its motion comes from the palette of the frame before.
TEST_P(GpuRenderer3DTest, LeavesNoTrailBehindAMeshThatItsPaletteMovesUnderTemporalAntialiasing) {
    graphics3d::MeshData3D bar = makeBar(1);
    bar.joints.assign(bar.positions.size(), {0, 0, 0, 0});
    bar.weights.assign(bar.positions.size(), {1.0F, 0.0F, 0.0F, 0.0F});
    bar.morphTargets.clear();
    const graphics3d::MeshInstance3D figure = world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), bar), .materials = {makeWhite()}});
    camera.samples = 1;
    camera.antialiasing = "temporal";

    // clang-format off
    const float place = slide([this, figure](float x) {
        const std::array palette{math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
        world->setPalette(figure, palette);
    });
    // clang-format on
    const graphics::Image image = readTarget(target);

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 behind = camera.project({place - 1.5F, 0.0F, 0.0F}, destination);
    const math::Vec3 start = camera.project({-1.5F, 0.0F, 0.0F}, destination);
    expectColor(image, static_cast<int>(behind.x), kSize / 2, math::Color::black());
    expectColor(image, static_cast<int>(start.x), kSize / 2, math::Color::black());
    const math::Vec3 inside = camera.project({place - 0.1F, 0.0F, 0.0F}, destination);
    expectColor(image, static_cast<int>(inside.x), kSize / 2, math::Color::white());
}

// Every effect of the screen that measures its light with noise that turns from frame to frame, and the temporal antialiasing over it, gather every pattern of the noise and every offset of the jitter of a still view and then keep its image, so a still view shows a still image.
TEST_P(GpuRenderer3DTest, KeepsTheImageOfAStillViewOnceItsNoiseAndJitterGathered) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    addRoom();
    addMethods();
    for (const std::string_view effect : {"horizons", "contactShadows", "screenReflections", "screenGlobalIllumination"}) {
        for (const std::string_view antialiasing : {"", "temporal"}) {
            camera.effects = {std::string(effect)};
            camera.antialiasing = std::string(antialiasing);
            expectStillImage(std::format("The effect \"{}\" with the antialiasing \"{}\" kept changing.", effect, antialiasing));
        }
    }

    camera.effects = {};
    camera.antialiasing = "temporal";
    expectStillImage("The temporal antialiasing kept changing.");
}

// A camera that an orbit control moves in every frame, by the times of frames that vary as a display shows them, holds still once nothing moves the orbit, so every effect of the screen and the temporal antialiasing gather the view into an image that stays, as they do for a camera that the app placed once.
TEST_P(GpuRenderer3DTest, KeepsTheImageOfAViewThatAnOrbitControlHoldsStill) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    addRoom();
    addMethods();
    orbit.emplace(graphics3d::OrbitControl3D::Options{.target = {0.0F, 1.0F, 0.0F}});
    orbit->attach(camera);
    for (const std::string_view effect : {"horizons", "contactShadows", "screenReflections", "screenGlobalIllumination"}) {
        for (const std::string_view antialiasing : {"", "temporal"}) {
            camera.effects = {std::string(effect)};
            camera.antialiasing = std::string(antialiasing);
            expectStillImage(std::format("The effect \"{}\" with the antialiasing \"{}\" kept changing under an orbit control at rest.", effect, antialiasing));
        }
    }

    camera.effects = {};
    camera.antialiasing = "temporal";
    expectStillImage("The temporal antialiasing kept changing under an orbit control at rest.");
}

// A view holds still while the time of its world goes on when no shader of it reads the time, so the ambient occlusion of the horizons, whose slices turn in every frame, gathers into an image that stays under a floor of a surface shader of its own, while a floor whose shader reads the time keeps the view moving in every frame.
TEST_P(GpuRenderer3DTest, HoldsAViewStillWhileTheTimeGoesOnUnlessAShaderOfItReadsTheTime) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    graphics3d::Material3D::Options options;
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getPushedSurfaceShader());
    graphics3d::Material3D floor = graphics3d::Material3D::create(options);
    const std::array tint{0.8F, 0.8F, 0.8F, 1.0F};
    floor.set("test_tint", tint);
    const float quarter = math::Math::kPi / 2.0F;
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {floor}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -quarter), {0.2F, 0.2F, 0.2F})}));
    addLit(makeCube(0.8F), math::Mat4::compose({0.0F, 0.4F, 0.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));
    addMethods();
    camera.position = {0.0F, 2.0F, 3.0F};
    camera.lookAt({0.0F, 0.3F, 0.0F});
    camera.samples = 1;
    camera.effects = {"horizons"};
    expectStillImage("The ambient occlusion of the horizons over a surface shader that does not read the time kept changing.");

    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getTimedSurfaceShader());
    floor.setOptions(options);
    drawUntilKept();
    const graphics::Image kept = readTarget(target);
    const graphics::Image next = readTarget(target);
    ASSERT_EQ(kept.getPixels().size(), next.getPixels().size());
    EXPECT_GT(countChangedPixels(kept, next), kSide * kSide / 4);
}

// A still view of plastic and gold spheres from smooth to rough on a floor, under a sun with shadows, a sky, a lamp and a spot, with ambient occlusion and the samples that the device picks, draws the same image to the bit in every frame while the app sets the lamp and the floor to what they hold in every frame, as an app whose lamp follows a still object does.
TEST_P(GpuRenderer3DTest, DrawsTheSameImageOfAStillViewWhoseLightsTheAppSetsInEveryFrame) {
    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    graphics3d::Material3D floor = graphics3d::Material3D::create({.baseColor = {0.8F, 0.8F, 0.78F, 1.0F}, .roughness = 0.8F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {floor}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {0.3F, 0.3F, 0.3F})}));
    const graphics3d::Mesh3D sphere = makeSphere(0.3F);
    for (int column = 0; column < 4; ++column) {
        const float roughness = 0.1F + 0.3F * static_cast<float>(column);
        const graphics3d::Material3D plastic = graphics3d::Material3D::create({.baseColor = {0.1F, 0.3F, 0.8F, 1.0F}, .roughness = roughness});
        const graphics3d::Material3D gold = graphics3d::Material3D::create({.baseColor = {1.0F, 0.77F, 0.34F, 1.0F}, .metallic = 1.0F, .roughness = roughness});
        const float x = -1.05F + 0.7F * static_cast<float>(column);
        static_cast<void>(world->add({.mesh = sphere, .materials = {plastic}, .transform = math::Mat4::compose({x, 0.3F, -0.4F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        static_cast<void>(world->add({.mesh = sphere, .materials = {gold}, .transform = math::Mat4::compose({x, 0.3F, 0.4F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = math::Vec3{0.5F, -0.8F, -0.4F}.getNormalized(), .castsShadows = true, .shadowCascades = 2, .shadowDistance = 30.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 0.9F, 1.0F}, .groundColor = {0.3F, 0.25F, 0.2F, 1.0F}, .intensity = 0.8F}));
    const graphics3d::LightInstance3D lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .color = {1.0F, 0.62F, 0.32F, 1.0F}, .intensity = 20.0F, .position = {1.0F, 1.0F, 0.6F}, .range = 6.0F});
    const math::Vec3 spot{0.0F, 2.0F, 0.6F};
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .color = {0.6F, 0.85F, 1.0F, 1.0F}, .intensity = 45.0F, .position = spot, .direction = (math::Vec3{} - spot).getNormalized(), .range = 10.0F, .innerConeAngle = 0.25F, .outerConeAngle = 0.4F}));
    camera.position = {0.0F, 2.2F, 3.0F};
    camera.lookAt({0.0F, 0.3F, 0.0F});
    camera.effects = {"ambientOcclusion"};

    // Each frame sets the lamp and the floor again after it draws them, with the options they hold.
    const lighting3d::Light3D lampOptions = world->getLight(lamp);
    const graphics3d::Material3D::Options floorOptions = floor.getOptions();
    // clang-format off
    drawUntilKept([this, lamp, lampOptions, floor, floorOptions](graphics2d::Renderer2D&) mutable {
        world->setLight(lamp, lampOptions);
        floor.setOptions(floorOptions);
    });
    // clang-format on
    const graphics::Image kept = readTarget(target);
    const graphics::Image next = readTarget(target);
    ASSERT_EQ(kept.getPixels().size(), next.getPixels().size());
    EXPECT_EQ(countChangedPixels(kept, next), 0) << "The still view of lit spheres changed from one frame to the next.";
}

// A view that the renderer counts as settled draws the same image in the frames after it, so a tool that compares the frames of a still view waits for that count instead of a number of frames.
TEST_P(GpuRenderer3DTest, DrawsTheSameImageOnceTheViewSettled) {
    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Material3D floor = graphics3d::Material3D::create({.baseColor = {0.8F, 0.8F, 0.78F, 1.0F}, .roughness = 0.8F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {floor}, .transform = math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {0.3F, 0.3F, 0.3F})}));
    const graphics3d::Mesh3D sphere = makeSphere(0.3F);
    const graphics3d::Material3D gold = graphics3d::Material3D::create({.baseColor = {1.0F, 0.77F, 0.34F, 1.0F}, .metallic = 1.0F, .roughness = 0.3F});
    for (int column = 0; column < 3; ++column) {
        const float x = -0.7F + 0.7F * static_cast<float>(column);
        static_cast<void>(world->add({.mesh = sphere, .materials = {gold}, .transform = math::Mat4::compose({x, 0.3F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = math::Vec3{0.5F, -0.8F, -0.4F}.getNormalized(), .castsShadows = true, .shadowCascades = 2, .shadowDistance = 30.0F}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Hemisphere, .color = {0.6F, 0.7F, 0.9F, 1.0F}, .groundColor = {0.3F, 0.25F, 0.2F, 1.0F}, .intensity = 0.8F}));
    camera.position = {0.0F, 2.2F, 3.0F};
    camera.lookAt({0.0F, 0.3F, 0.0F});
    camera.effects = {"ambientOcclusion"};
    camera.antialiasing = "temporal";
    drawScene({}, std::nullopt);
    // clang-format off
    const auto settled = [this] {
        debug::Counters counters;
        fixture->engine().getFrameComposer().reportStats(counters);
        return counters.get("settledViews3D");
    };
    // clang-format on
    fixture->frames(1);
    EXPECT_EQ(settled(), 0U) << "The first frame of a view counted as settled.";

    int frames = 1;
    while (settled() == 0 && frames < 4 * kKeepFrames) {
        fixture->frames(1);
        ++frames;
    }

    ASSERT_EQ(settled(), 1U) << "The still view did not settle within " << frames << " frames.";
    const graphics::Image kept = readTarget(target);
    const graphics::Image next = readTarget(target);
    ASSERT_EQ(kept.getPixels().size(), next.getPixels().size());
    EXPECT_EQ(countChangedPixels(kept, next), 0) << "The view changed after it settled.";
}

// A change of a material in a view that keeps its image shows at once, since the view no longer holds still and gathers its frames again.
TEST_P(GpuRenderer3DTest, ShowsAChangedMaterialInAViewThatKeptItsImage) {
    graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = {0.9F, 0.1F, 0.1F, 1.0F}, .roughness = 1.0F});
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {material}}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient}));
    addMethods();
    camera.effects = {"horizons"};
    camera.antialiasing = "temporal";
    const graphics::Image kept = readScene({}, kKeepFrames);
    EXPECT_GT(kept.getPixel(kSize / 2, kSize / 2).r, 0.5F);

    graphics3d::Material3D::Options green = material.getOptions();
    green.baseColor = {0.1F, 0.9F, 0.1F, 1.0F};
    material.setOptions(green);
    const math::Color changed = readScene().getPixel(kSize / 2, kSize / 2);
    EXPECT_GT(changed.g, 0.5F);
    EXPECT_LT(changed.r, 0.3F);
}

// The shafts of a sun behind posts and a beam run on the light of the scene before the temporal antialiasing, which gathers the jitter of their edges, so the shafts of a still view keep their place.
TEST_P(GpuRenderer3DTest, KeepsTheShaftsOfLightOfAStillViewStill) {
    constexpr int kSide = 256;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const math::Vec3 toward{0.2F, 0.25F, -1.0F};
    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = -toward, .castsShadows = true, .lightShafts = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.5F}));
    const graphics3d::Mesh3D post = makeCube(1.0F);
    for (int index = -4; index <= 4; ++index) {
        addLit(post, math::Mat4::compose({static_cast<float>(index) * 1.2F, 1.5F, -6.0F}, math::Quat::identity(), {0.3F, 3.0F, 0.3F}));
    }

    addLit(post, math::Mat4::compose({0.0F, 3.1F, -6.0F}, math::Quat::fromAxisAngle(math::Vec3::forward(), 0.05F), {11.0F, 0.25F, 0.3F}));
    addLit(makeWall(true), math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 1.6F, 2.0F};
    camera.lookAt({0.0F, 2.0F, -6.0F});
    camera.samples = 1;
    camera.post.toneMapping = "agx";
    camera.clearColor = {0.6F, 0.7F, 0.9F, 1.0F};
    camera.post.effects = {{"lightShafts"}};
    camera.antialiasing = "temporal";
    expectStillImage("The shafts of light kept changing.");
}

// A pixel gathers the glow around the light along the whole way toward it with weights that fade toward the light, so the shafts on a dark wall under a sun just above its top edge fade with the distance from the sun and go on past the place where an even gather over the length of the shafts would no longer reach the glow and would end them in a hard band.
TEST_P(GpuRenderer3DTest, FadesTheShaftsOfLightSmoothlyAwayFromTheLight) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    const graphics3d::Material3D black = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::black()});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {black}, .transform = math::Mat4::compose({0.0F, -10.0F, -10.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));

    // The top edge of the wall lies on the middle row and the sun 8 pixels above it, so an even gather over the default length of 0.8 reaches the glow above the edge only down to 32 pixels under the edge.
    const float focal = static_cast<float>(kSide / 2) / std::tan(camera.fieldOfView * 0.5F);
    const float rise = 8.0F / focal;
    static_cast<void>(world->addLight({.intensity = 8.0F, .direction = math::Vec3{0.0F, -rise, 1.0F}.getNormalized(), .lightShafts = true}));
    camera.position = {};
    camera.lookAt({0.0F, 0.0F, -1.0F});
    camera.samples = 1;
    camera.post.toneMapping = "none";
    camera.post.effects = {{"lightShafts"}};
    const graphics::Image image = readScene();
    const float near = readLight(image, kSide / 2, kSide / 2 + 24);
    const float far = readLight(image, kSide / 2, kSide / 2 + 56);
    EXPECT_GT(far, 0.02F);
    EXPECT_GT(near, far);
}

// The points of a hashed surface that the noise of the screen turns from frame to frame under temporal antialiasing gather into the share of its alpha, so a still view of a hashed ball and the shadow it casts keep their pixels.
TEST_P(GpuRenderer3DTest, KeepsAHashedSurfaceOfAStillViewStill) {
    constexpr int kSide = 128;
    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    static_cast<void>(world->addLight({.intensity = 3.0F, .direction = math::Vec3{-0.3F, -1.0F, -0.4F}.getNormalized(), .castsShadows = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Ambient, .intensity = 0.5F}));
    addLit(makeWall(true), math::Mat4::compose({}, math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi / 2.0F), {1.0F, 1.0F, 1.0F}));
    const graphics3d::Material3D hashed = graphics3d::Material3D::create({.baseColor = {0.3F, 0.9F, 0.4F, 0.5F}, .alphaMode = graphics3d::Material3D::AlphaMode::Hashed});
    static_cast<void>(world->add({.mesh = makeSphere(0.5F), .materials = {hashed}, .transform = math::Mat4::compose({0.0F, 0.8F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 2.5F, 3.0F};
    camera.lookAt({0.0F, 0.3F, 0.0F});
    camera.samples = 1;
    camera.post.toneMapping = "agx";
    camera.antialiasing = "temporal";
    expectStillImage("The hashed ball kept changing.");
}

// A still view gathers the noise of a hashed surface over one cycle of its frames, in which every pixel meets each threshold of the noise once, so every pixel holds the alpha of the surface within the share of the first frame and the rounding of the image.
TEST_P(GpuRenderer3DTest, GathersAStillHashedSurfaceIntoItsAlphaInEveryPixel) {
    constexpr float kShare = 0.5F;
    const graphics3d::Mesh3D wall = makeWall(false);
    addAt(wall, -1.0F, {0.0F, 0.0F, 0.0F, 1.0F});
    addAt(wall, 0.0F, math::Color::fromLinear({1.0F, 1.0F, 1.0F, kShare}), graphics3d::Material3D::AlphaMode::Hashed);
    camera.post.toneMapping = "none";
    camera.samples = 1;
    camera.antialiasing = "temporal";
    camera.cut();
    const graphics::Image gathered = readScene({}, kKeepFrames);

    float farthest = 0.0F;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            farthest = std::max(farthest, std::abs(readLight(gathered, x, y) - kShare));
        }
    }

    EXPECT_LT(farthest, 0.02F);
}

// The gray wall under a sun straight above scatters its 0.214 of the light by the model of Lambert, and the model of Blinn and Phong adds the peak of its highlight, (sharpness + 8) / 8 of its reflectance of 0.04, with a sharpness of 0 at a roughness of 1 and of 30 at 0.5.
TEST_P(GpuRenderer3DTest, LightsTheCheapModelsOfLambertAndOfBlinnAndPhong) {
    using Model = graphics3d::Material3D::Model;
    const graphics3d::Mesh3D wall = makeWall(true);
    const float gray = kGray.getLinear().g;
    const std::array<std::tuple<Model, float, float>, 3> cases{{{Model::Lambert, 0.5F, gray}, {Model::BlinnPhong, 1.0F, gray + 0.04F}, {Model::BlinnPhong, 0.5F, gray + 0.19F}}};
    for (const auto& [model, roughness, expected] : cases) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.model = model, .baseColor = kGray, .roughness = roughness})}}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
        EXPECT_NEAR(readLight(readScene(), kSize / 2, kSize / 2), expected, kLightTolerance) << core::EnumNames<Model>::name(model) << " " << roughness;
    }
}

// Two bands light the wall alike under a sun at 20 and at 50 degrees and leave it dark at 75, and a ramp of blue and white shades it blue at 75 degrees and white at 20.
TEST_P(GpuRenderer3DTest, ShadesAToonInItsBandsAndInTheShadesOfItsRamp) {
    graphics::Image ramp(2, 1);
    ramp.setPixel(0, 0, {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
    ramp.setPixel(1, 0, math::Color::white());
    const std::array<const graphics::Image*, 1> images{&ramp};
    const graphics::Texture layers = graphics3d::MapTexture3D::create(fixture->engine().getGraphics(), images);
    const graphics3d::Mesh3D wall = makeWall(true);

    // clang-format off
    const auto readShade = [&](float degrees, int layer) {
        const graphics3d::Material3D toon = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Toon, .baseColor = kGray, .roughness = 1.0F, .toonBands = 2.0F, .toonSoftness = 0.0F, .specular = 0.0F, .mapTexture = layers, .toonRampMap = {.layer = layer}});
        const float angle = degrees * math::Math::kPi / 180.0F;
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = wall, .materials = {toon}}));
        static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {std::sin(angle), 0.0F, -std::cos(angle)}}));
        return readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    };
    // clang-format on
    const float gray = kGray.getLinear().g;
    EXPECT_NEAR(readShade(20.0F, -1).g, gray, kLightTolerance);
    EXPECT_NEAR(readShade(50.0F, -1).g, gray, kLightTolerance);
    EXPECT_NEAR(readShade(75.0F, -1).g, 0.0F, kLightTolerance);

    const math::Color bright = readShade(20.0F, 0);
    EXPECT_NEAR(bright.r, gray, kLightTolerance);
    EXPECT_NEAR(bright.b, gray, kLightTolerance);
    const math::Color dark = readShade(75.0F, 0);
    EXPECT_NEAR(dark.r, 0.0F, kLightTolerance);
    EXPECT_NEAR(dark.b, gray, kLightTolerance);
}

// A contour rings its surface in the ink of its material and shows over the parts behind it: a small ball in front of a large one shows its line over the large ball, whose own line rings its silhouette, and nothing past it.
TEST_P(GpuRenderer3DTest, DrawsTheContourOfASurfaceAroundItAndOverThePartsBehindIt) {
    const graphics3d::Material3D ink = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .contourWidth = 0.3F, .contourColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}});
    static_cast<void>(world->add({.mesh = makeSphere(0.5F), .materials = {ink}}));
    static_cast<void>(world->add({.mesh = makeSphere(1.8F), .materials = {ink}, .transform = math::Mat4::compose({0.0F, 0.0F, -3.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    const graphics::Image image = readScene();

    // The places on the plane of the small ball that show the small ball, its line, the large ball, its line and the background.
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const std::array<std::pair<float, math::Color>, 5> places{{{0.0F, math::Color::white()}, {0.66F, ink.getOptions().contourColor}, {0.94F, math::Color::white()}, {1.16F, ink.getOptions().contourColor}, {1.6F, math::Color::black()}}};
    for (const auto& [reach, color] : places) {
        for (const math::Vec3 direction : {math::Vec3::right(), math::Vec3::up(), math::Vec3{-1.0F, 0.0F, 0.0F}}) {
            const math::Vec3 seen = camera.project(direction * reach, destination);
            SCOPED_TRACE(reach);
            expectColor(image, static_cast<int>(seen.x), static_cast<int>(seen.y), color);
        }
    }
}

// The faces of a hard-edged box keep a normal each, and the contour still closes around its edges and corners from every side and on its mirrored copy: no pixel of the background lies within two pixels of the surface.
TEST_P(GpuRenderer3DTest, ClosesTheContourOfAHardEdgedBoxAroundItsCorners) {
    const graphics3d::Material3D ink = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .contourWidth = 0.5F, .contourColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}});
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::Primitives3D::box({}));
    const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3::right(), 0.5F) * math::Quat::fromAxisAngle(math::Vec3::up(), 0.6F);
    for (const float mirror : {1.0F, -1.0F}) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = box, .materials = {ink}, .transform = math::Mat4::compose({}, turned, {mirror, 1.0F, 1.0F})}));
        const graphics::Image image = readScene();

        int lit = 0;
        int line = 0;
        int gaps = 0;
        for (int y = 2; y < kSize - 2; ++y) {
            for (int x = 2; x < kSize - 2; ++x) {
                const math::Color pixel = image.getPixel(x, y);
                line += pixel.r > 0.9F && pixel.g < 0.1F ? 1 : 0;
                if (pixel.g < 0.9F) {
                    continue;
                }

                ++lit;
                for (int place = 0; place < 25; ++place) {
                    gaps += image.getPixel(x - 2 + place % 5, y - 2 + place / 5).r < 0.1F ? 1 : 0;
                }
            }
        }

        EXPECT_GT(lit, 100) << mirror;
        EXPECT_GT(line, 100) << mirror;
        EXPECT_EQ(gaps, 0) << mirror;
    }
}

// A line in points of the screen keeps its width as its ball goes away, and one in meters thins with the ball.
TEST_P(GpuRenderer3DTest, KeepsTheWidthOfAContourInPointsAtEveryDistance) {
    using Unit = graphics3d::Material3D::ContourUnit;
    const graphics3d::Mesh3D ball = makeSphere(0.7F);

    // clang-format off
    const auto countLine = [&](Unit unit, float width, float distance) {
        const graphics3d::Material3D ink = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .contourWidth = width, .contourUnit = unit, .contourColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}});
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = ball, .materials = {ink}, .transform = math::Mat4::compose({0.0F, 0.0F, 4.0F - distance}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        const graphics::Image image = readScene();
        float covered = 0.0F;
        for (int x = kSize / 2; x < kSize; ++x) {
            const math::Color pixel = image.getPixel(x, kSize / 2).getLinear();
            covered += pixel.r - pixel.g;
        }

        return covered;
    };
    // clang-format on
    const float near = countLine(Unit::Points, 5.0F, 4.0F);
    EXPECT_GT(near, 3.0F);
    EXPECT_NEAR(countLine(Unit::Points, 5.0F, 9.0F), near, 1.0F);
    EXPECT_LT(countLine(Unit::Meters, 0.3F, 9.0F), countLine(Unit::Meters, 0.3F, 4.0F) * 0.6F);
}

// The alpha of the base color texture cuts the line of a masked ball with its upper half, and the alpha of the vertex colors of an opaque ball thins its line down to none there, while the ball itself stays whole.
TEST_P(GpuRenderer3DTest, CutsAndThinsTheContourByTheAlphaOfItsSurface) {
    const math::Color red{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    graphics::Image halves(1, 2);
    halves.setPixel(0, 0, {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.0F});
    halves.setPixel(0, 1, math::Color::white());
    const graphics::Texture lower = fixture->engine().getGraphics().createTexture(halves, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};

    // clang-format off
    const auto expectAt = [&](const graphics::Image& image, float height, math::Color color) {
        const math::Vec3 seen = camera.project({0.0F, height, 0.0F}, destination);
        SCOPED_TRACE(height);
        expectColor(image, static_cast<int>(seen.x), static_cast<int>(seen.y), color);
    };
    // clang-format on
    const graphics3d::Material3D cut = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColorTexture = lower, .alphaMode = graphics3d::Material3D::AlphaMode::Mask, .contourWidth = 0.3F, .contourColor = red});
    static_cast<void>(world->add({.mesh = makeSphere(0.5F, true), .materials = {cut}}));
    const graphics::Image masked = readScene();
    expectAt(masked, 0.66F, math::Color::black());
    expectAt(masked, 0.25F, math::Color::black());
    expectAt(masked, -0.25F, math::Color::white());
    expectAt(masked, -0.66F, red);

    graphics3d::MeshData3D painted = graphics3d::Primitives3D::sphere({.radius = 0.5F, .widthSegments = 48, .heightSegments = 24});
    for (const math::Vec3 position : painted.positions) {
        painted.colors.push_back({.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = position.y > 0.0F ? 0.0F : 1.0F});
    }

    world = std::make_shared<graphics3d::RenderWorld3D>();
    const graphics3d::Material3D ink = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .contourWidth = 0.3F, .contourColor = red});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), painted), .materials = {ink}}));
    const graphics::Image thinned = readScene();
    expectAt(thinned, 0.66F, math::Color::black());
    expectAt(thinned, 0.25F, math::Color::white());
    expectAt(thinned, -0.66F, red);
}

// The lines of a white square run along its sides and the diagonal of its two triangles, as wide in points at every distance, and lie over the square or show the background between them, while an angle of the edges leaves the diagonal of the flat square out.
TEST_P(GpuRenderer3DTest, DrawsTheWireframeOfASurfaceAsWideAtEveryDistance) {
    graphics3d::MeshData3D square;
    square.positions = {{-1.0F, -1.0F, 0.0F}, {1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 0.0F}, {-1.0F, 1.0F, 0.0F}};
    square.indices = {0, 1, 2, 0, 2, 3};
    constexpr float kWidth = 4.0F;

    // clang-format off
    const auto readSquare = [&](float edgeAngle, bool only, float distance) {
        const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), graphics3d::MeshTools3D::addBarycentrics(square, {.edgeAngle = edgeAngle}).mesh);
        const graphics3d::Material3D lined = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .wireframeWidth = kWidth, .wireframeColor = {.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}, .wireframeOnly = only});
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {lined}, .transform = math::Mat4::compose({0.0F, 0.0F, 4.0F - distance}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
        return readScene();
    };
    // clang-format on
    for (const float distance : {4.0F, 6.0F}) {
        const graphics::Image image = readSquare(0.0F, false, distance);
        float covered = 0.0F;
        for (int x = kSize / 2 - 5; x < kSize / 2 + 5; ++x) {
            const math::Color pixel = image.getPixel(x, kSize / 2).getLinear();
            covered += pixel.r - pixel.g;
        }

        EXPECT_NEAR(covered, kWidth * std::numbers::sqrt2_v<float>, 0.5F) << distance;
    }

    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 inside = camera.project({0.4F, -0.4F, 0.0F}, destination);
    const math::Vec3 side = camera.project({0.4F, -0.93F, 0.0F}, destination);
    const math::Color line{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    for (const bool only : {false, true}) {
        SCOPED_TRACE(only);
        const math::Color between = only ? math::Color::black() : math::Color::white();
        const graphics::Image image = readSquare(0.1F, only, 4.0F);
        expectColor(image, static_cast<int>(inside.x), static_cast<int>(inside.y), between);
        expectColor(image, kSize / 2, kSize / 2, between);
        expectColor(image, static_cast<int>(side.x), static_cast<int>(side.y), line);
    }
}

// A floor that shows only shadows turns black under the cube that floats over it and shows the color behind it beside the cube.
TEST_P(GpuRenderer3DTest, ShowsOnlyTheShadowsOfAnInvisibleFloor) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    graphics3d::MeshData3D floorData;
    floorData.positions = {{-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, -20.0F}};
    floorData.normals.assign(4, {0.0F, 1.0F, 0.0F});
    floorData.indices = {0, 1, 2, 0, 2, 3};
    const graphics3d::Material3D shadows = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::ShadowOnly, .baseColor = math::Color::black(), .alphaMode = graphics3d::Material3D::AlphaMode::Blend});
    static_cast<void>(world->add({.mesh = graphics3d::Mesh3D::create(fixture->engine().getGraphics(), floorData), .materials = {shadows}}));
    addLit(makeCube(1.0F), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    camera.clearColor = kGray;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({-2.0F, 0.0F, 1.5F}, destination);
    const graphics::Image image = readScene();
    expectColor(image, static_cast<int>(under.x), static_cast<int>(under.y), math::Color::black());
    expectColor(image, static_cast<int>(beside.x), static_cast<int>(beside.y), kGray);
}

// Without any light, a wall that faces the camera at 4 meters shows its normal of (0, 0, 1) as (0.5, 0.5, 1) and three quarters of the range from 2 to 10 meters, which the depth keeps toward the corner while the distance from the camera grows there.
TEST_P(GpuRenderer3DTest, ShowsTheNormalTheDepthAndTheDistanceOfASurface) {
    using Model = graphics3d::Material3D::Model;
    const graphics3d::Mesh3D wall = makeWall(true);

    // clang-format off
    const auto readModel = [&](Model model) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.model = model, .rangeStart = 2.0F, .rangeEnd = 10.0F})}}));
        return readScene();
    };
    // clang-format on
    const math::Color normal = readModel(Model::Normal).getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(normal.r, 0.5F, kLightTolerance);
    EXPECT_NEAR(normal.g, 0.5F, kLightTolerance);
    EXPECT_NEAR(normal.b, 1.0F, kLightTolerance);

    const graphics::Image depth = readModel(Model::Depth);
    EXPECT_NEAR(readLight(depth, kSize / 2, kSize / 2), 0.75F, kLightTolerance);
    EXPECT_NEAR(readLight(depth, 1, 1), 0.75F, kLightTolerance);
    const graphics::Image distance = readModel(Model::Distance);
    EXPECT_NEAR(readLight(distance, kSize / 2, kSize / 2), 0.75F, kLightTolerance);
    EXPECT_LT(readLight(distance, 1, 1), 0.72F);
}

// A matcap of four colors gives each quarter of a sphere the color of its quarter of the picture, whichever side the camera looks from.
TEST_P(GpuRenderer3DTest, ShowsTheQuartersOfAMatcapOnASphereFromEverySide) {
    const std::array<math::Color, 4> quarters{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF00FF00U), math::Color::fromHex(0xFF0000FFU), math::Color::white()};
    graphics::Image picture(2, 2);
    for (int index = 0; index < 4; ++index) {
        picture.setPixel(index % 2, index / 2, quarters[static_cast<std::size_t>(index)]);
    }

    const graphics::Texture ball = fixture->engine().getGraphics().createTexture(picture, {.filter = graphics::Texture::Filter::Nearest});
    static_cast<void>(world->add({.mesh = makeSphere(1.0F), .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Matcap, .matcapTexture = ball})}}));
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    for (const math::Vec3 eye : {math::Vec3{0.0F, 0.0F, 4.0F}, math::Vec3{4.0F, 0.0F, 0.0F}}) {
        camera.position = eye;
        camera.lookAt({0.0F, 0.0F, 0.0F});
        const graphics::Image image = readScene();
        const math::Vec3 middle = camera.project({0.0F, 0.0F, 0.0F}, destination);
        for (int index = 0; index < 4; ++index) {
            const int x = static_cast<int>(middle.x) + (index % 2 == 0 ? -8 : 8);
            const int y = static_cast<int>(middle.y) + (index / 2 == 0 ? -8 : 8);
            expectColor(image, x, y, quarters[static_cast<std::size_t>(index)]);
        }
    }
}

// An unlit gray surface takes the blue sky of its material times its 0.214, half of each in a mix, and half of the sky over its own color in a sum, along the reflection and the refraction alike.
TEST_P(GpuRenderer3DTest, LaysTheSkyOverAnUnlitSurfaceByItsEnvironmentMapping) {
    const Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.filter || !halves.mipmaps) {
        GTEST_SKIP() << "The device draws, filters or makes the mip levels of no images of half floats, so it bakes no environments.";
    }

    using Blend = graphics3d::Material3D::EnvironmentBlend;
    using Mapping = graphics3d::Material3D::EnvironmentMapping;
    const lighting3d::Environment3D blue = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}, .resolution = 16});
    const float gray = kGray.getLinear().g;
    const std::array<std::tuple<Blend, float, float, float>, 3> cases{{{Blend::Multiply, 1.0F, 0.0F, gray}, {Blend::Mix, 0.5F, gray * 0.5F, gray * 0.5F + 0.5F}, {Blend::Add, 0.5F, gray, gray + 0.5F}}};
    const graphics3d::Mesh3D wall = makeWall(true);
    for (const Mapping mapping : {Mapping::Reflection, Mapping::Refraction}) {
        for (const auto& [blend, strength, red, blueShare] : cases) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            static_cast<void>(world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = kGray, .roughness = 0.0F, .environmentMapping = mapping, .environmentBlend = blend, .environmentStrength = strength, .reflectionEnvironment = blue})}}));
            const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
            EXPECT_NEAR(seen.r, red, kLightTolerance) << core::EnumNames<Blend>::name(blend);
            EXPECT_NEAR(seen.b, blueShare, kLightTolerance) << core::EnumNames<Blend>::name(blend);
        }
    }
}

// The sky of an atmosphere holds the light that its air scatters out of the light of the sun, against an integral of the same air in fine steps for a sun of 1 lux, straight up, to the side of the sun at 45 and 10 degrees and down at the ground, for a sun that stands high and one that sets.
TEST_P(GpuRenderer3DTest, LightsTheSkyOfAnAtmosphereByTheSunOfItsWorld) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    struct Sun {
        float degrees;
        float light;
        std::array<math::Vec3, 4> sky;
    };
    const std::array<Sun, 2> suns{{
        {30.0F, 12.0F, {{{0.00467F, 0.009833F, 0.022766F}, {0.006015F, 0.012605F, 0.028608F}, {0.019509F, 0.036514F, 0.064037F}, {0.050818F, 0.045519F, 0.039256F}}}},
        {2.0F, 80.0F, {{{0.001822F, 0.002284F, 0.00398F}, {0.002538F, 0.003124F, 0.005189F}, {0.008716F, 0.008964F, 0.009483F}, {0.002306F, 0.001366F, 0.001092F}}}},
    }};
    const std::array<float, 4> climbs{89.9F, 45.0F, 10.0F, -20.0F};
    camera.position = {0.0F, 2.0F, 0.0F};
    camera.fieldOfView = math::Math::radians(10.0F);
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    for (const Sun& sun : suns) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16}));
        const float height = math::Math::radians(sun.degrees);
        static_cast<void>(world->addLight({.intensity = sun.light, .direction = {0.0F, -std::sin(height), std::cos(height)}}));
        for (std::size_t index = 0; index < climbs.size(); ++index) {
            const float climb = math::Math::radians(climbs[index]);
            camera.lookAt(camera.position + math::Vec3{std::cos(climb), std::sin(climb), 0.0F});
            const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
            const math::Vec3 expected = sun.sky[index] * sun.light;
            EXPECT_NEAR(seen.r, expected.x, kLightTolerance + expected.x * 0.02F) << sun.degrees << " " << climbs[index];
            EXPECT_NEAR(seen.g, expected.y, kLightTolerance + expected.y * 0.02F) << sun.degrees << " " << climbs[index];
            EXPECT_NEAR(seen.b, expected.z, kLightTolerance + expected.z * 0.02F) << sun.degrees << " " << climbs[index];
        }
    }
}

// A white ground under an atmosphere takes the light of the sun once, from its light, and the light of the sky around it, whose bake holds no disk of the sun, so the disk that the background shows never lights it a second time.
TEST_P(GpuRenderer3DTest, LightsTheGroundOfAnAtmosphereByItsSunOnce) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    constexpr float kSun = 4.0F;
    const float height = math::Math::radians(30.0F);
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 64}));
    static_cast<void>(world->addLight({.intensity = kSun, .direction = {0.0F, -std::sin(height), std::cos(height)}}));
    const math::Quat flat = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi * 0.5F);
    static_cast<void>(world->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.baseColor = math::Color::white(), .roughness = 1.0F})}, .transform = math::Mat4::compose({}, flat, {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 2.0F, 0.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
    camera.clear = graphics3d::Camera3D::Clear::Environment;

    // The light of the sun and of the sky over pi for a sun of 1 lux at 30 degrees, from an integral of the same air in fine steps.
    const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    EXPECT_NEAR(seen.r, 0.1508F * kSun, 0.03F);
    EXPECT_NEAR(seen.g, 0.1386F * kSun, 0.03F);
    EXPECT_NEAR(seen.b, 0.1300F * kSun, 0.03F);

    // The background shows the disk of the sun where its light comes from, far brighter than the sky around it.
    camera.fieldOfView = math::Math::radians(2.0F);
    camera.lookAt(camera.position + math::Vec3{0.0F, std::sin(height), -std::cos(height)});
    const graphics::Image sky = readScene();
    EXPECT_GT(readLight(sky, kSize / 2, kSize / 2), 0.99F);
    EXPECT_LT(readLight(sky, 2, 2), 0.99F);
}

// A large moon at a right angle to a sun under the horizon shows the half of its disk that faces the sun and gives the ground of its world the light of that phase, while a full moon shows a whole disk.
TEST_P(GpuRenderer3DTest, ShadesTheMoonByThePhaseThatTheSunLightsItIn) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    camera.position = {0.0F, 2.0F, 0.0F};
    camera.fieldOfView = math::Math::radians(10.0F);
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    const float height = math::Math::radians(45.0F);
    static_cast<void>(world->addLight({.intensity = 1.0F, .direction = {0.0F, std::sin(height), std::cos(height)}, .skyBody = lighting3d::Light3D::SkyBody::Sun}));
    static_cast<void>(world->addLight({.intensity = 0.006F, .direction = {0.0F, -std::sin(height), std::cos(height)}, .sourceAngle = 0.1F, .skyBody = lighting3d::Light3D::SkyBody::Moon}));
    camera.lookAt(camera.position + math::Vec3{0.0F, std::sin(height), -std::cos(height)});
    const int middle = kSize / 2;
    const int aside = kSize / 7;
    for (const bool phases : {true, false}) {
        world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .atmosphere = {.moonPhases = phases}, .starIntensity = 0.0F, .resolution = 16}));
        const graphics::Image sky = readScene();
        EXPECT_GT(readLight(sky, middle, middle + aside), 0.3F) << phases;
        if (phases) {
            EXPECT_LT(readLight(sky, middle, middle - aside), 0.02F);
        } else {
            EXPECT_GT(readLight(sky, middle, middle - aside), 0.3F);
        }
    }
}

// The sun sets while a moon stands over a cube that floats above a floor: the shadow of the moon under the cube grows little by little once the sun is gone, so it never appears from one frame to the next as the cascades pass from the sun to the moon.
TEST_P(GpuRenderer3DTest, GrowsTheShadowOfTheMoonOnceTheSunIsGone) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    const math::Quat flat = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi * 0.5F);
    addLit(makeWall(true), math::Mat4::compose({}, flat, {2.0F, 2.0F, 1.0F}));
    addLit(makeCube(1.0F), math::Mat4::compose({0.0F, 1.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    camera.position = {0.0F, 6.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    const math::Vec3 under = camera.project({0.0F, 0.0F, 0.0F}, destination);
    const math::Vec3 beside = camera.project({-2.0F, 0.0F, 1.5F}, destination);
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .atmosphere = {.moonPhases = false}, .starIntensity = 0.0F, .resolution = 16}));
    lighting3d::Light3D setting{.intensity = 0.5F, .castsShadows = true, .skyBody = lighting3d::Light3D::SkyBody::Sun};
    const graphics3d::LightInstance3D sun = world->addLight(setting);
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .skyBody = lighting3d::Light3D::SkyBody::Moon}));

    // The depth of the shadow is the light beside the cube less the light under it, which the low sun and the sky give both alike.
    constexpr float kLargestStep = 0.06F;
    float before = 0.0F;
    for (float height = 2.0F; height >= -8.0F; height -= 0.5F) {
        const float angle = math::Math::radians(height);
        setting.direction = {0.0F, -std::sin(angle), std::cos(angle)};
        world->setLight(sun, setting);
        const graphics::Image image = readScene();
        const float depth = readLight(image, static_cast<int>(beside.x), static_cast<int>(beside.y)) - readLight(image, static_cast<int>(under.x), static_cast<int>(under.y));
        EXPECT_NEAR(depth, before, kLargestStep) << height;
        if (height > 0.0F) {
            EXPECT_NEAR(depth, 0.0F, kLightTolerance) << height;
        }

        before = depth;
    }

    EXPECT_GT(before, 0.15F);
}

// Clouds that take every light cover the share of the sky overhead that their coverage names. Toward the horizon they melt into the air in front of them, so no line and no pattern stands there.
TEST_P(GpuRenderer3DTest, CoversTheShareOfTheSkyThatItsCloudsName) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    static_cast<void>(world->addLight({.intensity = 8.0F, .direction = math::Vec3{0.0F, -0.5F, 0.866F}.getNormalized()}));
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
    camera.position = {0.0F, 2.0F, 0.0F};
    camera.fieldOfView = math::Math::kPi * 0.5F;
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.lookAt(camera.position + math::Vec3::up(), {1.0F, 0.0F, 0.0F});
    // clang-format off
    const auto readSky = [&](std::optional<lighting3d::Environment3D::CloudLayer> layer) {
        options.clouds[0] = layer;
        world->setEnvironment(lighting3d::Environment3D::create(options));
        return readScene();
    };
    // clang-format on
    const graphics::Image overhead = readSky(std::nullopt);
    for (const float coverage : {0.3F, 0.7F}) {
        const graphics::Image cloudy = readSky(lighting3d::Environment3D::CloudLayer{.coverage = coverage, .density = 60.0F, .height = 200.0F, .size = 20.0F, .color = math::Color::black()});
        float covered = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                covered += 1.0F - cloudy.getPixel(x, y).getLinear().b / overhead.getPixel(x, y).getLinear().b;
            }
        }
        EXPECT_NEAR(covered / static_cast<float>(kSize * kSize), coverage, 0.12F);
    }

    camera.lookAt(camera.position + math::Vec3::right());
    const graphics::Image ahead = readSky(std::nullopt);
    const graphics::Image cloudy = readSky(lighting3d::Environment3D::CloudLayer{.coverage = 0.5F, .density = 60.0F, .color = math::Color::black()});
    for (int x = 0; x < kSize; ++x) {
        const int row = kSize / 2 - 1;
        EXPECT_NEAR(cloudy.getPixel(x, row).getLinear().b / ahead.getPixel(x, row).getLinear().b, 1.0F, 0.15F) << x;
    }
}

// Clouds with a body stand in the world: a wall a kilometer away sinks into a closed layer that rises from 200 to 600 meters, while its foot and a wall closer than the layer stay in sight, also in a view that starts at an oblique plane, as that of a mirror does, whose depth the plane bends. An eye inside the layer sees the wall no more.
TEST_P(GpuRenderer3DTest, SinksATallWallIntoCloudsWithABody) {
    if (!marchesClouds()) {
        GTEST_SKIP() << kNoCloudVolumes;
    }

    static_cast<void>(world->addLight({.intensity = 8.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
    options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 1.0F, .density = 200.0F, .height = 200.0F, .size = 100.0F, .color = math::Color::black(), .thickness = 400.0F, .erosion = 0.0F}};
    world->setEnvironment(lighting3d::Environment3D::create(options));
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white()});
    const math::Quat still = math::Quat::identity();
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {white}, .transform = math::Mat4::compose({0.0F, 0.0F, -1000.0F}, still, {200.0F, 200.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {white}, .transform = math::Mat4::compose({-100.0F, 100.0F, -50.0F}, still, {10.0F, 10.0F, 1.0F})}));
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.fieldOfView = math::Math::kPi * 0.5F;
    camera.farPlane = 5000.0F;
    camera.position = {0.0F, 100.0F, 0.0F};
    camera.lookAt(camera.position + math::Vec3{0.0F, 0.0F, -1.0F});
    for (const bool oblique : {false, true}) {
        if (oblique) {
            camera.obliquePlane = math::Plane3D::fromPoint(math::Vec3{0.0F, 0.3F, -1.0F}.getNormalized(), {0.0F, 100.0F, -10.0F});
        }

        const graphics::Image under = readScene();
        EXPECT_GT(readLight(under, kSize * 3 / 4, kSize * 5 / 8), 0.95F) << oblique;
        EXPECT_LT(readLight(under, kSize * 3 / 4, kSize / 8), 0.5F) << oblique;
        EXPECT_GT(readLight(under, kSize / 4, kSize / 8), 0.95F) << oblique;
    }

    // The disk of the sun over the closed clouds is a dozen pixels wide in this view and brighter than any image holds, so the least share that they let through would show it. The most steps end the march closest to the share where it stops.
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    graphics3d::Quality3D quality = renderer.getQuality();
    quality.clouds.steps = graphics3d::Quality3D::Clouds::kMaxSteps;
    renderer.setQuality(quality);
    camera.obliquePlane.reset();
    camera.fieldOfView = 0.05F;
    camera.lookAt(camera.position + math::Vec3::up(), math::Vec3::forward());
    const graphics::Image sunward = readScene();
    EXPECT_NEAR(readLight(sunward, kSize / 2, kSize / 2), readLight(sunward, kSize / 8, kSize / 8), 0.02F);

    camera.fieldOfView = math::Math::kPi * 0.5F;
    camera.position.y = 400.0F;
    camera.lookAt(camera.position + math::Vec3{0.0F, 0.0F, -1.0F});
    EXPECT_LT(readLight(readScene(), kSize * 3 / 4, kSize / 2), 0.5F);
}

// The fog lies in front of clouds with a body for the meters to them alone, so closed black clouds 300 meters overhead take a little under half of the light of a fog that hides the whole sky behind them, and none of it where the fog leaves the background as it is. A flat layer half as far, which hides them, takes the light of its own distance.
TEST_P(GpuRenderer3DTest, LaysTheFogInFrontOfCloudsWithABodyUpToTheirDistance) {
    if (!marchesClouds()) {
        GTEST_SKIP() << kNoCloudVolumes;
    }

    static_cast<void>(world->addLight({.intensity = 1.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
    options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 1.0F, .density = 200.0F, .height = 400.0F, .size = 100.0F, .color = math::Color::black(), .thickness = 400.0F, .erosion = 0.0F}};
    world->setEnvironment(lighting3d::Environment3D::create(options));
    lighting3d::Fog3D::Options mist{.color = math::Color::fromLinear({.r = 0.6F, .g = 0.0F, .b = 0.0F, .a = 1.0F}), .density = 0.002F};
    world->setFog(lighting3d::Fog3D::create(mist));
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.farPlane = 5000.0F;
    camera.position = {0.0F, 100.0F, 0.0F};
    camera.lookAt(camera.position + math::Vec3::up(), math::Vec3::forward());
    const float light = readScene().getPixel(kSize / 2, kSize / 2).getLinear().r;
    EXPECT_GT(light, 0.6F * (1.0F - std::exp(-0.6F)) - kLightTolerance);
    EXPECT_LT(light, 0.6F * (1.0F - std::exp(-0.8F)) + kLightTolerance);

    lighting3d::Environment3D::Options veiled = options;
    veiled.clouds[1] = lighting3d::Environment3D::CloudLayer{.coverage = 1.0F, .density = 200.0F, .height = 250.0F, .size = 100.0F, .color = math::Color::black()};
    world->setEnvironment(lighting3d::Environment3D::create(veiled));
    EXPECT_NEAR(readScene().getPixel(kSize / 2, kSize / 2).getLinear().r, 0.6F * (1.0F - std::exp(-0.3F)), 0.02F);

    world->setEnvironment(lighting3d::Environment3D::create(options));
    mist.backgroundOpacity = 0.0F;
    world->setFog(lighting3d::Fog3D::create(mist));
    EXPECT_LT(readScene().getPixel(kSize / 2, kSize / 2).getLinear().r, 0.05F);
}

// A blended surface between the eye and clouds with a body shows, and one behind them hides, though neither writes a depth that the clouds could read.
TEST_P(GpuRenderer3DTest, DrawsBlendedSurfacesBeforeAndBehindCloudsWithABody) {
    if (!marchesClouds()) {
        GTEST_SKIP() << kNoCloudVolumes;
    }

    static_cast<void>(world->addLight({.intensity = 8.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
    options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 1.0F, .density = 200.0F, .height = 300.0F, .size = 100.0F, .color = math::Color::black(), .thickness = 400.0F, .erosion = 0.0F}};
    world->setEnvironment(lighting3d::Environment3D::create(options));
    const graphics3d::Material3D pane = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = math::Color::white(), .alphaMode = graphics3d::Material3D::AlphaMode::Blend, .doubleSided = true});
    const math::Quat upright = math::Quat::identity();
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {pane}, .transform = math::Mat4::compose({-70.0F, 200.0F, -100.0F}, upright, {3.0F, 3.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {pane}, .transform = math::Mat4::compose({636.0F, 1000.0F, -900.0F}, upright, {27.0F, 27.0F, 1.0F})}));
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.fieldOfView = math::Math::kPi * 0.5F;
    camera.farPlane = 5000.0F;
    camera.position = {0.0F, 100.0F, 0.0F};
    camera.lookAt(camera.position + math::Vec3{0.0F, 1.0F, -1.0F});
    const graphics::Image seen = readScene();
    EXPECT_GT(readLight(seen, kSize / 4, kSize / 2), 0.95F);
    EXPECT_LT(readLight(seen, kSize * 3 / 4, kSize / 2), 0.5F);
}

// Clouds with a body come to rest in a view that holds still, and a camera that flew under them for half a second sees nearly what a camera sees that always stood there, since the clouds of the frames before follow it.
TEST_P(GpuRenderer3DTest, KeepsCloudsWithABodyInPlaceUnderACameraThatFlies) {
    if (!marchesClouds()) {
        GTEST_SKIP() << kNoCloudVolumes;
    }

    static_cast<void>(world->addLight({.intensity = 8.0F, .direction = math::Vec3{0.3F, -1.0F, -0.4F}.getNormalized()}));
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
    options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 0.5F, .density = 20.0F, .height = 300.0F, .size = 200.0F, .thickness = 300.0F}};
    world->setEnvironment(lighting3d::Environment3D::create(options));
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    // clang-format off
    const auto stand = [this](float along) {
        camera.position = {along, 2.0F, 0.0F};
        camera.lookAt(camera.position + math::Vec3{0.0F, 1.0F, -1.0F});
    };
    const auto measure = [](const graphics::Image& first, const graphics::Image& second) {
        float apart = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                apart += std::abs(first.getPixel(x, y).r - second.getPixel(x, y).r);
            }
        }
        return apart / static_cast<float>(kSize * kSize);
    };
    // clang-format on
    stand(150.0F);
    expectStillImage("Clouds with a body over a camera that holds still");
    const graphics::Image expected = readTarget(target);
    stand(0.0F);
    camera.cut();
    fixture->frames(kKeepFrames);
    const graphics::Image start = readTarget(target);
    constexpr int kSteps = 30;
    for (int step = 1; step <= kSteps; ++step) {
        stand(150.0F * static_cast<float>(step) / static_cast<float>(kSteps));
        fixture->frames(1);
    }
    const graphics::Image arrived = readTarget(target);
    EXPECT_GT(measure(start, expected), 0.02F) << "The clouds of both places look alike.";
    EXPECT_LT(measure(arrived, expected), measure(start, expected) * 0.25F);
}

// A closed layer of clouds hides the disk of the sun, and takes the warm light of a sun that sets, while clouds under a high sun stay white.
TEST_P(GpuRenderer3DTest, HidesTheSunBehindCloudsAndLightsThemByIt) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    camera.position = {0.0F, 2.0F, 0.0F};
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    std::array<float, 2> warmth{};
    const std::array<math::Vec2, 2> suns{{{40.0F, 2.0F}, {1.0F, 10.0F}}};
    for (std::size_t index = 0; index < suns.size(); ++index) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const float height = math::Math::radians(suns[index].x);
        const math::Vec3 toward{0.0F, std::sin(height), -std::cos(height)};
        static_cast<void>(world->addLight({.intensity = suns[index].y, .direction = -toward}));
        lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16};
        if (index == 0) {
            camera.fieldOfView = math::Math::radians(2.0F);
            camera.lookAt(camera.position + toward);
            world->setEnvironment(lighting3d::Environment3D::create(options));
            EXPECT_GT(readLight(readScene(), kSize / 2, kSize / 2), 0.99F);
            options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 1.0F, .density = 200.0F, .color = math::Color::black()}};
            world->setEnvironment(lighting3d::Environment3D::create(options));
            EXPECT_LT(readLight(readScene(), kSize / 2, kSize / 2), 0.5F);
        }

        options.clouds = {lighting3d::Environment3D::CloudLayer{.coverage = 1.0F, .density = 2.0F}};
        world->setEnvironment(lighting3d::Environment3D::create(options));
        camera.fieldOfView = math::Math::radians(10.0F);
        camera.lookAt(camera.position + math::Vec3{0.8F, 0.6F, 0.0F});
        const math::Color cloud = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
        warmth[index] = cloud.r / cloud.b;
    }
    EXPECT_GT(warmth[1], warmth[0] * 1.5F);
}

// The shadow of the clouds lies on the ground with their shapes and moves with their wind: after a second of a wind of 10 meters per second a camera 10 meters further sees the shadow that it saw before, and so does one whose world moved its origin.
TEST_P(GpuRenderer3DTest, MovesTheShadowOfTheCloudsWithTheirWind) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    const math::Quat flat = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi * 0.5F);
    addLit(makeWall(true), math::Mat4::compose({}, flat, {20.0F, 20.0F, 1.0F}));
    static_cast<void>(world->addLight({.intensity = 2.0F, .direction = {0.0F, -1.0F, 0.0F}}));
    const lighting3d::Environment3D::CloudLayer layer{.coverage = 0.5F, .height = 200.0F, .size = 20.0F, .wind = {10.0F, 0.0F}};
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .clouds = {layer}, .ambientIntensity = 0.0F, .reflectionIntensity = 0.0F, .resolution = 16}));
    world->setTimeScale(0.0F);
    // clang-format off
    const auto readGround = [this](double time, float along) {
        world->setTime(time);
        camera.position = {along, 40.0F, 0.0F};
        camera.lookAt({along, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
        return readScene();
    };
    const auto countChanges = [](const graphics::Image& first, const graphics::Image& second) {
        int changes = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                changes += std::abs(readLight(first, x, y) - readLight(second, x, y)) > 0.08F ? 1 : 0;
            }
        }
        return changes;
    };
    // clang-format on
    const graphics::Image still = readGround(0.0, 0.0F);
    EXPECT_GT(countChanges(still, readGround(1.0, 0.0F)), 100);
    EXPECT_LT(countChanges(still, readGround(1.0, 10.0F)), 20);

    static_cast<void>(readGround(0.0, 0.0F));
    world->setOrigin({5000.0, 0.0, 0.0});
    camera.shiftOrigin({5000.0, 0.0, 0.0});
    EXPECT_LT(countChanges(still, readScene()), 20);
}

// A surface over clouds with a body takes the whole light, one under them the shadow of all of them, and one in their middle half of that shadow.
TEST_P(GpuRenderer3DTest, DeepensTheShadowOfCloudsWithABodyTowardTheirBase) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    const math::Quat flat = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kPi * 0.5F);
    const lighting3d::Environment3D::CloudLayer layer{.coverage = 1.0F, .density = 10.0F, .height = 200.0F, .size = 200.0F, .thickness = 400.0F};
    const lighting3d::Environment3D environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .clouds = {layer}, .ambientIntensity = 0.0F, .reflectionIntensity = 0.0F, .resolution = 16});
    std::array<float, 3> light{};
    const std::array<float, 3> heights{100.0F, 400.0F, 700.0F};
    for (std::size_t index = 0; index < heights.size(); ++index) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setEnvironment(environment);
        static_cast<void>(world->addLight({.intensity = 2.0F, .direction = {0.0F, -1.0F, 0.0F}}));
        addLit(makeWall(true), math::Mat4::compose({0.0F, heights[index], 0.0F}, flat, {1.0F, 1.0F, 1.0F}));
        camera.position = {0.0F, heights[index] + 4.0F, 0.0F};
        camera.lookAt({0.0F, heights[index], 0.0F}, {0.0F, 0.0F, -1.0F});
        light[index] = readLight(readScene(), kSize / 2, kSize / 2);
    }

    EXPECT_LT(light[0], light[2] * 0.8F);
    EXPECT_NEAR(light[1], (light[0] + light[2]) * 0.5F, light[2] * 0.05F);
}

// A sky of six flat faces whose lower one is red lies on a ground 2 meters under the place it was seen from, so the red face covers a square of 4 meters on the ground: a camera over its middle sees red under it and one 4 meters aside sees the face beside it there, while a sky without a ground follows the camera.
TEST_P(GpuRenderer3DTest, LaysTheLowerHalfOfASkyOnTheGround) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    const graphics::Texture red = makeFlat({.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F});
    const graphics::Texture blue = makeFlat({.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Faces, .faces = {blue, blue, blue, red, blue, blue}, .resolution = 16};
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.fieldOfView = math::Math::kPi * 0.5F;
    const int middle = kSize / 2;
    for (const bool lies : {true, false}) {
        options.background.ground = lies ? std::optional(lighting3d::Environment3D::Ground{.radius = 40.0F, .height = 2.0F}) : std::nullopt;
        world->setEnvironment(lighting3d::Environment3D::create(options));
        for (const float aside : {0.0F, 4.0F}) {
            camera.position = {aside, 5.0F, 0.0F};
            camera.lookAt({aside, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
            const graphics::Image image = readScene();
            const bool stands = aside == 0.0F || !lies;
            EXPECT_NEAR(image.getPixel(middle, middle).getLinear().r, stands ? 1.0F : 0.0F, kLightTolerance) << lies << " " << aside;
            EXPECT_NEAR(image.getPixel(middle, middle).getLinear().b, stands ? 0.0F : 1.0F, kLightTolerance) << lies << " " << aside;
            if (lies && aside > 0.0F) {
                EXPECT_NEAR(image.getPixel(6, middle).getLinear().r, 1.0F, kLightTolerance);
            }
        }
    }
}

// A sky shader that gives each face of a cube the color of the debug sky shows the same background and gives a rough and a mirror ball the same light, besides the disk of the sun, which it draws behind the surfaces alone. A change of a value reaches the background and the light until both match an environment that started with it.
TEST_P(GpuRenderer3DTest, ShowsAndLightsTheWorldByTheSkyOfAShader) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    std::array<float, 24> colors{};
    for (std::size_t face = 0; face < lighting3d::Environment3D::kDebugColors.size(); ++face) {
        const math::Color color = math::Color::fromHex(lighting3d::Environment3D::kDebugColors[face]).getLinear();
        std::ranges::copy(std::array<float, 4>{color.r, color.g, color.b, 1.0F}, colors.begin() + static_cast<std::ptrdiff_t>(face * 4));
    }

    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getSkyFacesShader());
    const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3{0.3F, 1.0F, 0.1F}.getNormalized(), 0.7F);
    // clang-format off
    const auto makeSky = [&](float brightness) {
        lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Shader, .shader = shader, .rotation = turned});
        sky.set("face_colors", colors);
        sky.set("brightness", std::array<float, 4>{brightness, 0.0F, 0.0F, 0.0F});
        return sky;
    };
    // clang-format on

    const graphics3d::Mesh3D ball = makeSphere(1.0F);
    static_cast<void>(world->add({.mesh = ball, .materials = {graphics3d::Material3D::create({.roughness = 1.0F})}, .transform = math::Mat4::compose({-1.1F, -0.8F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = ball, .materials = {graphics3d::Material3D::create({.metallic = 1.0F, .roughness = 0.0F})}, .transform = math::Mat4::compose({1.1F, -0.8F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    camera.position = {0.0F, 0.0F, 5.0F};
    camera.clear = graphics3d::Camera3D::Clear::Environment;

    // The sun stands over the balls, a disk of about five pixels.
    constexpr float kEdge = 0.05F;
    const math::Vec3 toward = math::Vec3{0.0F, 0.35F, -1.0F}.getNormalized();
    static_cast<void>(world->addLight({.intensity = 0.2F, .direction = toward * -1.0F, .sourceAngle = kEdge * 2.0F}));

    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Debug, .rotation = turned}));
    const graphics::Image expected = readScene();
    lighting3d::Environment3D sky = makeSky(1.0F);
    world->setEnvironment(sky);
    const graphics::Image actual = readScene();

    // The edges between the faces are sharp in the shader and one texel wide in the cube of the debug sky, so the pixels along them may differ.
    int white = 0;
    int different = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const math::Color shown = actual.getPixel(x, y);
            const math::Color wanted = expected.getPixel(x, y);
            const bool disk = std::min({shown.r, shown.g, shown.b}) > 0.99F;
            white += disk ? 1 : 0;
            different += !disk && std::max({std::abs(shown.r - wanted.r), std::abs(shown.g - wanted.g), std::abs(shown.b - wanted.b)}) > 0.03F ? 1 : 0;
        }
    }
    EXPECT_GT(white, 4);
    EXPECT_LT(white, 100);
    EXPECT_LT(different, kSize * 3);

    sky.set("brightness", std::array<float, 4>{0.25F, 0.0F, 0.0F, 0.0F});
    const graphics::Image followed = readScene({}, 40);
    world->setEnvironment(makeSky(0.25F));
    const test::ImageComparison::Result late = test::ImageComparison::compare(followed, readScene(), 3);
    EXPECT_EQ(late.differing, 0) << "The largest difference is " << late.largest << ".";
}

// A sky that its shader spins shows the same picture to a camera that turns with it, so its bars stay as sharp under temporal antialiasing as those of a sky that stands still. A history that misses the motion averages the bars with what lies between them, while it would lose too little of one lone edge, whose neighborhood clips most of the smear away.
TEST_P(GpuRenderer3DTest, KeepsTheSkyOfAShaderSharpWhileItSpinsUnderTemporalAntialiasing) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    // White bars about 2 pixels wide stand about 8 pixels apart and turn by about 2 pixels in each frame.
    constexpr float kSpin = 1.5F;
    std::array<float, 24> colors{};
    colors.fill(1.0F);
    lighting3d::Environment3D sky = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Shader, .shader = graphics::Shader::parse(core::EmbeddedFiles::getSkyFacesShader()), .resolution = 16});
    sky.set("face_colors", colors);
    sky.set("brightness", std::array<float, 4>{1.0F, 0.0F, 0.0F, 0.0F});
    sky.set("spin", std::array<float, 1>{kSpin});
    sky.set("bars", std::array<float, 1>{72.0F});
    world->setEnvironment(sky);
    camera.fieldOfView = math::Math::radians(40.0F);
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.samples = 1;

    // The steps of the light along the rows, squared so that a bar that smears over its neighbors counts for less.
    // clang-format off
    const auto measureBars = [this] {
        static_cast<void>(measureSparks([this](float) {
            camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(world->getTime()) * kSpin);
            return camera;
        }));

        const graphics::Image image = readTarget(target);
        float steps = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 1; x < kSize; ++x) {
                const float step = readLight(image, x, y) - readLight(image, x - 1, y);
                steps += step * step;
            }
        }
        return steps;
    };
    // clang-format on

    world->setTimeScale(0.0F);
    const float still = measureBars();
    ASSERT_GT(still, 0.0F);

    const double before = world->getTime();
    world->setTimeScale(1.0F);
    const float spinning = measureBars();
    ASSERT_GT(world->getTime(), before);
    expectSharp(spinning, still);
}

// The night shows stars, which turn with the rotation of the environment and which a sky without stars leaves out, while a sun over the horizon hides them.
TEST_P(GpuRenderer3DTest, ShowsTheStarsOfTheNightAlone) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    camera.position = {0.0F, 2.0F, 0.0F};
    camera.fieldOfView = math::Math::radians(40.0F);
    camera.lookAt(camera.position + math::Vec3{0.0F, 1.0F, -1.0F});
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    const graphics3d::LightInstance3D sun = world->addLight({.intensity = 1.0F, .direction = {0.0F, 0.5F, 1.0F}});
    // clang-format off
    const auto readSky = [this](float stars, const math::Quat& rotation) {
        world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .starIntensity = stars, .rotation = rotation, .resolution = 16}));
        return readScene();
    };
    // The pixels that differ clearly between two skies.
    const auto countChanges = [](const graphics::Image& first, const graphics::Image& second) {
        int changes = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                changes += std::abs(readLight(first, x, y) - readLight(second, x, y)) > 0.02F ? 1 : 0;
            }
        }
        return changes;
    };
    // clang-format on

    const graphics::Image night = readSky(1.0F, math::Quat::identity());
    EXPECT_GT(countChanges(night, readSky(0.0F, math::Quat::identity())), 20);
    EXPECT_GT(countChanges(night, readSky(1.0F, math::Quat::fromAxisAngle(math::Vec3::up(), 0.2F))), 20);

    lighting3d::Light3D risen = world->getLight(sun);
    risen.direction = {0.0F, -0.5F, 1.0F};
    world->setLight(sun, risen);
    EXPECT_EQ(countChanges(readSky(1.0F, math::Quat::identity()), readSky(0.0F, math::Quat::identity())), 0);
}

// The stars stay as sharp under temporal antialiasing while the camera turns below them, or the sky above it, by more than two pixels in each frame as they are once both stand still, since the history follows where each star was. A history that stays in its pixel loses nearly all of their light.
TEST_P(GpuRenderer3DTest, KeepsTheStarsSharpWhileTheViewTurnsUnderTemporalAntialiasing) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    camera.position = {0.0F, 2.0F, 0.0F};
    camera.fieldOfView = math::Math::radians(40.0F);
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.samples = 1;
    static_cast<void>(world->addLight({.intensity = 1.0F, .direction = {0.0F, 0.5F, 1.0F}}));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16}));

    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::right(), 0.8F);
    const float still = measureSparks([this](float) { return camera; });
    ASSERT_GT(still, 0.0F);

    constexpr float kTurn = 0.025F;
    // clang-format off
    expectSharp(measureSparks([this](float left) {
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::right(), 0.8F + left * kTurn);
        return camera;
    }), still);
    expectSharp(measureSparks([this](float left) {
        world->setEnvironmentRotation(math::Quat::fromAxisAngle(math::Vec3::right(), left * kTurn));
        return camera;
    }), still);
    // clang-format on
}

// The stars that a mirror shows shift with the eye that looks into it, and they stay as sharp there under temporal antialiasing as those of the sky itself.
TEST_P(GpuRenderer3DTest, KeepsTheStarsOfAMirrorSharpWhileTheEyeMovesUnderTemporalAntialiasing) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.samples = 1;
    static_cast<void>(world->addLight({.intensity = 1.0F, .direction = {0.0F, 0.5F, 1.0F}}));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 16}));

    // The mirror stands 4 meters in front of the eye and from its height up, so it shows the sky behind the eye from the horizon up.
    const graphics3d::Camera3D::Screen mirror{.lowerLeft = {-1.5F, 0.0F, 0.0F}, .lowerRight = {1.5F, 0.0F, 0.0F}, .upperLeft = {-1.5F, 3.0F, 0.0F}};
    // clang-format off
    const auto lookInto = [this, &mirror](float aside) {
        camera.position = {aside, 0.0F, 4.0F};
        camera.lookAt({aside, 1.5F, 0.0F});
        return graphics3d::PlanarCamera3D::reflect(camera, mirror).value();
    };
    // clang-format on

    const float still = measureSparks([&lookInto](float) { return lookInto(0.0F); });
    ASSERT_GT(still, 0.0F);
    expectSharp(measureSparks([&lookInto](float left) { return lookInto(left * 0.12F); }), still);
}

// The dots of a pavement that a sky lays on the ground pass under a camera that moves aside by more than two pixels in each frame, and stay as sharp under temporal antialiasing as under one that stands still.
TEST_P(GpuRenderer3DTest, KeepsTheGroundOfASkySharpWhileTheCameraMovesUnderTemporalAntialiasing) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    constexpr int kSide = 128;
    graphics::Image dots(kSide, kSide, math::Color::black());
    for (int y = 4; y < kSide; y += 8) {
        for (int x = 4; x < kSide; x += 8) {
            dots.setPixel(x, y, math::Color::white());
        }
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture pavement = graphics.createTexture(dots, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const graphics::Texture dark = graphics.createTexture(graphics::Image(kSide, kSide, math::Color::black()), {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    lighting3d::Environment3D::Options options{.sky = lighting3d::Environment3D::Sky::Faces, .faces = {dark, dark, dark, pavement, dark, dark}, .resolution = kSide};
    options.background.ground = lighting3d::Environment3D::Ground{.radius = 40.0F, .height = 2.0F};
    world->setEnvironment(lighting3d::Environment3D::create(options));
    camera.fieldOfView = math::Math::radians(40.0F);
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    camera.samples = 1;
    // clang-format off
    const auto lookDown = [this](float aside) {
        camera.position = {aside, 3.0F, 0.0F};
        camera.lookAt({aside, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
        return camera;
    };
    // clang-format on

    const float still = measureSparks([&lookDown](float) { return lookDown(0.0F); });
    ASSERT_GT(still, 0.0F);
    expectSharp(measureSparks([&lookDown](float left) { return lookDown(left * 0.08F); }), still);
}

// A sun that sank a little in each frame leaves the surfaces and their reflections in the light that a world whose sun always stood there gives them, once the bakes that follow it came to their end.
TEST_P(GpuRenderer3DTest, LightsAWorldWhoseSunMovedAsOneWhoseSunStoodThere) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    camera.position = {0.0F, 2.0F, 4.0F};
    camera.lookAt({0.0F, 0.5F, 0.0F});
    camera.clear = graphics3d::Camera3D::Clear::Environment;
    const std::array<float, 2> heights{math::Math::radians(50.0F), math::Math::radians(6.0F)};
    // clang-format off
    const auto makeSun = [](float height) {
        return lighting3d::Light3D{.intensity = 6.0F, .direction = {0.0F, -std::sin(height), std::cos(height)}};
    };
    // clang-format on
    std::array<graphics3d::LightInstance3D, 2> suns;
    std::array<std::shared_ptr<graphics3d::RenderWorld3D>, 2> worlds;
    for (std::size_t index = 0; index < worlds.size(); ++index) {
        worlds[index] = std::make_shared<graphics3d::RenderWorld3D>();
        worlds[index]->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .resolution = 64}));
        suns[index] = worlds[index]->addLight(makeSun(heights[index]));
        static_cast<void>(worlds[index]->add({.mesh = makeWall(true), .materials = {graphics3d::Material3D::create({.baseColor = math::Color::white(), .metallic = 0.5F, .roughness = 0.3F})}}));
    }

    world = worlds[0];
    const graphics::Image high = readScene();
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    static_cast<void>(drawScene({}, std::nullopt));
    constexpr int kSteps = 22;
    for (int step = 1; step <= kSteps; ++step) {
        worlds[0]->setLight(suns[0], makeSun(std::lerp(heights[0], heights[1], static_cast<float>(step) / static_cast<float>(kSteps))));
        fixture->frames(1);
    }
    ASSERT_TRUE(fixture->frameUntil([&renderer] { return renderer.isSettling(); })) << "The light of the sky never followed the sun.";
    ASSERT_TRUE(fixture->frameUntil([&renderer] { return !renderer.isSettling(); })) << "The light of the sky never came to rest.";
    const graphics::Image moved = readTarget(target);

    world = worlds[1];
    expectSameImage(moved, readScene());
    EXPECT_LT(readLight(moved, kSize / 2, kSize / 2), readLight(high, kSize / 2, kSize / 2));
}

// The air of an atmosphere lies over a far surface: it scatters the light of a sun overhead toward the eye by the phase of its gas or of its haze and takes the same light from the surface, and a material without fog, and an atmosphere that leaves its surfaces clear, keep the color of the surface.
TEST_P(GpuRenderer3DTest, LaysTheAirOfAnAtmosphereOverFarSurfaces) {
    if (!bakesEnvironments()) {
        GTEST_SKIP() << kNoEnvironments;
    }

    using Atmosphere = lighting3d::Environment3D::Atmosphere;
    constexpr float kSun = 8.0F;
    constexpr float kDensity = 1e-4F;
    constexpr float kFall = 1200.0F;
    constexpr float kMeters = 8000.0F;
    constexpr math::Vec3 kNone{};
    constexpr math::Vec3 kEven{kDensity, kDensity, kDensity};
    const Atmosphere gas{.hazeDensity = 0.0F, .ozoneDensity = 0.0F, .airScattering = kEven, .airHeight = kFall};
    const Atmosphere haze{.airDensity = 0.0F, .ozoneDensity = 0.0F, .hazeScattering = kEven, .hazeAbsorption = kNone, .hazeHeight = kFall, .hazeAnisotropy = 0.0F};
    static_cast<void>(world->addLight({.intensity = kSun, .direction = {0.0F, -1.0F, 0.0F}}));
    const graphics3d::Mesh3D wall = makeWall(false);
    const math::Mat4 place = math::Mat4::compose({0.0F, 0.0F, 4.0F - kMeters}, math::Quat::identity(), {1000.0F, 1000.0F, 1.0F});
    const auto addWall = [this, &wall, &place](bool fog) { return world->add({.mesh = wall, .materials = {graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit, .baseColor = {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F}, .fog = fog})}, .transform = place}); };
    graphics3d::MeshInstance3D instance = addWall(true);
    camera.farPlane = kMeters * 2.0F;
    camera.fieldOfView = math::Math::radians(1.0F);

    const float arriving = kSun * std::exp(-kDensity * kFall);
    const float passes = std::exp(-kDensity * kMeters);
    for (const auto& [atmosphere, phase] : {std::pair{gas, 3.0F / (16.0F * math::Math::kPi)}, std::pair{haze, 1.0F / (4.0F * math::Math::kPi)}}) {
        world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .atmosphere = atmosphere, .ambient = lighting3d::Environment3D::Ambient::Color, .ambientColor = math::Color::black(), .resolution = 16}));
        const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
        const float scattered = arriving * phase * (1.0F - passes);
        EXPECT_NEAR(seen.r, scattered, kLightTolerance);
        EXPECT_NEAR(seen.g, scattered, kLightTolerance);
        EXPECT_NEAR(seen.b, scattered + passes, kLightTolerance);
    }

    // The light of the sky around the air adds to that of the sun, whatever share of it the surfaces take as ambient light.
    std::array<math::Color, 2> around;
    for (const std::size_t index : {0U, 1U}) {
        world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .atmosphere = haze, .ambientIntensity = static_cast<float>(index), .resolution = 16}));
        around[index] = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
    }
    EXPECT_GT(around[0].r, arriving * (1.0F - passes) / (4.0F * math::Math::kPi) + kLightTolerance);
    EXPECT_NEAR(around[0].r, around[1].r, kLightTolerance);

    world->remove(instance);
    instance = addWall(false);
    expectColor(readScene(), kSize / 2, kSize / 2, {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});

    world->remove(instance);
    static_cast<void>(addWall(true));
    Atmosphere clear = haze;
    clear.aerialPerspective = false;
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .atmosphere = clear, .resolution = 16}));
    expectColor(readScene(), kSize / 2, kSize / 2, {.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F});
}

// Two splats of half opacity blend from the farthest to the nearest whichever comes first in the data and from both sides, in the color space of their cloud, before the cloud covers what lies behind it in linear light.
TEST_P(GpuRenderer3DTest, BlendsTheSplatsOfACloudInItsColorSpaceFromTheFarthestToTheNearest) {
    if (!holdsSplats()) {
        GTEST_SKIP() << kNoSplats;
    }

    for (const graphics3d::SplatData3D::ColorSpace colorSpace : {graphics3d::SplatData3D::ColorSpace::Srgb, graphics3d::SplatData3D::ColorSpace::Linear}) {
        SCOPED_TRACE(core::EnumNames<graphics3d::SplatData3D::ColorSpace>::name(colorSpace));
        world = std::make_shared<graphics3d::RenderWorld3D>();
        graphics3d::SplatData3D data;
        data.colorSpace = colorSpace;
        addSplat(data, {0.0F, 0.0F, 0.5F}, 1.0F, {0.0F, 1.0F, 0.0F}, 0.5F);
        addSplat(data, {0.0F, 0.0F, -0.5F}, 1.0F, {1.0F, 0.0F, 0.0F}, 0.5F);
        addCloud(data);

        // The nearest splat gives half of the color and the farthest a quarter, so the cloud covers three quarters of the black behind it.
        const bool display = colorSpace == graphics3d::SplatData3D::ColorSpace::Srgb;
        const float nearest = (display ? math::Color{.r = 2.0F / 3.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}.getLinear().r : 2.0F / 3.0F) * 0.75F;
        const float farthest = (display ? math::Color{.r = 1.0F / 3.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F}.getLinear().r : 1.0F / 3.0F) * 0.75F;
        for (const float side : {1.0F, -1.0F}) {
            camera.position = {0.0F, 0.0F, 4.0F * side};
            camera.lookAt({0.0F, 0.0F, 0.0F});
            const math::Color expected = math::Color::fromLinear({.r = side > 0.0F ? farthest : nearest, .g = side > 0.0F ? nearest : farthest, .b = 0.0F, .a = 1.0F});
            expectColor(readScene(), kSize / 2, kSize / 2, expected);
        }
    }
}

// Two splats alike whose red changes with the side they are seen from show one color on both sides of an orthographic view, whose rays run parallel.
TEST_P(GpuRenderer3DTest, ShowsTheSplatsOfAnOrthographicViewInTheColorOfItsRays) {
    if (!holdsSplats()) {
        GTEST_SKIP() << kNoSplats;
    }

    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    camera.position = {0.0F, 0.0F, 2.0F};
    camera.lookAt({});

    // The last coefficient of the first degree grows along x, so a splat at the left and one at the right of a camera that saw from one point would differ by it.
    const math::Vec3 none{};
    graphics3d::SplatData3D data;
    data.degree = 1;
    for (const float x : {-1.0F, 1.0F}) {
        addSplat(data, {x, 0.0F, 0.0F}, 0.5F, {0.5F, 0.25F, 0.25F}, 1.0F);
        data.harmonics.insert(data.harmonics.end(), {none, none, math::Vec3{1.0F, 0.0F, 0.0F}});
    }
    addCloud(data);

    const graphics::Image image = readScene();
    for (const int x : {kSize / 4, kSize * 3 / 4}) {
        expectColor(image, x, kSize / 2, {.r = 0.5F, .g = 0.25F, .b = 0.25F, .a = 1.0F});
    }
}

// A splat takes the fog in front of its center as light, in the color space of its cloud, and a cloud whose material takes no fog keeps its color.
TEST_P(GpuRenderer3DTest, CoversTheSplatsOfACloudWithTheFogOfTheView) {
    if (!holdsSplats()) {
        GTEST_SKIP() << kNoSplats;
    }

    const float kept = std::exp(-1.0F);
    camera.position = {0.0F, 0.0F, 4.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    for (const graphics3d::SplatData3D::ColorSpace colorSpace : {graphics3d::SplatData3D::ColorSpace::Srgb, graphics3d::SplatData3D::ColorSpace::Linear}) {
        SCOPED_TRACE(core::EnumNames<graphics3d::SplatData3D::ColorSpace>::name(colorSpace));
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->setFog(lighting3d::Fog3D::create({.color = math::Color::fromLinear({.r = 0.0F, .g = 0.5F, .b = 0.0F, .a = 1.0F}), .density = 0.25F, .backgroundOpacity = 0.0F}));
        graphics3d::SplatData3D data;
        data.colorSpace = colorSpace;
        addSplat(data, {0.0F, 0.0F, 0.0F}, 1.0F, {1.0F, 0.0F, 0.0F}, 1.0F);
        const graphics3d::Splats3D cloud = graphics3d::Splats3D::create(fixture->engine().getGraphics(), data);
        graphics3d::Material3D material = cloud.getMaterial();
        world->setSplats(world->add({.mesh = cloud.getMesh(), .materials = {material}}), cloud);
        expectColor(readScene(), kSize / 2, kSize / 2, math::Color::fromLinear({.r = kept, .g = 0.5F * (1.0F - kept), .b = 0.0F, .a = 1.0F}));

        material.setOption<&graphics3d::Material3D::Options::fog>(false);
        expectColor(readScene(), kSize / 2, kSize / 2, math::Color{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F});
    }
}

// An opaque surface hides the splats behind it and shows behind those in front of it.
TEST_P(GpuRenderer3DTest, HidesTheSplatsBehindSurfaces) {
    if (!holdsSplats()) {
        GTEST_SKIP() << kNoSplats;
    }

    const math::Color blue = math::Color::fromHex(0xFF0000FFU);
    const math::Vec3 hidden{-1.2F, 0.0F, -1.0F};
    addAt(makeWall(false), 0.0F, blue);
    graphics3d::SplatData3D data;
    constexpr float kScale = 0.2F;
    const math::Vec3 shown{0.0F, 0.0F, 1.0F};
    addSplat(data, shown, kScale, {1.0F, 0.0F, 0.0F}, 1.0F);
    addSplat(data, hidden, 0.1F, {0.0F, 1.0F, 0.0F}, 1.0F);
    addCloud(data);
    const graphics::Image image = readScene();

    const math::Vec3 pixel = camera.project(hidden, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    // The center of the pixel lies half a pixel from the center of the splat along both axes, so the gaussian lets a little of the light of the wall through there.
    const float pixelSize = 2.0F * (camera.position.z - shown.z) * std::tan(camera.fieldOfView * 0.5F) / static_cast<float>(kSize);
    const float offset = 0.5F * pixelSize / kScale;
    const float through = 1.0F - std::exp(-offset * offset);
    expectColor(image, kSize / 2, kSize / 2, math::Color::fromLinear({.r = 1.0F - through, .g = 0.0F, .b = through, .a = 1.0F}));
    expectColor(image, static_cast<int>(pixel.x), static_cast<int>(pixel.y), blue);
    expectColor(image, 1, 1, blue);
}

// A cloud of thousands of splats out of order, several blocks of the sort of the GPU, draws the colors that blending them by their distance on the CPU gives, from the front and from behind.
TEST_P(GpuRenderer3DTest, SortsThousandsOfSplatsByTheirDistance) {
    if (!holdsSplats()) {
        GTEST_SKIP() << kNoSplats;
    }

    // One splat in ten lies on the axis of the camera, each thin enough that hundreds of them reach the pixel in its middle, and the others lie beside it and outside the view, where the sort leaves them out.
    static constexpr std::size_t kCount = 6000;
    static constexpr std::size_t kStep = 1789;
    static constexpr std::size_t kOnAxis = 10;
    static constexpr float kOpacity = 0.02F;
    // clang-format off
    const auto getColor = [](std::size_t place) {
        const float share = static_cast<float>(place) / static_cast<float>(kCount);
        return math::Vec3{share, 1.0F - share, share < 0.5F ? 1.0F : 0.0F};
    };
    // clang-format on
    graphics3d::SplatData3D data;
    for (std::size_t index = 0; index < kCount; ++index) {
        const std::size_t place = index * kStep % kCount;
        const float z = 4.0F * static_cast<float>(place) / static_cast<float>(kCount) - 2.0F;
        const bool onAxis = place % kOnAxis == 0;
        const float beside = place % 3 == 0 ? 1.2F : 60.0F;
        addSplat(data, {onAxis ? 0.0F : beside, 0.0F, z}, onAxis ? 1.0F : 0.01F, getColor(place), kOpacity);
    }

    addCloud(data);
    for (const bool front : {true, false}) {
        SCOPED_TRACE(front ? "From the front" : "From behind");
        math::Vec3 blended;
        float alpha = 0.0F;
        for (std::size_t step = 0; step < kCount; step += kOnAxis) {
            const std::size_t place = front ? step : kCount - kOnAxis - step;
            blended = blended * (1.0F - kOpacity) + getColor(place) * kOpacity;
            alpha = alpha * (1.0F - kOpacity) + kOpacity;
        }

        camera.position = {0.0F, 0.0F, front ? 4.0F : -4.0F};
        camera.lookAt({0.0F, 0.0F, 0.0F});
        expectColor(readScene(), kSize / 2, kSize / 2, {.r = blended.x / alpha, .g = blended.y / alpha, .b = blended.z / alpha, .a = 1.0F});
    }
}

// The four colors of a picture tell how it lies on the screen: a sprite that turned away shows its back, while one that faces the camera shows its picture upright from every side, leans as its transform leans to the side and mirrors with a negative scale.
TEST_P(GpuRenderer3DTest, FacesTheCameraWithSprites) {
    using Mode = graphics3d::Billboard3D::Mode;
    using Corners = std::array<math::Color, 4>;
    constexpr math::Color kRed{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    constexpr math::Color kGreen{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    constexpr math::Color kBlue{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F};
    constexpr math::Color kYellow{.r = 1.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    graphics::Image picture(2, 2);
    picture.setPixel(0, 0, kRed);
    picture.setPixel(1, 0, kGreen);
    picture.setPixel(0, 1, kBlue);
    picture.setPixel(1, 1, kYellow);
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(picture, {.filter = graphics::Texture::Filter::Nearest});

    // Reads the middles of the top left, top right, bottom left and bottom right quarters of a sprite 2 meters wide and tall.
    // clang-format off
    const auto expectCorners = [&](Mode mode, const math::Quat& rotation, math::Vec3 scale, const Corners& expected) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createSprite({.texture = texture, .size = {200.0F, 200.0F}, .billboard = {.mode = mode}, .transform = math::Mat4::compose({}, rotation, scale)}));
        const graphics::Image image = readScene();
        for (std::size_t corner = 0; corner < expected.size(); ++corner) {
            SCOPED_TRACE(std::format("mode {}, corner {}", core::EnumNames<Mode>::name(mode), corner));
            expectColor(image, kSize / 2 + (corner % 2 == 0 ? -7 : 7), kSize / 2 + (corner < 2 ? -7 : 7), expected[corner]);
        }
    };
    // clang-format on
    const math::Quat still = math::Quat::identity();
    const math::Quat away = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi);
    const math::Quat aside = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi * 0.5F);
    const math::Quat lean = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi * 0.5F);
    const math::Quat awayAndDown = away * math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, 0.5F);
    constexpr math::Vec3 kWhole{1.0F, 1.0F, 1.0F};
    constexpr math::Vec3 kMirrored{-1.0F, 1.0F, 1.0F};
    const Corners upright{kRed, kGreen, kBlue, kYellow};
    const Corners mirrored{kGreen, kRed, kYellow, kBlue};
    expectCorners(Mode::None, still, kWhole, upright);
    expectCorners(Mode::None, still, kMirrored, mirrored);
    expectCorners(Mode::None, aside, kWhole, {math::Color::black(), math::Color::black(), math::Color::black(), math::Color::black()});
    for (const Mode mode : {Mode::Spherical, Mode::Cylindrical}) {
        expectCorners(mode, still, kWhole, upright);
        expectCorners(mode, away, kWhole, upright);
        expectCorners(mode, aside, kWhole, upright);
        expectCorners(mode, still, kMirrored, mirrored);
    }

    expectCorners(Mode::Spherical, awayAndDown, kWhole, upright);
    expectCorners(Mode::Spherical, lean, kWhole, {kGreen, kYellow, kRed, kBlue});
}

// Upright sprites far to both sides of an orthographic view show their whole width, since its rays run parallel and no sprite turns toward the place of the camera.
TEST_P(GpuRenderer3DTest, ShowsUprightSpritesWholeAcrossAnOrthographicView) {
    constexpr int kMeter = kSize / 16;
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 16.0F;
    const graphics::Texture white = fixture->engine().getGraphics().createTexture(graphics::Image(2, 2, math::Color::white()), {.filter = graphics::Texture::Filter::Nearest});
    for (const float x : {-6.0F, 6.0F}) {
        world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createSprite({.texture = white, .size = {200.0F, 200.0F}, .billboard = {.mode = graphics3d::Billboard3D::Mode::Cylindrical}, .transform = math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    const graphics::Image image = readScene();
    std::array<int, 2> covered{};
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            covered[x < kSize / 2 ? 0 : 1] += readLight(image, x, y) > 0.5F ? 1 : 0;
        }
    }

    EXPECT_EQ(covered, (std::array{4 * kMeter * kMeter, 4 * kMeter * kMeter}));
}

// A panel of the world shows its GUI upright with the colors of its theme, flat and bent around the viewer, and multiplies them by its own color.
TEST_P(GpuRenderer3DTest, ShowsAGuiOnAPanel) {
    ui::Ui& ui = fixture->engine().getService<ui::Ui>();
    // clang-format off
    const std::shared_ptr<ui::Gui> gui = ui.createGui(core::Json::parse(R"({"kind": "column", "gap": 0, "style": {"metrics": {"panelRadius": 0}}, "children": [
        {"kind": "row", "gap": 0, "children": [{"kind": "panel", "width": 100, "height": 100, "style": {"colors": {"panel": "#FF0000"}}}, {"kind": "panel", "width": 100, "height": 100, "style": {"colors": {"panel": "#00FF00"}}}]},
        {"kind": "row", "gap": 0, "children": [{"kind": "panel", "width": 100, "height": 100, "style": {"colors": {"panel": "#0000FF"}}}, {"kind": "panel", "width": 100, "height": 100, "style": {"colors": {"panel": "#FFFF00"}}}]}
    ]})"));
    // clang-format on
    const std::shared_ptr<graphics3d::GuiPanel3D> panel = fixture->engine().getService<graphics3d::Graphics3DPlugin>().createGuiPanel({.size = {2.0F, 2.0F}, .unitsPerMeter = 100.0F});
    world->addPart(panel);
    ui.mount(gui, {.surface = panel->getSurface().get()});

    constexpr std::array<std::uint32_t, 4> kQuarters{0xFFFF0000U, 0xFF00FF00U, 0xFF0000FFU, 0xFFFFFF00U};
    for (const auto& [curveRadius, brightness] : {std::pair{0.0F, 1.0F}, std::pair{1.5F, 1.0F}, std::pair{-1.5F, 0.5F}}) {
        SCOPED_TRACE(std::format("curve radius {}", curveRadius));
        graphics3d::GuiPanel3D::Options options = panel->getOptions();
        options.curveRadius = curveRadius;
        options.color = {.r = brightness, .g = brightness, .b = brightness, .a = 1.0F};
        panel->setOptions(options);
        const graphics::Image image = readScene({}, 6);
        for (std::size_t quarter = 0; quarter < kQuarters.size(); ++quarter) {
            SCOPED_TRACE(std::format("quarter {}", quarter));
            const math::Color drawn = image.getPixel(kSize / 2 + (quarter % 2 == 0 ? -7 : 7), kSize / 2 + (quarter < 2 ? -7 : 7));
            const math::Color full = math::Color::fromHex(kQuarters[quarter]);
            EXPECT_EQ(drawn.r > 0.4F, full.r > 0.5F);
            EXPECT_EQ(drawn.g > 0.4F, full.g > 0.5F);
            EXPECT_EQ(drawn.b > 0.4F, full.b > 0.5F);
            if (brightness == 1.0F) {
                expectColor(image, kSize / 2 + (quarter % 2 == 0 ? -7 : 7), kSize / 2 + (quarter < 2 ? -7 : 7), full);
            }
        }
    }
}

// A sprite that the lights reach shows its lit side toward the camera and the light beside it, however it turned and whether its transform mirrors it.
TEST_P(GpuRenderer3DTest, LightsTheSideOfASpriteThatTheCameraSees) {
    using Mode = graphics3d::Billboard3D::Mode;
    for (const Mode mode : {Mode::None, Mode::Spherical, Mode::Cylindrical}) {
        for (const float turn : {0.0F, math::Math::kPi}) {
            for (const float side : {1.0F, -1.0F}) {
                SCOPED_TRACE(std::format("mode {}, turn {}, side {}", core::EnumNames<Mode>::name(mode), turn, side));
                const math::Mat4 transform = math::Mat4::compose({}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, turn), {side, 1.0F, 1.0F});
                world = std::make_shared<graphics3d::RenderWorld3D>();
                world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createSprite({.texture = makeFlat(kGray), .size = {200.0F, 200.0F}, .billboard = {.mode = mode, .lit = true}, .transform = transform}));
                static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {0.0F, 0.0F, -1.0F}}));
                EXPECT_GT(readLight(readScene(), kSize / 2, kSize / 2), 0.1F);
            }
        }
    }
}

// A text of a screen size covers as many pixels from near as from far, and one in meters covers a quarter of them from twice as far.
TEST_P(GpuRenderer3DTest, KeepsTheSizeOfTextOnTheScreen) {
    // clang-format off
    const auto countLit = [&](bool screenSize, float distance) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        const float size = screenSize ? 40.0F : 150.0F;
        world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createText({.text = "H", .style = {.size = size}, .billboard = {.mode = graphics3d::Billboard3D::Mode::Spherical, .screenSize = screenSize}}));
        camera.position = {0.0F, 0.0F, distance};
        const graphics::Image image = readScene();
        int count = 0;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                count += image.getPixel(x, y).g > 0.5F ? 1 : 0;
            }
        }

        return static_cast<float>(count);
    };
    // clang-format on
    const float close = countLit(true, 3.0F);
    EXPECT_GT(close, 100.0F);
    EXPECT_NEAR(countLit(true, 12.0F), close, close * 0.1F);

    const float wide = countLit(false, 2.0F);
    EXPECT_GT(wide, 100.0F);
    EXPECT_NEAR(countLit(false, 4.0F), wide * 0.25F, wide * 0.08F);
}

// Lines and points light as much of the screen as their shapes cover, at any angle: the joints and the caps add what their kind adds and no pixel of a translucent joint blends twice, the dashes leave their gaps out, and the edges lose or add nothing where they fade.
TEST_P(GpuRenderer3DTest, CoversTheAreaOfLinesAndPoints) {
    using Join = graphics3d::Lines3D::Join;
    using Cap = graphics3d::Lines3D::Cap;
    using Shape = graphics3d::Points3D::Shape;

    // The orthographic view spans one meter in each pixel.
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = static_cast<float>(kSize);
    graphics3d::Graphics3DPlugin& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();

    // clang-format off
    const auto readArea = [&](std::shared_ptr<graphics3d::RenderWorld3D::Part> part) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->addPart(std::move(part));
        const graphics::Image image = readScene();
        float area = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                area += readLight(image, x, y);
            }
        }

        return area;
    };
    // clang-format on
    const auto straight = std::make_shared<const graphics3d::LineData3D>(graphics3d::LineData3D{.points = {{-18.0F, -7.0F, 0.0F}, {18.0F, 8.0F, 0.0F}}});
    const auto corner = std::make_shared<const graphics3d::LineData3D>(graphics3d::LineData3D{.points = {{-20.0F, -20.0F, 0.0F}, {10.0F, -20.0F, 0.0F}, {10.0F, 10.0F, 0.0F}}});
    const auto ring = std::make_shared<const graphics3d::LineData3D>(graphics3d::LineData3D{.points = {{-15.0F, -15.0F, 0.0F}, {15.0F, -15.0F, 0.0F}, {15.0F, 15.0F, 0.0F}, {-15.0F, 15.0F, 0.0F}}, .closed = true});
    const math::Color faint{.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.5F};
    constexpr float kPi = std::numbers::pi_v<float>;
    struct LineCase {
        const char* name;
        graphics3d::Lines3D::Options options;
        float area;
    };

    // clang-format off
    const std::array lineCases{
        LineCase{"Slanted", {.data = straight, .width = 6.5F}, 39.0F * 6.5F},
        LineCase{"Thinner than a pixel", {.data = straight, .width = 0.5F}, 39.0F * 0.5F},
        LineCase{"Square caps", {.data = straight, .width = 10.0F, .cap = Cap::Square}, 39.0F * 10.0F + 100.0F},
        LineCase{"Round caps", {.data = straight, .width = 10.0F, .cap = Cap::Round}, 39.0F * 10.0F + kPi * 25.0F},
        LineCase{"Dashes", {.data = straight, .width = 8.0F, .dashes = {7.0F, 6.0F}}, 21.0F * 8.0F},
        LineCase{"Mitered joint", {.data = corner, .width = 16.0F, .join = Join::Miter}, 960.0F},
        LineCase{"Joint past the miter limit", {.data = corner, .width = 16.0F, .join = Join::Miter, .miterLimit = 1.0F}, 960.0F - 32.0F},
        LineCase{"Bevelled joint", {.data = corner, .width = 16.0F, .join = Join::Bevel}, 960.0F - 32.0F},
        LineCase{"Round joint", {.data = corner, .width = 16.0F, .join = Join::Round}, 960.0F - 64.0F + kPi * 16.0F},
        LineCase{"Translucent joint", {.data = corner, .width = 16.0F, .join = Join::Miter, .color = faint}, 480.0F},
        LineCase{"Closed line", {.data = ring, .width = 8.0F, .join = Join::Miter, .draw = {.screenSize = false}}, 960.0F},
    };
    // clang-format on
    for (const LineCase& current : lineCases) {
        SCOPED_TRACE(current.name);
        EXPECT_NEAR(readArea(graphics.createLines(current.options)), current.area, current.area * 0.015F + 1.0F);
    }

    const auto pair = std::make_shared<const graphics3d::PointData3D>(graphics3d::PointData3D{.points = {{-15.0F, 0.3F, 0.0F}, {12.0F, 0.0F, 0.0F}}, .sizes = {10.0F, 24.0F}});
    EXPECT_NEAR(readArea(graphics.createPoints({.data = pair})), kPi * (25.0F + 144.0F), 9.0F);
    EXPECT_NEAR(readArea(graphics.createPoints({.data = pair, .shape = Shape::Square, .rotation = 0.5F})), 100.0F + 576.0F, 11.0F);
}

// A line and a point in points of the screen are as wide from near as from far, those in meters shrink with the distance, a point shows its texture upright, and a pick finds each one where it draws.
TEST_P(GpuRenderer3DTest, KeepsTheSizeOfLinesAndPointsOnTheScreen) {
    using Shape = graphics3d::Points3D::Shape;
    graphics3d::Graphics3DPlugin& graphics = fixture->engine().getService<graphics3d::Graphics3DPlugin>();
    const auto level = std::make_shared<const graphics3d::LineData3D>(graphics3d::LineData3D{.points = {{-50.0F, 0.0F, 0.0F}, {50.0F, 0.0F, 0.0F}}});
    const auto middle = std::make_shared<const graphics3d::PointData3D>(graphics3d::PointData3D{.points = {{}}});
    camera.fieldOfView = math::Math::kPi * 0.5F;

    // Reads how many pixels the middle column of the view lights.
    // clang-format off
    const auto readHeight = [&](std::shared_ptr<graphics3d::RenderWorld3D::Part> part) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->addPart(std::move(part));
        const graphics::Image image = readScene();
        float height = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            height += readLight(image, kSize / 2, y);
        }

        return height;
    };
    // clang-format on
    for (const float distance : {2.0F, 8.0F}) {
        SCOPED_TRACE(std::format("distance {}", distance));
        camera.position = {0.0F, 0.0F, distance};
        const float meter = static_cast<float>(kSize) * 0.5F / distance;
        EXPECT_NEAR(readHeight(graphics.createLines({.data = level, .width = 9.0F})), 9.0F, 0.2F);
        EXPECT_NEAR(readHeight(graphics.createLines({.data = level, .width = 1.0F, .draw = {.screenSize = false}})), meter, 0.2F);
        EXPECT_NEAR(readHeight(graphics.createPoints({.data = middle, .size = 9.0F, .shape = Shape::Square})), 9.0F, 0.2F);
        EXPECT_NEAR(readHeight(graphics.createPoints({.data = middle, .size = 1.0F, .shape = Shape::Square, .draw = {.screenSize = false}})), meter, 0.2F);
    }

    constexpr math::Color kRed{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    constexpr math::Color kGreen{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    constexpr math::Color kBlue{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 1.0F};
    graphics::Image picture(2, 2);
    picture.setPixel(0, 0, kRed);
    picture.setPixel(1, 0, kGreen);
    picture.setPixel(0, 1, kBlue);
    picture.setPixel(1, 1, math::Color::white());
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(picture, {.filter = graphics::Texture::Filter::Nearest});
    const std::shared_ptr<graphics3d::Points3D> point = graphics.createPoints({.data = middle, .size = 20.0F, .shape = Shape::Square, .texture = texture});
    const std::shared_ptr<graphics3d::Lines3D> line = graphics.createLines({.data = level, .width = 6.0F, .transform = math::Mat4::compose({0.0F, -4.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    world = std::make_shared<graphics3d::RenderWorld3D>();
    world->addPart(point);
    world->addPart(line);
    const graphics::Image image = readScene();
    expectColor(image, kSize / 2 - 5, kSize / 2 - 5, kRed);
    expectColor(image, kSize / 2 + 5, kSize / 2 - 5, kGreen);
    expectColor(image, kSize / 2 - 5, kSize / 2 + 5, kBlue);
    expectColor(image, kSize / 2 + 5, kSize / 2 + 5, math::Color::white());

    // From 8 meters, a meter spans 4 pixels, so the line runs 16 pixels under the middle.
    constexpr float kMiddle = static_cast<float>(kSize) * 0.5F;
    const math::Rect2D destination{0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)};
    graphics3d::Renderer3D& renderer = fixture->engine().getService<haylen::graphics3d::Renderer3D>();
    const std::array<math::Vec2, 3> places{{{kMiddle + 8.0F, kMiddle + 2.0F}, {kMiddle, kMiddle + 18.0F}, {kMiddle, kMiddle + 24.0F}}};
    std::array<std::shared_ptr<graphics3d::RenderWorld3D::Part>, places.size()> found{};
    const core::LifetimeSource owner;
    // clang-format off
    for (std::size_t index = 0; index < places.size(); ++index) {
        renderer.pick(world, camera, {.point = places[index], .destination = destination, .pixels = destination.getSize()}, [this, &found, index](const core::Result<std::optional<graphics3d::Renderer3D::Pick>>& picked) {
            ASSERT_TRUE(picked.isOk()) << picked.getFailure().message;
            found[index] = picked.getValue() ? world->findPart(picked.getValue()->instance) : nullptr;
        }, owner.getLifetime());
    }
    // clang-format on
    ASSERT_TRUE(fixture->frameUntil([&renderer] { return !renderer.isCapturing(); })) << "The picks never answered.";
    EXPECT_EQ(found[0], point);
    EXPECT_EQ(found[1], line);
    EXPECT_EQ(found[2], nullptr);
}

// The points of a scanned wall close its surface from near, where every point draws, and from far, where the coarse nodes stand for the others, in both shapes, and they draw in their own color, or shaded by the light once they have normals.
TEST_P(GpuRenderer3DTest, ClosesTheSurfaceOfAPointCloudAtEveryDistance) {
    using Shape = graphics3d::Points3D::Shape;
    constexpr int kSide = 200;
    graphics3d::PointCloudData3D::Points wall;
    for (int index = 0; index < kSide * kSide; ++index) {
        wall.points.push_back({static_cast<float>(index % kSide - kSide / 2) * 0.02F, static_cast<float>(index / kSide - kSide / 2) * 0.02F, 0.0F});
    }

    wall.colors.assign(wall.points.size(), math::Color::fromHex(0xFF00FF00U));
    const std::shared_ptr<const graphics3d::PointCloudData3D> plain = graphics3d::PointCloudData3D::create(wall);
    wall.normals.assign(wall.points.size(), {0.0F, 0.0F, 1.0F});
    const std::shared_ptr<const graphics3d::PointCloudData3D> facing = graphics3d::PointCloudData3D::create(wall);

    // Reads the light of the pixels that the middle meter of the wall covers.
    // clang-format off
    const auto readMiddle = [this](graphics3d::PointCloud3D::Options options, float distance) {
        world = std::make_shared<graphics3d::RenderWorld3D>();
        world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createPointCloud(std::move(options)));
        camera.position = {0.0F, 0.0F, distance};
        const graphics::Image image = readScene();
        const int reach = std::min(kSize / 2, static_cast<int>(static_cast<float>(kSize) * 0.5F / (distance * std::tan(math::Math::kPi / 6.0F))));
        std::vector<float> light;
        for (int y = kSize / 2 - reach; y < kSize / 2 + reach; ++y) {
            for (int x = kSize / 2 - reach; x < kSize / 2 + reach; ++x) {
                light.push_back(readLight(image, x, y));
            }
        }

        return light;
    };
    // clang-format on
    for (const Shape shape : {Shape::Circle, Shape::Square}) {
        for (const float distance : {0.5F, 2.0F, 8.0F}) {
            SCOPED_TRACE(std::format("shape {}, distance {}", core::EnumNames<Shape>::name(shape), distance));
            const std::vector<float> light = readMiddle({.data = plain, .shape = shape}, distance);
            const auto covered = std::ranges::count_if(light, [](float value) { return std::abs(value - 1.0F) < kLightTolerance; });
            EXPECT_GE(static_cast<double>(covered), 0.99 * static_cast<double>(light.size()));
        }
    }

    // The alpha of the cloud picks the points that draw, so a cloud above one half closes as an opaque one does.
    const std::vector<float> faint = readMiddle({.data = plain, .color = math::Color{1.0F, 1.0F, 1.0F, 0.6F}}, 2.0F);
    const auto closed = std::ranges::count_if(faint, [](float value) { return std::abs(value - 1.0F) < kLightTolerance; });
    EXPECT_GE(static_cast<double>(closed), 0.99 * static_cast<double>(faint.size()));

    // No light of the world reaches the wall with normals, which the one without them does not need.
    const std::vector<float> dark = readMiddle({.data = facing}, 2.0F);
    EXPECT_LT(std::ranges::max(dark), kLightTolerance);
}

// Points far to both sides of an orthographic view that lean away from its middle keep the light that they face, since its rays run parallel and see their fronts everywhere.
TEST_P(GpuRenderer3DTest, LightsThePointsOfACloudAtBothSidesOfAnOrthographicView) {
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    camera.position = {0.0F, 0.0F, 2.0F};
    camera.lookAt({});

    constexpr int kSide = 30;
    const math::Vec3 leaning = math::Vec3{0.9F, 0.0F, 0.4F}.getNormalized();
    graphics3d::PointCloudData3D::Points patches;
    for (const float side : {-1.5F, 1.5F}) {
        for (int index = 0; index < kSide * kSide; ++index) {
            patches.points.push_back({side + static_cast<float>(index % kSide - kSide / 2) * 0.02F, static_cast<float>(index / kSide - kSide / 2) * 0.02F, 0.0F});
        }
    }

    patches.normals.assign(patches.points.size(), leaning);
    world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createPointCloud({.data = graphics3d::PointCloudData3D::create(patches)}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .intensity = math::Math::kPi, .direction = -leaning}));

    const graphics::Image image = readScene();
    for (const int x : {kSize / 8, kSize * 7 / 8}) {
        EXPECT_GT(readLight(image, x, kSize / 2), 0.5F) << "at " << x;
    }
}

// The eye-dome lighting darkens a wall right beside the edge of a card in front of it, and leaves the card, the wall away from it and the sky as they are.
TEST_P(GpuRenderer3DTest, DarkensASurfaceBesideANearerOneWithTheEyeDomeLighting) {
    constexpr float kMiddle = kSize * 0.5F;
    addSquare({kMiddle, kMiddle}, 8.0F, math::Color::white());
    const graphics3d::Material3D white = graphics3d::Material3D::create({.model = graphics3d::Material3D::Model::Unlit});
    static_cast<void>(world->add({.mesh = makeWall(false), .materials = {white}, .transform = math::Mat4::compose({0.0F, 0.0F, -1.0F}, math::Quat::identity(), {0.18F, 0.18F, 1.0F})}));
    camera.clearColor = math::Color::fromHex(0xFF0000FFU);
    const graphics::Image image = readWith("eyeDome", graphics3d::PostSettings3D::of(graphics3d::EyeDome3D::Options{.radius = 2.0F}));
    EXPECT_LT(readLight(image, kSize / 2 + 9, kSize / 2), 0.5F);
    expectColor(image, kSize / 2 + 6, kSize / 2, math::Color::white());
    expectColor(image, kSize / 2 + 14, kSize / 2, math::Color::white());
    expectColor(image, 1, 1, math::Color::fromHex(0xFF0000FFU));
}

// Three panels in the view, a standard one that hides another behind it, a masked one whose right half is cut away and one of a surface shader of the app, show in every debug view the numbers that made them. A value that the shader of the app does not tell shows as dark stripes, and what the mask cuts away stays black.
TEST_P(GpuRenderer3DTest, ShowsTheValuesOfItsSurfacesInTheDebugViews) {
    using graphics3d::DebugView3D;
    if (!samplesViewDepth()) {
        GTEST_SKIP() << "This device samples no depth image of 3D views, which the debug views of 3D read.";
    }

    // The view spans 3.2 meters, 0.05 for each pixel, and each panel covers 20 pixels across and 60 down.
    camera.projection = graphics3d::Camera3D::Projection::Orthographic;
    camera.orthographicSize = 3.2F;
    camera.nearPlane = 1.0F;
    camera.farPlane = 9.0F;
    camera.exposure = 2.0F;
    const auto place = [](math::Vec3 position) { return math::Mat4::compose(position, math::Quat::identity(), {0.05F, 0.15F, 1.0F}); };
    graphics::Image half(2, 1);
    half.setPixel(0, 0, {0.0F, 0.5F, 1.0F, 1.0F});
    half.setPixel(1, 0, math::Color::transparent());
    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture cut = graphics.createTexture(half, {.filter = graphics::Texture::Filter::Nearest, .mipmaps = false});
    const graphics::Texture dense = graphics.createTexture(graphics::Image(80, 240, math::Color::white()), {.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    const math::Color paint{0.8F, 0.4F, 0.2F, 1.0F};
    const graphics3d::Mesh3D panel = makeWall(true);
    const graphics3d::Material3D plain = graphics3d::Material3D::create({.baseColor = paint, .baseColorTexture = dense, .metallic = 0.25F, .roughness = 0.5F, .occlusionTexture = makeFlat({0.5F, 0.5F, 0.5F, 1.0F}), .occlusionStrength = 0.5F, .emissiveColor = math::Color::white()});
    const graphics3d::Material3D masked = graphics3d::Material3D::create({.baseColorTexture = cut, .metallic = 0.75F, .roughness = 0.25F, .alphaMode = graphics3d::Material3D::AlphaMode::Mask});
    graphics3d::Material3D::Options options{.roughness = 0.5F};
    options.shader = graphics::Shader::parse(core::EmbeddedFiles::getParametersSurfaceShader());
    fixture->engine().getService<graphics3d::Renderer3D>().setParameters("look", "test_paint", std::array{0.0F, 1.0F, 0.0F});
    const graphics3d::Material3D custom = graphics3d::Material3D::create(options);
    const graphics3d::MeshInstance3D moving = world->add({.mesh = panel, .materials = {plain}, .transform = place({-1.0F, 0.0F, 0.0F})});
    static_cast<void>(world->add({.mesh = panel, .materials = {plain}, .transform = place({-1.0F, 0.0F, -1.0F})}));
    static_cast<void>(world->add({.mesh = panel, .materials = {masked}, .transform = place({})}));
    static_cast<void>(world->add({.mesh = panel, .materials = {custom}, .transform = place({1.0F, 0.0F, 0.0F})}));
    static_cast<void>(world->addLight({.intensity = 5.0F, .direction = {0.0F, 0.0F, -1.0F}, .castsShadows = true, .shadowCascades = 1}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 5.0F, .position = {0.0F, 0.0F, 3.0F}, .range = 100.0F}));

    // The colors at the middle of the panels, where no color stands for the stripes of a surface without the value.
    using Shown = std::optional<math::Color>;
    struct View {
        DebugView3D view = DebugView3D::None;
        Shown plain;
        Shown masked;
        Shown custom;
    };

    const auto gray = [](float value) { return math::Color{value, value, value, 1.0F}; };
    const math::Color facing{0.5F, 0.5F, 1.0F, 1.0F};
    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color green{0.0F, 1.0F, 0.0F, 1.0F};
    const math::Color twoLights = math::Color::fromLinear({0.0125F, 0.25625F, 0.3625F, 1.0F});
    const math::Color oneLayer = math::Color::fromLinear({0.02F, 0.05F, 0.25F, 1.0F});
    const math::Color twoLayers = math::Color::fromLinear({0.01143F, 0.28571F, 0.37857F, 1.0F});
    const Shown nearest = castsShadows() ? Shown(red) : std::nullopt;
    const std::array<View, 12> views{{
        {DebugView3D::Normals, facing, facing, facing},
        {DebugView3D::Roughness, gray(0.5F), gray(0.25F), gray(0.5F)},
        {DebugView3D::Metallic, gray(0.25F), gray(0.75F), std::nullopt},
        {DebugView3D::Occlusion, gray(0.75F), gray(1.0F), std::nullopt},
        {DebugView3D::BaseColor, paint, math::Color{0.0F, 0.5F, 1.0F, 1.0F}, green},
        {DebugView3D::Uvs, math::Color{0.525F, 0.575F, 0.25F, 1.0F}, math::Color{0.275F, 0.575F, 0.25F, 1.0F}, std::nullopt},
        {DebugView3D::MipLevels, green, red, std::nullopt},
        {DebugView3D::Lods, red, red, std::nullopt},
        {DebugView3D::Overdraw, twoLayers, oneLayer, math::Color::black()},
        {DebugView3D::LightComplexity, twoLights, twoLights, twoLights},
        {DebugView3D::Cascades, nearest, nearest, nearest},
        {DebugView3D::Depth, gray(0.625F), gray(0.625F), gray(0.625F)},
    }};

    constexpr int kRow = 36;
    constexpr std::array<int, 3> kColumns{12, 27, 52};
    constexpr int kCutColumn = 37;
    const std::array<math::Color, 2> stripes{math::Color::fromLinear({0.03F, 0.03F, 0.03F, 1.0F}), math::Color::fromLinear({0.08F, 0.08F, 0.08F, 1.0F})};
    for (const View& view : views) {
        SCOPED_TRACE(core::EnumNames<DebugView3D>::name(view.view));
        camera.debugView = view.view;
        const graphics::Image image = readScene();
        const std::array<Shown, 3> shown{view.plain, view.masked, view.custom};
        for (std::size_t index = 0; index < shown.size(); ++index) {
            const math::Color actual = image.getPixel(kColumns[index], kRow);
            const bool light = std::abs(actual.r - stripes[1].r) < std::abs(actual.r - stripes[0].r);
            expectColor(image, kColumns[index], kRow, shown[index].value_or(stripes[light ? 1 : 0]));
        }

        expectColor(image, kCutColumn, kRow, math::Color::black());
    }

    // The wireframe draws the diagonal of a panel, which crosses the row at the eleventh pixel, and leaves the inside of its triangles black.
    camera.debugView = DebugView3D::Wireframe;
    const graphics::Image wires = readScene();
    EXPECT_GT(std::max({wires.getPixel(9, kRow).g, wires.getPixel(10, kRow).g, wires.getPixel(11, kRow).g}), 0.9F);
    expectColor(wires, 15, kRow, math::Color::black());

    // The panel moves up by 4 of the 16 pixels at the top of the scale in each frame, which is a quarter of the light of the hue that points up, and the others stand still.
    // The view draws once before the panel moves, so no frame that waits for its pipelines moves the panel further.
    camera.debugView = DebugView3D::Velocity;
    static_cast<void>(readScene());
    float height = 0.0F;
    // clang-format off
    playScene([&](core::Engine& engine) {
        world->setTransform(moving, place({-1.0F, height, 0.0F}));
        height += 0.2F;
        engine.getFrameComposer().beginCapture(target);
        engine.getService<haylen::graphics3d::Renderer3D>().render(world, camera);
        engine.getFrameComposer().endCapture();
    }, 3);
    // clang-format on
    const graphics::Image moved = readTarget(target);
    expectColor(moved, kColumns[0], kRow - 8, math::Color::fromLinear({0.125F, 0.0F, 0.25F, 1.0F}));
    expectColor(moved, kColumns[1], kRow, math::Color::black());
}

// A volume lets through the share of the light that its density and the meters of the ray inside it leave, by the exponential law of a medium, whatever the step of the march, the camera, the transform and the cuts are, so the light of a wall behind it tells how far each ray went. A thin band of the transfer function shows whole between two steps too.
TEST_P(GpuRenderer3DTest, TakesTheLightOfTheMetersThatARayPassesInAVolume) {
    using Volume3D = graphics3d::Volume3D;
    using VolumeData3D = graphics3d::VolumeData3D;
    struct Case {
        std::string_view name;
        float depth;
        std::function<void(Volume3D::Options&)> change;
        bool walled = false;
    };

    constexpr int kCells = 32;
    constexpr VolumeData3D::Size kSizes{.width = 4, .height = 4, .depth = kCells};
    const std::vector<std::uint8_t> ones(static_cast<std::size_t>(4 * 4 * kCells), 255);
    const std::shared_ptr<VolumeData3D> full = VolumeData3D::fromBytes(kSizes, ones);
    std::vector<float> rising(ones.size());
    for (std::size_t index = 0; index < rising.size(); ++index) {
        rising[index] = static_cast<float>(index / 16) / static_cast<float>(kCells - 1);
    }

    const std::shared_ptr<VolumeData3D> ramp = VolumeData3D::fromValues(kSizes, rising);
    const auto place = [](math::Vec3 position, float turn, math::Vec3 scale) { return math::Mat4::compose(position, math::Quat::fromAxisAngle(math::Vec3::up(), turn), scale); };

    // The ray leaves the turned box through its thin sides, half a meter from the middle along them. The band is a triangle two columns of the table wide at each side, over the cells between the first and the last value.
    const float turned = 1.0F / std::cos(math::Math::kPi / 6.0F);
    const float band = 2.0F / 255.0F * static_cast<float>(kCells - 1) / static_cast<float>(kCells) * 100.0F;
    const float inside = 0.75F - camera.nearPlane;
    // clang-format off
    const std::array<Case, 12> cases{{
        {"a box of one meter", 1.0F, [](Volume3D::Options&) {}},
        {"an orthographic camera", 1.0F, [this](Volume3D::Options&) { camera.projection = graphics3d::Camera3D::Projection::Orthographic; }},
        {"an uneven scale that a turn follows", turned, [&place](Volume3D::Options& options) { options.transform = place({}, math::Math::kPi / 6.0F, {4.0F, 1.0F, 1.0F}); }},
        {"a mirrored box around the camera", inside, [&place](Volume3D::Options& options) { options.transform = place({0.0F, 0.0F, 3.75F}, 0.0F, {-1.0F, 1.0F, 1.0F}); }},
        {"a wall in the middle", 0.5F, [](Volume3D::Options&) {}, true},
        {"a wall in the middle with logarithmic depth", 0.5F, [this](Volume3D::Options&) { camera.logarithmicDepth = true; }, true},
        {"a wall in the middle and an orthographic camera", 0.5F, [this](Volume3D::Options&) { camera.projection = graphics3d::Camera3D::Projection::Orthographic; }, true},
        {"a crop", 0.5F, [](Volume3D::Options& options) { options.crop = {{0.0F, 0.0F, 0.25F}, {1.0F, 1.0F, 0.75F}}; }},
        {"a clip plane of the camera", 0.75F, [this](Volume3D::Options&) { camera.clipPlanes = {{.normal = {0.0F, 0.0F, -1.0F}, .distance = -0.25F}}; }},
        {"fewer steps than cells", 1.0F, [](Volume3D::Options& options) { options.maxSteps = 5; }},
        {"a thin band of values", band, [&ramp](Volume3D::Options& options) {
            constexpr math::Color kClear{1.0F, 0.0F, 0.0F, 0.0F};
            options.data = ramp;
            options.density = 100.0F;
            options.transfer = {{126.0F / 255.0F, kClear}, {128.0F / 255.0F, {1.0F, 0.0F, 0.0F, 1.0F}}, {130.0F / 255.0F, kClear}};
        }},
        {"a window above every value", 0.0F, [](Volume3D::Options& options) {
            options.window = {2.0F, 3.0F};
            options.transfer = {{0.0F, {1.0F, 0.0F, 0.0F, 0.0F}}, {1.0F, {1.0F, 0.0F, 0.0F, 1.0F}}};
        }},
    }};
    // clang-format on
    const graphics3d::Mesh3D wall = makeWall(false);
    const graphics3d::Camera3D plain = camera;
    for (const Case& each : cases) {
        if (each.walled && !samplesViewDepth()) {
            continue;
        }

        for (const float step : {0.5F, 4.0F}) {
            world = std::make_shared<graphics3d::RenderWorld3D>();
            camera = plain;
            addAt(wall, each.walled ? 0.0F : -1.0F, math::Color{0.0F, 1.0F, 0.0F, 1.0F});
            Volume3D::Options options{.data = full, .size = math::Vec3{1.0F, 1.0F, 1.0F}, .transfer = {{.value = 0.0F, .color = {1.0F, 0.0F, 0.0F, 1.0F}}}, .density = 1.0F, .stepSize = step, .lit = false};
            each.change(options);
            world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createVolume(std::move(options)));

            const math::Color seen = readScene().getPixel(kSize / 2, kSize / 2).getLinear();
            const float through = std::exp(-each.depth);
            EXPECT_NEAR(seen.g, through, kLightTolerance) << "through " << each.name << " with steps of " << step << " cells";
            EXPECT_NEAR(seen.r, 1.0F - through, kLightTolerance) << "through " << each.name << " with steps of " << step << " cells";
        }
    }
}

// The skin of a ball of values takes the sun as a surface does, bright toward it and dark away from it, and a wall between the ball and the sun shades it.
TEST_P(GpuRenderer3DTest, LightsTheSkinOfAVolumeAndShadesItBehindAWall) {
    using VolumeData3D = graphics3d::VolumeData3D;
    constexpr int kCells = 24;
    std::vector<float> values;
    for (int cell = 0; cell < kCells * kCells * kCells; ++cell) {
        const auto measure = [](int step) { return (static_cast<float>(step) + 0.5F) / static_cast<float>(kCells) - 0.5F; };
        const math::Vec3 at{measure(cell % kCells), measure(cell / kCells % kCells), measure(cell / kCells / kCells)};
        values.push_back(std::clamp((0.4F - at.getLength()) * 10.0F + 0.5F, 0.0F, 1.0F));
    }

    const std::shared_ptr<VolumeData3D> ball = VolumeData3D::fromValues({.width = kCells, .height = kCells, .depth = kCells}, values);
    world->addPart(fixture->engine().getService<graphics3d::Graphics3DPlugin>().createVolume({.data = ball, .size = math::Vec3{2.0F, 2.0F, 2.0F}, .density = 60.0F}));
    static_cast<void>(world->addLight({.intensity = math::Math::kPi, .direction = {-1.0F, 0.0F, 0.0F}, .castsShadows = true}));
    const graphics::Image open = readScene();
    // clang-format off
    const auto readAt = [this](const graphics::Image& image, float x) {
        const math::Vec3 pixel = camera.project({x, 0.0F, 0.0F}, {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
        return readLight(image, static_cast<int>(pixel.x), kSize / 2);
    };
    // clang-format on
    EXPECT_GT(readAt(open, 0.6F), 0.4F);
    EXPECT_LT(readAt(open, -0.6F), 0.05F);
    if (!castsShadows()) {
        return;
    }

    static_cast<void>(world->add({.mesh = makeCube(1.0F), .materials = {makeWhite()}, .transform = math::Mat4::compose({3.5F, 0.0F, 0.0F}, math::Quat::identity(), {0.1F, 4.0F, 4.0F})}));
    EXPECT_LT(readAt(readScene(), 0.6F), 0.05F);
}

// What the renderer tells of the device before a view draws is what the views then draw, for every feature, effect and antialiasing.
TEST_P(GpuRenderer3DTest, DrawsEachFeatureAsTheCapabilitiesTell) {
    test::FeatureViews3D views(*fixture, test::FeatureViews3D::Tracing::WhereUnsupported);
    for (const std::string& disagreement : views.findDisagreements()) {
        ADD_FAILURE() << disagreement;
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuRenderer3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuRenderer3DTest);

} // namespace haylen::gpu
