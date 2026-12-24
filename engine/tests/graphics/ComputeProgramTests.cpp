#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/Window.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics {

// The compute programs of the shaders of apps: the bindings they read from the reflection, the dispatches that the frame runs before its passes and the sentences that refuse what a dispatch binds.
class ComputeProgramTest : public ::testing::Test {
  protected:
    [[nodiscard]] Device& graphics() {
        return fixture.engine().getGraphics();
    }

    [[nodiscard]] static Shader readShader() {
        return Shader::parse(test::MaterialShaders::read("compute"), "shaders/compute.shader");
    }

    [[nodiscard]] std::size_t place(const ComputeProgram& program, std::string_view name) {
        const std::optional<std::size_t> found = program.findBinding(graphics(), name);
        if (!found) {
            throw std::invalid_argument(std::format("The program has no binding \"{}\".", name));
        }

        return *found;
    }

    // A dispatch whose resources suit every binding of the program `scatter`, over the 8 by 8 pixels of its storage texture.
    [[nodiscard]] ComputeProgram::Dispatch makeDispatch(const ComputeProgram& program) {
        const std::array<float, 64> scale{1.0F, 1.0F, 1.0F, 1.0F};
        ComputeProgram::Dispatch dispatch;
        dispatch.resources[place(program, "scatter_params")].buffer = graphics().createBuffer(std::as_bytes(std::span(scale)), {.usage = {.uniform = true}});
        dispatch.resources[place(program, "weights")].buffer = graphics().createBuffer(256, {.usage = {.storage = true}, .update = Buffer::Update::Dynamic});
        dispatch.resources[place(program, "results")].buffer = graphics().createBuffer(260, {.usage = {.storage = true}, .update = Buffer::Update::Dynamic});
        dispatch.resources[place(program, "painted")].texture = painted;
        dispatch.resources[place(program, "source_texture")].texture = graphics().getWhiteTexture();
        return dispatch;
    }

    // A renderer that draws nothing and fails in the step of the frame that a test picks: while it prepares, before the frame took anything, or while its entry draws, once the queued work ran.
    class FailingSource final : public FrameSource {
      public:
        enum class Step : std::uint8_t {
            None,
            Prepare,
            Draw,
        };

        void beginFrame(FrameComposer&) override {}
        void closeEntry() override {}
        void prepare(FrameComposer&) override {
            fail(Step::Prepare);
        }
        void upload(FrameComposer&) override {}
        [[nodiscard]] bool readsScreen() const override {
            return false;
        }
        void addOffscreenPasses(FrameComposer&, std::size_t) override {}
        void addCompositePasses(FrameComposer&, std::size_t, FrameTarget& target) override {
            target.addPass("failing-composite", [this](const RenderGraph&) { fail(Step::Draw); });
        }
        void endFrame() noexcept override {}
        void reportStats(debug::Counters&) const override {}

        Step failing = Step::None;

      private:
        void fail(Step step) const {
            if (failing == step) {
                throw std::runtime_error("The renderer failed.");
            }
        }
    };

    // Plays a frame of the composer with the entry of the source.
    void playFrame(FrameComposer& composer, FailingSource& source) {
        composer.beginFrame(fixture.engine().getService<Viewport>(), math::Color::black());
        static_cast<void>(composer.addEntry(source, 0, 0));
        composer.endFrame(false);
    }

    [[nodiscard]] int countDispatches() {
        return fixture.device().getGpu().getLastFrame().dispatches;
    }

    // Runs the dispatches in a frame of a composer of its own, which records the frame on the null device.
    void playFrame(const ComputeProgram& program, std::span<const ComputeProgram::Dispatch> dispatches) {
        FrameComposer composer(graphics(), fixture.engine().getJobs());
        composer.beginFrame(fixture.engine().getService<Viewport>(), math::Color::black());
        for (const ComputeProgram::Dispatch& dispatch : dispatches) {
            composer.dispatch(program, dispatch);
        }

        composer.endFrame(false);
    }

    // Expects the dispatch to be refused with a sentence that holds the text.
    void expectRefused(const ComputeProgram& program, const ComputeProgram::Dispatch& dispatch, std::string_view text) {
        try {
            program.check(graphics(), dispatch);
            ADD_FAILURE() << "The dispatch was not refused, while a refusal that holds \"" << text << "\" was expected.";
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string_view(error.what()).find(text), std::string_view::npos) << error.what();
        }
    }

    test::EngineFixture fixture;
    Texture painted = graphics().createStorageTexture({.width = 8, .height = 8, .format = gpu::Device::PixelFormat::Rgba16Float});
};

TEST_F(ComputeProgramTest, ReadsTheBindingsAndTheWorkgroupsOfItsProgram) {
    const ComputeProgram program(graphics(), readShader(), "scatter");
    EXPECT_EQ(program.getName(), "scatter");
    EXPECT_EQ(program.getWorkgroupSize(graphics()), (std::array<int, 3>{8, 8, 1}));
    ASSERT_EQ(program.getBindings(graphics()).size(), 5U);

    const ComputeProgram::Binding& params = program.getBindings(graphics())[place(program, "scatter_params")];
    EXPECT_EQ(params.kind, ComputeProgram::Kind::UniformBuffer);
    EXPECT_EQ(params.size, 16U);
    const ComputeProgram::Binding& weights = program.getBindings(graphics())[place(program, "weights")];
    EXPECT_EQ(weights.kind, ComputeProgram::Kind::StorageBuffer);
    EXPECT_FALSE(weights.writable);
    EXPECT_EQ(weights.stride, 4U);
    const ComputeProgram::Binding& results = program.getBindings(graphics())[place(program, "results")];
    EXPECT_TRUE(results.writable);
    EXPECT_EQ(results.size, 4U);
    const ComputeProgram::Binding& image = program.getBindings(graphics())[place(program, "painted")];
    EXPECT_EQ(image.kind, ComputeProgram::Kind::StorageImage);
    EXPECT_EQ(image.format, gpu::Device::PixelFormat::Rgba16Float);
    EXPECT_FALSE(image.readable);
    EXPECT_EQ(program.getBindings(graphics())[place(program, "source_texture")].kind, ComputeProgram::Kind::Texture);

    EXPECT_THROW(ComputeProgram(graphics(), readShader(), "flat"), std::invalid_argument);
    EXPECT_THROW(ComputeProgram(graphics(), readShader(), "missing"), std::invalid_argument);
}

// The dispatches of a frame run in one compute pass before its passes, the one with workgroups and the one whose workgroups a buffer holds alike.
TEST_F(ComputeProgramTest, RunsTheDispatchesOfAFrameInOneComputePass) {
    const ComputeProgram program(graphics(), readShader(), "scatter");
    std::array<ComputeProgram::Dispatch, 2> dispatches{makeDispatch(program), makeDispatch(program)};
    dispatches[0].groups = {1, 1, 1};
    const std::array<std::uint32_t, 3> groups{1, 1, 1};
    dispatches[1].indirect = graphics().createBuffer(std::as_bytes(std::span(groups)), {.usage = {.indirect = true}});
    playFrame(program, dispatches);

    const gpu::NullDevice::FrameRecord& frame = fixture.device().getGpu().getLastFrame();
    EXPECT_EQ(frame.computePasses, 1);
    EXPECT_EQ(frame.dispatches, 2);
}

// Nothing asks again for work that an app queued once, such as a step of a simulation, so a frame that fails runs it whichever step failed, and the next frame never runs it again.
TEST_F(ComputeProgramTest, RunsTheDispatchesOfAFrameThatFailsOnce) {
    const ComputeProgram program(graphics(), readShader(), "scatter");
    const ComputeProgram::Dispatch dispatch = makeDispatch(program);
    for (const FailingSource::Step step : {FailingSource::Step::Prepare, FailingSource::Step::Draw}) {
        FrameComposer composer(graphics(), fixture.engine().getJobs());
        FailingSource source;
        composer.addSource(source);
        source.failing = step;
        composer.dispatch(program, dispatch);
        EXPECT_THROW(playFrame(composer, source), std::runtime_error);
        EXPECT_EQ(countDispatches(), 1);
        EXPECT_FALSE(composer.hasCommittedFrame());

        source.failing = FailingSource::Step::None;
        playFrame(composer, source);
        EXPECT_EQ(countDispatches(), 0);
        EXPECT_TRUE(composer.hasCommittedFrame());
    }
}

// A dispatch whose shader changed under it leaves the queue with its failure, and the ones after it still run.
TEST_F(ComputeProgramTest, RunsTheDispatchesAfterOneThatFails) {
    Shader changing = readShader();
    const ComputeProgram broken(graphics(), changing, "scatter");
    const ComputeProgram program(graphics(), readShader(), "scatter");
    const ComputeProgram::Dispatch dispatch = makeDispatch(program);
    FrameComposer composer(graphics(), fixture.engine().getJobs());
    FailingSource source;
    composer.addSource(source);
    composer.dispatch(broken, makeDispatch(broken));
    composer.dispatch(program, dispatch);
    changing.replace(Shader::parse(test::MaterialShaders::tint(), "shaders/tint.shader"));
    EXPECT_THROW(playFrame(composer, source), std::invalid_argument);
    EXPECT_EQ(countDispatches(), 1);

    playFrame(composer, source);
    EXPECT_EQ(countDispatches(), 0);
}

// The queued work of an embedded app runs when the frame around it fails, when its own frame fails before it joined that one, and in the next frame when nothing rendered it.
TEST_F(ComputeProgramTest, RunsTheDispatchesOfAFrameThatJoinsAnotherOne) {
    const ComputeProgram program(graphics(), readShader(), "scatter");
    const ComputeProgram::Dispatch dispatch = makeDispatch(program);
    FrameComposer outer(graphics(), fixture.engine().getJobs());
    FrameComposer inner(graphics(), fixture.engine().getJobs());
    FailingSource around;
    FailingSource embedded;
    outer.addSource(around);
    inner.addSource(embedded);
    int ran = 0;
    // clang-format off
    inner.joinFrames(outer, [&] {
        inner.renderFrame();
        ran += countDispatches();
    });
    // clang-format on

    around.failing = FailingSource::Step::Prepare;
    inner.dispatch(program, dispatch);
    playFrame(inner, embedded);
    EXPECT_THROW(playFrame(outer, around), std::runtime_error);
    EXPECT_EQ(ran, 1);
    EXPECT_FALSE(inner.isWaiting());

    around.failing = FailingSource::Step::None;
    embedded.failing = FailingSource::Step::Prepare;
    inner.dispatch(program, dispatch);
    EXPECT_THROW(playFrame(inner, embedded), std::runtime_error);
    playFrame(outer, around);
    EXPECT_EQ(ran, 2);

    embedded.failing = FailingSource::Step::None;
    inner.dispatch(program, dispatch);
    playFrame(inner, embedded);
    inner.dropFrame();
    playFrame(outer, around);
    EXPECT_EQ(ran, 2);
    inner.submitWork();
    playFrame(outer, around);
    EXPECT_EQ(ran, 3);
}

// A program that an app asks for compiles in the background and tells when it is ready, while a dispatch that does not wait for it compiles it on the spot and runs in its frame.
TEST_F(ComputeProgramTest, CompilesInTheBackgroundUntilADispatchNeedsIt) {
    fixture.device().getGpu().holdPipelines(true);
    const ComputeProgram asked(graphics(), readShader(), "scatter");
    const ComputeProgram dispatched(graphics(), readShader(), "scatter");
    fixture.frames(3);
    EXPECT_FALSE(asked.isReady(graphics()));
    EXPECT_FALSE(dispatched.isReady(graphics()));

    const std::array<ComputeProgram::Dispatch, 1> dispatches{makeDispatch(dispatched)};
    playFrame(dispatched, dispatches);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().dispatches, 1);
    EXPECT_TRUE(dispatched.isReady(graphics()));
    EXPECT_FALSE(asked.isReady(graphics()));

    fixture.device().getGpu().holdPipelines(false);
    EXPECT_TRUE(fixture.frameUntil([&] { return asked.isReady(graphics()); }));
}

// An app that redraws on change draws frames while a program that it asked for compiles, so its update sees the program become ready, and rests again after that.
TEST_F(ComputeProgramTest, AsksAnAppThatRedrawsOnChangeForFramesWhileItCompiles) {
    core::Engine& engine = fixture.engine();
    engine.setRedraw(platform::Window::Redraw::OnChange);
    const int settle = static_cast<int>(core::Engine::kSettleFrames) + 2;
    fixture.frames(settle);
    // clang-format off
    const auto countDrawn = [&](int frames) {
        int drawn = 0;
        for (int frame = 0; frame < frames; ++frame) {
            fixture.frames(1);
            drawn += engine.isDrawing() ? 1 : 0;
        }

        return drawn;
    };
    // clang-format on
    EXPECT_EQ(countDrawn(10), 0);

    fixture.device().getGpu().holdPipelines(true);
    const ComputeProgram program(graphics(), readShader(), "scatter");
    EXPECT_FALSE(program.isReady(graphics()));
    EXPECT_EQ(countDrawn(10), 10);

    fixture.device().getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([&] { return program.isReady(graphics()); }));
    fixture.frames(settle);
    EXPECT_EQ(countDrawn(10), 0);
}

// A program that does not compile says why, with the names of its shader and of itself, every time it is asked for, until its shader takes new contents.
TEST_F(ComputeProgramTest, SaysWhyItDoesNotCompileUntilItsShaderChanges) {
    fixture.device().getGpu().refusePipelines(true);
    Shader shader = readShader();
    const ComputeProgram program(graphics(), shader, "scatter");
    // clang-format off
    const auto findFailure = [&]() -> std::string {
        try {
            static_cast<void>(program.isReady(graphics()));
        } catch (const std::runtime_error& error) {
            return error.what();
        }

        return {};
    };
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return !findFailure().empty(); }));
    EXPECT_NE(findFailure().find("\"compute/scatter\""), std::string::npos) << findFailure();

    fixture.device().getGpu().refusePipelines(false);
    EXPECT_FALSE(findFailure().empty()) << "The same contents fail the same way.";
    shader.replace(readShader());
    EXPECT_TRUE(fixture.frameUntil([&] { return program.isReady(graphics()); }));
}

// Each refusal names the binding and what it takes, before the frame renders.
TEST_F(ComputeProgramTest, RefusesWhatADispatchBindsAgainstItsBindings) {
    const ComputeProgram program(graphics(), readShader(), "scatter");
    const ComputeProgram::Dispatch valid = makeDispatch(program);
    EXPECT_NO_THROW(program.check(graphics(), valid));

    ComputeProgram::Dispatch dispatch = valid;
    dispatch.resources[place(program, "weights")].buffer = {};
    expectRefused(program, dispatch, "\"weights\"");

    dispatch = valid;
    dispatch.resources[place(program, "results")].buffer = graphics().createBuffer(260, {.usage = {.storage = true}, .update = Buffer::Update::Dynamic});
    dispatch.resources[place(program, "weights")].buffer = dispatch.resources[place(program, "results")].buffer;
    expectRefused(program, dispatch, "binds too");

    dispatch = valid;
    dispatch.resources[place(program, "painted")].texture = graphics().getWhiteTexture();
    expectRefused(program, dispatch, "storage texture");

    dispatch = valid;
    dispatch.resources[place(program, "source_texture")].texture = painted;
    expectRefused(program, dispatch, "mip level 0");

    dispatch = valid;
    dispatch.groups = {graphics().getGpu().getCapabilities().maxWorkgroupCount + 1, 1, 1};
    expectRefused(program, dispatch, "workgroups");

    dispatch = valid;
    dispatch.indirect = dispatch.resources[place(program, "weights")].buffer;
    expectRefused(program, dispatch, "usage \"indirect\"");

    dispatch = valid;
    dispatch.indirect = graphics().createBuffer(16, {.usage = {.storage = true, .indirect = true}, .update = Buffer::Update::Dynamic});
    dispatch.resources[place(program, "results")].buffer = dispatch.indirect;
    expectRefused(program, dispatch, "reads its workgroups from");
}

// A storage texture is flat, an array or a volume of a format that the device writes, and filters when the texture blends its pixels, with every mip level when it asks for mipmaps.
TEST_F(ComputeProgramTest, MakesStorageTexturesOfTheKindsAndFormatsThatTheDeviceWrites) {
    const Texture texture = graphics().createStorageTexture({.type = gpu::Device::TextureType::Volume, .width = 4, .height = 4, .depth = 4, .format = gpu::Device::PixelFormat::Rgba16Float}, {.mipmaps = true});
    EXPECT_TRUE(texture.isStorage());
    EXPECT_EQ(texture.getMipLevels(), 3);
    EXPECT_THROW(static_cast<void>(graphics().createStorageTexture({.type = gpu::Device::TextureType::Cube, .width = 4, .height = 4, .layers = 6})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics().createStorageTexture({.width = 4, .height = 4, .format = gpu::Device::PixelFormat::Bgra8})), std::invalid_argument);
    EXPECT_EQ(graphics().createStorageTexture({.width = 4, .height = 4, .format = gpu::Device::PixelFormat::R32Float}).getFormat(), gpu::Device::PixelFormat::R32Float);
    EXPECT_THROW(static_cast<void>(graphics().createStorageTexture({.width = 4, .height = 4, .format = gpu::Device::PixelFormat::R32Float}, {.filter = Texture::Filter::Linear})), std::invalid_argument);
}

// A device without compute programs makes no storage texture and takes no compute program.
TEST(ComputeWithoutDeviceTest, RefusesStorageTexturesAndComputePrograms) {
    gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
    capabilities.compute = false;
    test::EngineFixture::Options options;
    options.gpuDevice = [capabilities] { return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities); };
    test::EngineFixture fixture({}, nullptr, options);
    Device& graphics = fixture.engine().getGraphics();
    const Shader shader = Shader::parse(test::MaterialShaders::read("compute"), "shaders/compute.shader");
    EXPECT_THROW(static_cast<void>(graphics.createStorageTexture({.width = 4, .height = 4})), std::invalid_argument);
    EXPECT_THROW(ComputeProgram(graphics, shader, "scatter"), std::runtime_error);
}

} // namespace haylen::graphics
