#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/graphics/MaterialResource2D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/ShaderPackages.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics2d {

class Material2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static float floatAt(const std::vector<std::uint8_t>& bytes, std::size_t offset) {
        float value = 0.0F;
        std::memcpy(&value, bytes.data() + offset, sizeof(value));
        return value;
    }

    [[nodiscard]] static int countPipelines(const graphics::Device& device) {
        std::vector<gpu::Device::Pool> pools;
        device.readPools(pools);
        return std::ranges::find(pools, "pipelines", &gpu::Device::Pool::name)->used;
    }
};

TEST_F(Material2DTest, SetsUniformsByNameAndPacksThemInTheirBlocks) {
    graphics2d::Material2D material(graphics::Shader::parse(test::MaterialShaders::tint()));
    EXPECT_TRUE(material.isValid());
    EXPECT_EQ(material.getShader().getName(), "tint");
    EXPECT_EQ(material.get("strength"), std::vector<float>{0.0F});

    material.set("tint", math::Color{0.5F, 0.25F, 1.0F, 1.0F});
    material.set("strength", 0.75F);
    material.set("offset", math::Vec2{3.0F, 4.0F});
    material.set("steps", 2.0F);
    material.set("transform", math::Transform2D::translation({10.0F, 20.0F}));
    material.set("glow", math::Color{0.1F, 0.2F, 0.3F, 1.0F});
    const std::vector<float> palette(12, 0.5F);
    material.set("palette", palette);
    material.set("weights", std::vector<float>{1.0F, 2.0F, 3.0F});
    const std::uint32_t revision = material.getResource()->revision;
    EXPECT_EQ(revision, 8U);

    EXPECT_EQ(material.get("offset"), (std::vector<float>{3.0F, 4.0F}));
    EXPECT_EQ(material.get("glow").size(), 3U);
    EXPECT_EQ(material.get("transform")[12], 10.0F);

    std::vector<std::uint8_t> bytes;
    material.getResource()->pack(bytes);
    ASSERT_EQ(bytes.size(), 144U + 64U + 16U);
    EXPECT_EQ(floatAt(bytes, 4), 0.25F);
    EXPECT_EQ(floatAt(bytes, 16), 0.75F);
    EXPECT_EQ(floatAt(bytes, 28), 4.0F);
    EXPECT_EQ(floatAt(bytes, 32 + 13 * 4), 20.0F);
    EXPECT_EQ(floatAt(bytes, 96 + 11 * 4), 0.5F);
    EXPECT_EQ(floatAt(bytes, 144 + 8), 0.3F);

    // Every element of an array of floats takes a whole vector of four in the std140 layout.
    EXPECT_EQ(floatAt(bytes, 144 + 16), 1.0F);
    EXPECT_EQ(floatAt(bytes, 144 + 32), 2.0F);
    EXPECT_EQ(floatAt(bytes, 144 + 48), 3.0F);
    EXPECT_EQ(floatAt(bytes, 144 + 20), 0.0F);
    std::int32_t steps = 0;
    std::memcpy(&steps, bytes.data() + 208, sizeof(steps));
    EXPECT_EQ(steps, 2);

    test::EngineFixture fixture;
    const graphics::Texture mask = fixture.engine().getGraphics().createTexture(graphics::Image(2, 2, math::Color::white()));
    material.setTexture("mask_texture", mask);
    EXPECT_EQ(material.getTexture("mask_texture"), mask);
    EXPECT_EQ(material.getResource()->getTextureAt(1), mask);
    EXPECT_FALSE(material.getResource()->getTextureAt(4).isValid());

    EXPECT_THROW(material.set("missing", 1.0F), std::invalid_argument);
    EXPECT_THROW(material.set("tint", 1.0F), std::invalid_argument);
    EXPECT_THROW(material.set("strength", math::Vec2{}), std::invalid_argument);
    EXPECT_THROW(material.set("steps", 1.0e20F), std::invalid_argument);
    EXPECT_THROW(material.set("steps", 2147483648.0F), std::invalid_argument);
    EXPECT_NO_THROW(material.set("strength", 1.0e20F));
    EXPECT_THROW(material.set("palette", std::vector<float>(4, 0.0F)), std::invalid_argument);
    EXPECT_THROW(material.setTexture("missing", mask), std::invalid_argument);
    const graphics::Texture cube = fixture.engine().getGraphics().createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Cube, .width = 2, .height = 2, .layers = 6}, math::Color::white());
    EXPECT_THROW(material.setTexture("mask_texture", cube), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(material.getTexture("tint")), std::invalid_argument);
    EXPECT_EQ(material.getResource()->revision, revision + 2);

    EXPECT_THROW(graphics2d::Material2D{graphics::Shader{}}, std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics2d::Material2D{}.getShader()), std::logic_error);
    EXPECT_THROW(graphics2d::Material2D{graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::small()))}, std::invalid_argument);
}

// A value an app sets every frame, such as a time, and the copy every frame packs of it reuse their storage.
TEST_F(Material2DTest, SetsAndPacksValuesEveryFrameWithoutAllocating) {
    graphics2d::Material2D material(graphics::Shader::parse(test::MaterialShaders::tint()));
    material.set("strength", 0.5F);
    material.set("palette", std::vector<float>(12, 0.5F));
    std::vector<std::uint8_t> bytes;
    material.getResource()->pack(bytes);

    const test::AllocationTracker tracker;

    for (int frame = 1; frame <= 10; ++frame) {
        material.set("strength", static_cast<float>(frame));
        bytes.clear();
        material.getResource()->pack(bytes);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(floatAt(bytes, 16), 10.0F);
    EXPECT_EQ(floatAt(bytes, 96), 0.5F);
}

TEST_F(Material2DTest, DrawsEveryKindOfDrawAndPostProcessesCanvases) {
    const std::string compiled(test::MaterialShaders::tint().begin(), test::MaterialShaders::tint().end());
    test::EngineFixture fixture({{"content/shaders/tint.shader", compiled}});
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/tint.shader");
    graphics2d::Material2D material(shader);
    material.set("strength", 1.0F);
    const graphics2d::Material2D post(shader);
    const graphics::Texture texture = device.createTexture(graphics::Image(8, 8, math::Color::white()));
    const std::vector<graphics::Texture> textures{texture, device.createTexture(graphics::Image(16, 16, math::Color::white()))};
    const std::vector<graphics2d::SpriteInstance2D> sprites(2, graphics2d::SpriteInstance2D{.size = {4.0F, 4.0F}});
    const std::vector<graphics2d::SpriteData2D> data{{.values = {1.0F}}, {.texture = 1, .values = {0.5F}}};
    const graphics::RenderTarget target = device.createRenderTarget(64, 64);

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const graphics2d::DrawOrder2D order{.material = material};
        for (const bool lit : {false, true}) {
            renderer.beginWorld(graphics2d::Camera2D{}, {.ambientLight = lit ? std::optional(math::Color::white()) : std::nullopt, .postProcess = graphics2d::PostProcess2D{.materials = {post, post}}});
            renderer.draw({.texture = texture, .order = order});
            renderer.drawBatch(textures, sprites, data, {.order = order});
            renderer.drawBatch(std::span(textures).first(1), sprites, std::span(data).first(1), {.order = order});
            material.set("strength", 0.5F);
            renderer.draw({.texture = texture, .order = order});
            renderer.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white(), order);
            renderer.drawCircle({0.0F, 0.0F}, 8.0F, math::Color::white(), order);
            renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Hi", {}, {}, order);
        }

        renderer.beginTarget(target, graphics2d::Camera2D{}, {.ambientLight = math::Color::white(), .postProcess = graphics2d::PostProcess2D{.materials = {post}}});
        renderer.draw({.texture = texture, .order = order});
    }));
    // clang-format on
    fixture.frames(2);

    // Each canvas copies the material once per change of its values, so both draws of a canvas keep their own strength.
    const graphics2d::Renderer2D::Stats& stats = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats();
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.canvases, 3U);
    EXPECT_GE(stats.drawCalls, 19U);
    EXPECT_EQ(material.get("strength"), std::vector<float>{0.5F});

    // Materials replace the sprite, batch, text, mesh and shape programs only.
    graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Renderer2D>();
    renderer.beginScreen();
    EXPECT_THROW(renderer.drawImageBlend({.from = texture, .to = texture}, {.material = material}), std::invalid_argument);
    EXPECT_THROW(renderer.drawMetaballs(std::vector<math::Vec2>{{}}, 4.0F, {}, {.material = material}), std::invalid_argument);
    fixture.frames(1);
}

// The pipelines of the materials of a hundred screens stay while the memory of the device carries them, and past that the ones that waited longest for a draw leave, while the one that draws stays and the others come back with their next draw.
TEST_F(Material2DTest, LetsGoOfThePipelinesThatNothingDrawsPastTheLimitOfTheDevice) {
    const std::string compiled(test::MaterialShaders::tint().begin(), test::MaterialShaders::tint().end());
    constexpr std::uint64_t kOnePipeline = graphics::Device::kPipelineBytes * graphics::Device::kPipelineShare;
    for (const bool tight : {true, false}) {
        SCOPED_TRACE(tight);
        test::EngineFixture fixture({{"content/shaders/tint.shader", compiled}});
        fixture.device().setSystemInfo({.memoryBytes = tight ? kOnePipeline : kOnePipeline * 1000U});
        fixture.restart();
        graphics::Device& device = fixture.engine().getGraphics();
        ASSERT_EQ(device.getPipelineLimit(), tight ? 1U : 1000U);

        const graphics2d::Material2D material(fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/tint.shader"));
        const graphics::Texture texture = device.createTexture(graphics::Image(8, 8, math::Color::white()));
        bool everyKind = true;
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.draw({.texture = texture, .order = {.material = material}});
            if (everyKind) {
                renderer.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white(), {.material = material});
                renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Hi", {}, {}, {.material = material});
            }
        }));
        // clang-format on
        fixture.frames(3);
        const int every = countPipelines(device);
        ASSERT_GT(every, 1);
        everyKind = false;
        for (int round = 0; round < 4; ++round) {
            device.followPipelines(graphics::Device::kPipelineRound);
            fixture.frames(1);
        }

        fixture.frames(3);
        EXPECT_EQ(countPipelines(device), tight ? 1 : every);

        everyKind = true;
        fixture.frames(3);
        EXPECT_EQ(countPipelines(device), every);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
    }
}

// An app sets a value before every draw, and only a value that differs from the last one starts another draw call.
TEST_F(Material2DTest, MergesDrawsWhoseMaterialTakesTheValueItHas) {
    const std::string compiled(test::MaterialShaders::tint().begin(), test::MaterialShaders::tint().end());
    test::EngineFixture fixture({{"content/shaders/tint.shader", compiled}});
    graphics2d::Material2D material(fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/tint.shader"));
    const graphics::Texture mask = fixture.engine().getGraphics().createTexture(graphics::Image(2, 2, math::Color::white()));
    float step = 0.0F;

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        for (int index = 0; index < 4; ++index) {
            material.set("strength", 0.5F + static_cast<float>(index) * step);
            material.set("tint", math::Color::white());
            material.setTexture("mask_texture", mask);
            renderer.drawRect({static_cast<float>(index) * 8.0F, 0.0F, 4.0F, 4.0F}, math::Color::white(), {.material = material});
        }
    }));
    // clang-format on
    const graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Renderer2D>();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(renderer.getStats().drawCalls, 1U);

    step = 0.1F;
    fixture.frames(1);
    EXPECT_EQ(renderer.getStats().drawCalls, 4U);
}

TEST_F(Material2DTest, DrawsWithAShaderThatNeverSamplesItsTexture) {
    const std::vector<std::uint8_t> bytes = test::MaterialShaders::read("glow");
    test::EngineFixture fixture({{"content/shaders/glow.shader", std::string(bytes.begin(), bytes.end())}});
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics2d::Material2D material(fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/glow.shader"));
    const graphics::Texture texture = device.createTexture(graphics::Image(8, 8, math::Color::white()));
    const std::array<math::Vec2, 3> points{math::Vec2{0.0F, 0.0F}, math::Vec2{20.0F, 10.0F}, math::Vec2{40.0F, 0.0F}};

    // Every program that a material replaces binds the sampler of the sprite texture, which the shader declares and never pairs.
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const graphics2d::DrawOrder2D order{.material = material};
        for (const bool lit : {false, true}) {
            renderer.beginWorld(graphics2d::Camera2D{}, {.ambientLight = lit ? std::optional(math::Color::white()) : std::nullopt});
            renderer.draw({.texture = texture, .order = order});
            renderer.drawStroke(points, {.width = 8.0F}, order);
            renderer.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white(), order);
            renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Hi", {}, {}, order);
        }
    }));
    // clang-format on
    fixture.frames(2);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A texture of a material of the sample type depth takes the depth texture of a render target and no texture of colors, and a texture of colors takes no depth texture.
TEST_F(Material2DTest, TakesDepthTexturesOnlyInTexturesOfTheSampleTypeDepth) {
    const std::vector<std::uint8_t> bytes = test::MaterialShaders::read("fog");
    test::EngineFixture fixture({{"content/shaders/fog.shader", std::string(bytes.begin(), bytes.end())}});
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::RenderTarget scene = device.createRenderTarget(4, 4, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .depthTexture = true});
    graphics2d::Material2D fog(fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/fog.shader"));
    EXPECT_NO_THROW(fog.setTexture("scene_depth", scene.getDepthTexture()));

    try {
        fog.setTexture("scene_depth", scene.getTexture());
        FAIL() << "A texture of the sample type depth took a texture of colors.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("takes the depth texture of a render target."), std::string::npos) << error.what();
    }

    graphics2d::Material2D tint(graphics::Shader::parse(test::MaterialShaders::tint()));
    EXPECT_THROW(tint.setTexture("mask_texture", scene.getDepthTexture()), std::invalid_argument);
}

// A texture that a shader filters takes no texture in a format that the device samples only without filtering.
TEST_F(Material2DTest, RefusesATextureThatTheDeviceDoesNotFilterWhereItsShaderFilters) {
    test::EngineFixture fixture;
    const std::vector<std::byte> texel(16);
    const std::array<std::span<const std::byte>, 1> levels{texel};
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Device::TextureData{.width = 1, .height = 1, .format = gpu::Device::PixelFormat::Rgba32Float, .levels = levels});
    graphics2d::Material2D tint(graphics::Shader::parse(test::MaterialShaders::tint()));

    try {
        tint.setTexture("mask_texture", texture);
        FAIL() << "A filtered texture of a shader took a format that the device does not filter.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("The texture \"mask_texture\" of the shader"), std::string::npos) << error.what();
        EXPECT_NE(std::string(error.what()).find("samples the format \"rgba32Float\" only without filtering."), std::string::npos) << error.what();
    }
}

// A material samples a texture of the kind that its shader declares, a white texture of that kind while it has none, and a draw shows flat textures alone.
TEST_F(Material2DTest, SamplesTexturesOfTheKindThatItsShaderDeclares) {
    const std::vector<std::uint8_t> bytes = test::MaterialShaders::read("sky");
    test::EngineFixture fixture({{"content/shaders/sky.shader", std::string(bytes.begin(), bytes.end())}});
    graphics::Device& device = fixture.engine().getGraphics();
    graphics2d::Material2D material(fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/sky.shader"));
    const graphics::Texture cube = device.createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Cube, .width = 4, .height = 4, .layers = 6}, math::Color::white());
    const graphics::Texture flat = device.createTexture(graphics::Image(4, 4, math::Color::white()));
    EXPECT_THROW(material.setTexture("sky_texture", flat), std::invalid_argument);

    // The first frame samples the white cube of the device, and the second the cube that the material takes.
    int frame = 0;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        if (++frame == 2) {
            material.setTexture("sky_texture", cube);
        }

        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        renderer.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white(), {.material = material});
    }));
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(device.getWhiteTexture(gpu::Device::TextureType::Cube).getLayers(), 6);

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        renderer.draw({.texture = cube});
    }));
    // clang-format on
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("A texture of the kind \"cube\" is no image that a draw shows. Give it to a material whose shader samples a texture of that kind."), std::string::npos);
}

// A shader that reads the samples of a multisampled texture serves renderers that bind the samples themselves, so a material refuses it.
TEST_F(Material2DTest, RefusesShadersThatReadTheSamplesOfMultisampledTextures) {
    const std::vector<std::uint8_t> bytes = test::MaterialShaders::read("samples");
    test::EngineFixture fixture({{"content/shaders/samples.shader", std::string(bytes.begin(), bytes.end())}});
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/samples.shader");
    ASSERT_NE(shader.findTexture("view_samples"), nullptr);
    EXPECT_TRUE(shader.findTexture("view_samples")->multisampled);

    try {
        const graphics2d::Material2D material(shader);
        FAIL() << "A material took a shader that reads the samples of a multisampled texture.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("declares the multisampled texture \"view_samples\", which no material binds. Declare it as a \"texture2D\" to sample a texture of the material."), std::string::npos) << error.what();
    }
}

// A shader whose programs read a storage buffer of their own loads and names it for the renderer that draws it, while a material of it fails, since no material binds one.
TEST_F(Material2DTest, RefusesShadersThatReadStorageBuffersOfTheirOwn) {
    test::EngineFixture fixture;
    graphics::ShaderPackage::Layout layout;
    layout.blocks = {{.name = "haylen_vs_params", .stages = graphics::ShaderPackage::kVertexStageBit, .slot = 0, .size = 64, .members = {{.name = "view_projection", .type = "mat4", .count = 1, .offset = 0}}}};
    layout.storageBuffers = {{.name = "records", .stage = 1, .slot = 0, .stride = 16}, {.name = "haylen_lights", .stage = 1, .slot = 1, .size = 16}};
    layout.outputs = 1;
    const graphics::Shader shader = graphics::Shader::parse(test::ShaderPackages::write(test::ShaderPackages::material("stored", layout)));
    EXPECT_EQ(shader.getStorageBuffers(), std::vector<std::string>{"records"});

    try {
        const Material2D material(shader);
        FAIL() << "A material took a shader that reads a storage buffer of its own.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find("The shader \"stored\" reads the storage buffer \"records\", which no material binds."), std::string::npos) << error.what();
    }
}

TEST_F(Material2DTest, ReloadsItsShaderInPlace) {
    const std::string compiled(test::MaterialShaders::tint().begin(), test::MaterialShaders::tint().end());
    test::EngineFixture fixture({{"content/shaders/tint.shader", compiled}});
    assets::Manager& assets = fixture.engine().getAssets();
    const graphics::Shader shader = assets.load<graphics::Shader>("shader", "shaders/tint.shader");
    graphics2d::Material2D material(shader);
    material.set("strength", 0.25F);
    EXPECT_EQ(assets.load<graphics::Shader>("shader", "shaders/tint.shader"), shader);

    // A reload keeps every handle and the values that still fit, and the next draws create the programs again.
    fixture.package().setFile("content/shaders/tint.shader", test::TestFiles::bytes(compiled));
    EXPECT_EQ(assets.reload("shaders/tint.shader"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(shader.getVersion(), 2U);
    EXPECT_EQ(material.get("strength"), std::vector<float>{0.25F});
    fixture.package().setFile("content/shaders/tint.shader", test::TestFiles::bytes("{}"));
    EXPECT_THROW(static_cast<void>(assets.reload("shaders/tint.shader")), std::invalid_argument);
    EXPECT_EQ(shader.getVersion(), 2U);
    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Shader>("shader", "shaders/tint.shader", core::Json{{"filter", "linear"}})), haylen::assets::LoadError);
}

} // namespace haylen::graphics2d
