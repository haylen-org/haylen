#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Antialiasing3DClient.hpp"
#include "haylen/3d/graphics/Antialiasing3DProvider.hpp"
#include "haylen/3d/graphics/Antialiasings3DClient.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/EffectImages3D.hpp"
#include "haylen/3d/graphics/EffectImages3DClient.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Materials3DClient.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Passes3DClient.hpp"
#include "haylen/3d/graphics/PostEffects3DClient.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ToneMappings3DClient.hpp"
#include "haylen/3d/graphics/ViewEffect3DClient.hpp"
#include "haylen/3d/graphics/ViewEffects3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/test/FakeGraphics3DViewEffect3D.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/Owners.hpp"

namespace haylen::graphics3d {

// The services of the 3D renderer that plugins of every language reach through the contract: the effects of the post chain that run in the views whose cameras name them, the passes that draw with the materials of plugins, the antialiasing methods that smooth the views whose cameras name them, the effects of the screen, and the refusals of what they cannot run.
class Graphics3DContractTest : public ::testing::Test {
  protected:
    // An antialiasing method of a plugin that asks for the motion and a jitter, keeps the last frame it smoothed and hands the light of the view back as it is.
    class RecordingAntialiasing final : public Antialiasing3DProvider {
      public:
        [[nodiscard]] Antialiasing3DClient::Needs getNeeds() override {
            return {.motion = true, .jitter = true};
        }

        [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float) override {
            return {frame % 2 == 0 ? 0.25F : -0.25F, 0.0F};
        }

        [[nodiscard]] Antialiasing3DClient::Result render(const Antialiasing3DClient::Frame& frame) override {
            ++runs;
            last = frame;
            return {.light = frame.light};
        }

        int runs = 0;
        Antialiasing3DClient::Frame last;
    };

    // An upscaler of a plugin that asks for the reactive mask and the colors of the view, keeps every frame it smoothed and hands its output back.
    class UpscalingAntialiasing final : public Antialiasing3DProvider {
      public:
        [[nodiscard]] Antialiasing3DClient::Needs getNeeds() override {
            return {.motion = true, .jitter = true, .reactive = true, .color = true, .upscales = true};
        }

        [[nodiscard]] Antialiasing3DClient::Result render(const Antialiasing3DClient::Frame& frame) override {
            frames.push_back(frame);
            return {.light = frame.output};
        }

        std::vector<Antialiasing3DClient::Frame> frames;
    };

    // A method of a plugin that gathers the light of its views in a history of its own, whose images it asks the view for in every frame.
    class GatheringAntialiasing final : public Antialiasing3DProvider {
      public:
        [[nodiscard]] Antialiasing3DClient::Needs getNeeds() override {
            return {};
        }

        [[nodiscard]] Antialiasing3DClient::Result render(const Antialiasing3DClient::Frame& frame) override {
            const EffectImages3DClient::Shape shape{.width = static_cast<std::uint32_t>(frame.size.x), .height = static_cast<std::uint32_t>(frame.size.y), .eyes = frame.views, .format = gpu::PixelFormat::Rgba16Float};
            turns.push_back(frame.images.getTurns("history", shape));
            refusals = {refuse(frame.images, "nothing", {.width = 0, .height = 4, .eyes = 1, .format = gpu::PixelFormat::Rgba8}), refuse(frame.images, "history", shape)};
            return {.light = turns.back().current};
        }

        // The sentence with which the view refuses a request.
        [[nodiscard]] static std::string refuse(const EffectImages3DClient& images, std::string_view name, const EffectImages3DClient::Shape& shape) {
            try {
                static_cast<void>(images.get(name, shape));
            } catch (const core::ContractError& error) {
                return error.getResult() == HAYLEN_RESULT_INVALID ? error.what() : "";
            }

            return "";
        }

        std::vector<EffectImages3DClient::Turns> turns;
        std::array<std::string, 2> refusals;
    };

    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 4.0F};
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}, .layers = 1}));
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] std::size_t countPasses() {
        return fixture.device().getGpu().getLastFrame().passes.size();
    }

    [[nodiscard]] int countInstances() {
        int instances = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            instances += pass.instances;
        }

        return instances;
    }

    // The bytes of the shader package of a test.
    [[nodiscard]] static std::span<const std::byte> getBytes(const std::vector<std::uint8_t>& package) {
        return std::as_bytes(std::span(package));
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    PostEffects3DClient postEffects = fixture.engine().getClient<PostEffects3DClient>();
    Materials3DClient materials = fixture.engine().getClient<Materials3DClient>();
    Passes3DClient passes = fixture.engine().getClient<Passes3DClient>();
};

// The effect of a plugin runs in the chain of the cameras that name it, takes the values that the plugin sets by name, and runs no more once the plugin removes it.
TEST_F(Graphics3DContractTest, RunsThePostEffectOfAPluginInTheChainOfItsCameras) {
    fixture.frames(1);
    const std::size_t plain = countPasses();

    const HaylenHandle effect = postEffects.add("scanlines", {.shader = getBytes(test::MaterialShaders::postScanlines()), .stage = PostEffects3DClient::Stage::Display}, test::Owners::make(fixture.engine()));
    const std::array<float, 1> strength{0.25F};
    postEffects.set(effect, "strength", strength);
    camera.post.effects = {{"scanlines"}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), plain + 2);

    const std::shared_ptr<PostMaterial3D> material = std::dynamic_pointer_cast<PostMaterial3D>(fixture.engine().getService<Renderer3D>().findPostEffect("scanlines"));
    ASSERT_NE(material, nullptr);
    EXPECT_EQ(material->getValues().get(material->getOptions().shader, "strength"), std::vector<float>{0.25F});
    EXPECT_THROW(postEffects.set(effect, "missing", strength), core::ContractError);

    postEffects.remove(effect);
    EXPECT_EQ(fixture.engine().getService<Renderer3D>().findPostEffect("scanlines"), nullptr);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A pass of a plugin draws the instances of its layers once more with a material of the plugin, and leaves with the owner that added it.
TEST_F(Graphics3DContractTest, DrawsThePassOfAPluginWithItsMaterial) {
    fixture.frames(1);
    const int plain = countInstances();

    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle material = materials.create(owner, {.baseColor = math::Color::white(), .roughness = 0.5F});
    const HaylenHandle pass = passes.add("shell", {.material = material, .layers = 1}, owner);
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain + 1);

    lifetimes.end(owner);
    fixture.frames(1);
    EXPECT_EQ(countInstances(), plain);
    EXPECT_THROW(passes.remove(pass), core::ContractError);
    EXPECT_THROW(materials.release(material), core::ContractError);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A material of a plugin takes a stencil with a test of its own for the back faces, and a number that no stencil holds fails with the sentence that names it.
TEST_F(Graphics3DContractTest, TestsTheStencilOfTheMaterialOfAPlugin) {
    using Compare = gpu::CompareFunction;
    using Operation = gpu::StencilOperation;
    Materials3DClient::Options options{.baseColor = math::Color::white(), .roughness = 0.5F};
    options.stencil = {.enabled = true, .front = {.compare = Compare::Always, .pass = Operation::Replace}, .back = {.compare = Compare::Never}, .separatesBack = true, .reference = 12, .readMask = 255, .writeMask = 255};
    const HaylenHandle material = materials.create(0, options);
    const HaylenHandle pass = passes.add("mark", {.material = material, .layers = 1}, test::Owners::make(fixture.engine()));
    fixture.frames(1);

    const std::vector<gpu::NullDevice::PassRecord>& drawn = fixture.device().getGpu().getLastFrame().passes;
    const auto marks = [](const gpu::NullDevice::PassRecord& record) { return record.stencilReferences == std::vector<std::uint8_t>{12}; };
    EXPECT_TRUE(std::ranges::any_of(drawn, marks));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    options.stencil.reference = 256;
    try {
        static_cast<void>(materials.create(0, options));
        FAIL() << "The material took a reference that no stencil holds.";
    } catch (const core::ContractError& error) {
        EXPECT_NE(std::string_view(error.what()).find("The reference of the stencil of a material must be a whole number from 0 to 255, not 256."), std::string_view::npos) << error.what();
    }

    passes.remove(pass);
    materials.release(material);
}

// The antialiasing method of a plugin smooths the views whose cameras name it, with the images of the G-buffer that it asks for as ids of the native interop, the jitter that it chooses and the history of the slot of the view, and runs no more once the plugin removes it.
TEST_F(Graphics3DContractTest, SmoothsTheViewsOfItsCamerasWithTheAntialiasingOfAPlugin) {
    RecordingAntialiasing method;
    const Antialiasings3DClient antialiasings = fixture.engine().getClient<Antialiasings3DClient>();
    const HaylenHandle added = antialiasings.add("upscaler", method.getClient(), test::Owners::make(fixture.engine()));
    EXPECT_THROW(antialiasings.add("upscaler", method.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    camera.antialiasing = "upscaler";
    fixture.frames(2);

    EXPECT_EQ(method.runs, 2);
    EXPECT_NE(method.last.light, 0U);
    EXPECT_NE(method.last.output, 0U);
    EXPECT_NE(method.last.depth, 0U);
    EXPECT_NE(method.last.motion, 0U);
    EXPECT_EQ(method.last.views, 1U);
    EXPECT_TRUE(method.last.history);
    EXPECT_EQ(method.last.jitter, method.getJitter(method.last.frame, 1.0F));
    EXPECT_EQ(method.last.previousJitter, -method.last.jitter);
    EXPECT_GT(method.last.size.x, 0.0F);

    antialiasings.remove(added);
    camera.antialiasing = "temporal";
    fixture.frames(1);
    EXPECT_EQ(method.runs, 2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// An upscaler of a plugin takes a view of half the size to the size of its area, and reads the exposure of the camera, the automatic exposure that the view applied in the frame before, the reactive mask that the blended surfaces of reactive materials draw their alpha into and the colors that the view keeps before anything draws over it.
TEST_F(Graphics3DContractTest, HandsTheExposureTheReactiveMaskAndTheColorsOfAViewToAnUpscalerOfAPlugin) {
    Material3D::Options smoke{.alphaMode = Material3D::AlphaMode::Blend};
    Material3D::Options decal = smoke;
    decal.reactive = false;
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create(smoke)}, .layers = 1}));
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create(decal)}, .layers = 1}));

    UpscalingAntialiasing method;
    const HaylenHandle added = fixture.engine().getClient<Antialiasings3DClient>().add("upscaler", method.getClient(), test::Owners::make(fixture.engine()));
    camera.antialiasing = "upscaler";
    camera.upscaling = Camera3D::Upscaling::Temporal;
    camera.resolutionScale = 0.5F;
    camera.exposure = 0.5F;
    camera.autoExposure = Camera3D::AutoExposure{};
    fixture.frames(2);
    ASSERT_EQ(method.frames.size(), 2U);

    const Antialiasing3DClient::Frame& first = method.frames[0];
    const Antialiasing3DClient::Frame& second = method.frames[1];
    EXPECT_EQ(first.autoExposure, 0U);
    EXPECT_NE(second.autoExposure, 0U);
    EXPECT_FLOAT_EQ(second.exposure, camera.getAppliedExposure());
    EXPECT_NE(second.reactive, 0U);
    EXPECT_NE(second.color, 0U);
    EXPECT_EQ(second.color, first.color);
    EXPECT_NEAR(second.outputSize.x, second.size.x * 2.0F, 1.0F);
    EXPECT_NEAR(second.outputSize.y, second.size.y * 2.0F, 1.0F);

    int reactiveDraws = 0;
    for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
        if (pass.format == gpu::Device::PixelFormat::R8) {
            reactiveDraws += pass.draws;
        }
    }

    EXPECT_EQ(reactiveDraws, 1);
    fixture.engine().getClient<Antialiasings3DClient>().remove(added);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A view keeps the history of an antialiasing of a plugin from frame to frame and gives its images back once the camera names it no more, without a call of the plugin.
TEST_F(Graphics3DContractTest, KeepsTheHistoryOfAPluginForItsViewUntilTheCameraNamesItNoMore) {
    fixture.frames(2);
    const std::size_t bare = fixture.device().getGpu().getImageCount();

    GatheringAntialiasing method;
    const HaylenHandle added = fixture.engine().getClient<Antialiasings3DClient>().add("gathering", method.getClient(), test::Owners::make(fixture.engine()));
    camera.antialiasing = "gathering";
    fixture.frames(3);
    ASSERT_EQ(method.turns.size(), 3U);
    EXPECT_FALSE(method.turns[0].filled);
    EXPECT_NE(method.turns[0].current, method.turns[0].previous);
    for (std::size_t frame = 1; frame < method.turns.size(); ++frame) {
        EXPECT_TRUE(method.turns[frame].filled) << frame;
        EXPECT_EQ(method.turns[frame].previous, method.turns[frame - 1].current) << frame;
    }

    EXPECT_NE(method.refusals[0].find("each side must be from 1"), std::string::npos) << method.refusals[0];
    EXPECT_NE(method.refusals[1].find("image \"history\" twice in one frame"), std::string::npos) << method.refusals[1];
    EXPECT_GT(fixture.device().getGpu().getImageCount(), bare);

    camera.antialiasing.clear();
    fixture.frames(static_cast<int>(EffectImages3D::kKeptFrames) + 2);
    EXPECT_EQ(fixture.device().getGpu().getImageCount(), bare);
    fixture.engine().getClient<Antialiasings3DClient>().remove(added);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A plugin that ends while a view waits for the end of the frame takes its effect along: the frame calls the plugin no more, and the light of the sky reaches the surfaces of the view whole, as in a view without the effect.
TEST_F(Graphics3DContractTest, LightsAViewWithoutTheEffectOfAPluginThatLeftBeforeTheFrameEnded) {
    const ViewEffects3DClient effects = fixture.engine().getClient<ViewEffects3DClient>();
    test::FakeGraphics3DViewEffect3D effect;
    // clang-format off
    effect.answers.getOutputs = [](ViewEffect3DClient::Tier) { return ViewEffect3DClient::Outputs{.occlusion = 1}; };
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &effects, &effect](core::Engine& engine) {
        const HaylenHandle added = effects.add("shade", effect.getClient(), test::Owners::make(engine));
        camera.effects = {"shade"};
        engine.getService<Renderer3D>().render(world, camera);
        effects.remove(added);
        effect.calls.clear();
    }));
    const auto lights = [](const gpu::NullDevice::PassRecord& pass) {
        return pass.groups.ends_with("shade") && pass.clear == math::Color::white();
    };
    // clang-format on
    fixture.frames(1);

    EXPECT_TRUE(effect.calls.empty());
    EXPECT_TRUE(std::ranges::any_of(fixture.device().getGpu().getLastFrame().passes, lights));
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A view that took the upscaler of a plugin before the plugin ended reaches the size of its area without a call to the plugin.
TEST_F(Graphics3DContractTest, FinishesAViewWhoseUpscalerLeftBeforeTheFrameEnded) {
    const Antialiasings3DClient antialiasings = fixture.engine().getClient<Antialiasings3DClient>();
    UpscalingAntialiasing method;
    camera.antialiasing = "upscaler";
    camera.upscaling = Camera3D::Upscaling::Temporal;
    camera.resolutionScale = 0.5F;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &antialiasings, &method](core::Engine& engine) {
        const HaylenHandle added = antialiasings.add("upscaler", method.getClient(), test::Owners::make(engine));
        engine.getService<Renderer3D>().render(world, camera);
        antialiasings.remove(added);
    }));
    // clang-format on
    fixture.frames(1);

    EXPECT_TRUE(method.frames.empty());
    EXPECT_GT(countInstances(), 0);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

TEST_F(Graphics3DContractTest, RefusesBytesThatAreNoShaderPackage) {
    const std::array<std::byte, 4> garbage{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
    const ToneMappings3DClient toneMappings = fixture.engine().getClient<ToneMappings3DClient>();

    try {
        toneMappings.add("filmic", garbage, test::Owners::make(fixture.engine()));
        FAIL() << "A tone mapping took bytes that are no shader package.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_INVALID);
    }

    EXPECT_THROW(static_cast<void>(materials.create(0, {.shader = garbage})), core::ContractError);
    EXPECT_THROW(passes.add("shell", {.material = 99, .layers = 1}, test::Owners::make(fixture.engine())), core::ContractError);
}

} // namespace haylen::graphics3d
