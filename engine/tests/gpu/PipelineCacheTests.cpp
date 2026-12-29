#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "graphics/ResourceGraveyard.hpp"
#include "graphics/ShaderResource.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/PipelineFile.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/graphics/Shader.hpp"
#include "support/EventLoop.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::gpu {

// The pipelines of a device away from the frames: many that compile on a queue while frames play, and those that a later device takes from the folder of an earlier one.
class GpuPipelineCacheTest : public test::GpuFixture {
  protected:
    static constexpr int kSize = 8;
    static constexpr math::Color kColor{0.2F, 0.4F, 0.6F, 1.0F};

    // A device of OpenGL that ends takes the context of the thread with its surface, so the device of the fixture gets its own context back.
    void takeContextBack() {
        const std::optional<Surface>& own = offscreen().getSurface();
        if (own && own->gl != nullptr) {
            own->gl->makeCurrent();
        }
    }

    // A run of an app whose device keeps its pipelines in the folder: it draws the plane with a new device, reads what it drew, keeps the pipelines and ends.
    struct Run {
        Device::PipelineCounts counts;
        math::Color drawn;
    };

    [[nodiscard]] Run play(const std::filesystem::path& folder) {
        DeviceOptions options = getDeviceOptions();
        options.pipelineCache = PipelineFile::Location{.folder = folder, .build = "1"};
        std::unique_ptr<test::OffscreenSurface> canvas;
        const std::unique_ptr<Device> played = makeDevice(GetParam(), canvas, options);
        const auto released = std::make_shared<graphics::ResourceGraveyard>();
        Run run;
        {
            graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
            shader.getResource()->graveyard = released;
            const std::array<Device::ColorTarget, 1> formats{};
            const Device::Pipeline pipeline = played->makePipeline({.program = shader.getResource()->getProgram(*played, queue, "plane").program.get(), .colors = formats, .label = "haylen-test-kept"});
            const Device::Image target = played->makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-target"});
            draw(*played, pipeline, target);
            run.drawn = readCenter(*played, target);
            run.counts = played->getPipelineCounts();
            played->keepPipelines(queue);
            EXPECT_FALSE(queue.drain());
            played->destroy(pipeline);
            played->destroy(target);
        }

        collect(*played, *released);
        played->commit();
        return run;
    }

    static void draw(Device& device, Device::Pipeline pipeline, Device::Image target) {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        const std::array<float, 8> params{kColor.r, kColor.g, kColor.b, kColor.a};
        device.beginPass({.colors = colors});
        device.applyPipeline(pipeline);
        device.applyBindings({});
        device.applyUniforms(0, std::as_bytes(std::span(params)));
        device.draw(0, 3, 1);
        device.endPass();
        device.commit();
    }

    [[nodiscard]] static math::Color readCenter(Device& device, Device::Image target) {
        const std::unique_ptr<Device::Readback> copy = device.readImage(target, kSize, kSize, Device::ReadbackLayout::Rgba8);
        const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
        while (std::chrono::steady_clock::now() < deadline) {
            if (std::optional<std::vector<std::uint8_t>> pixels = copy->poll()) {
                return Pixels{.width = kSize, .height = kSize, .bytes = std::move(*pixels)}.at(kSize / 2, kSize / 2);
            }

            device.commit();
            test::EventLoop::yield();
        }

        ADD_FAILURE() << "The copy of the render target did not finish.";
        return math::Color::black();
    }

    core::JobSystem compileJobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    core::SerialQueue queue{compileJobs, core::JobSystem::Pool::Task};
};

// A level that needs a thousand pipelines asks for them all at once, and the frames that play meanwhile neither wait for them nor draw with one that is not ready.
TEST_P(GpuPipelineCacheTest, PlaysFramesWhileAThousandPipelinesCompile) {
    constexpr std::array<Device::BlendFactor, 5> kSources{Device::BlendFactor::Zero, Device::BlendFactor::One, Device::BlendFactor::SourceAlpha, Device::BlendFactor::OneMinusSourceAlpha, Device::BlendFactor::DestinationAlpha};
    constexpr std::array<Device::BlendOperation, 5> kOperations{Device::BlendOperation::Add, Device::BlendOperation::Subtract, Device::BlendOperation::ReverseSubtract, Device::BlendOperation::Minimum, Device::BlendOperation::Maximum};
    const Device::Program plane = program("plane");
    const Device::Image target = makeTarget(kSize, kSize);
    const Device::Pipeline ready = makePlanePipeline(std::array<Device::ColorTarget, 1>{});
    std::vector<Device::Pipeline> pipelines;
    // The factors and the operations give 250 blends, and the write masks of the red and the green channel make four pipelines of each one.
    for (int index = 0; index < 1000; ++index) {
        const auto digit = [index](int unit, std::size_t size) { return static_cast<std::size_t>(index / unit) % size; };
        const Device::Blend blend{.enabled = true, .sourceColor = kSources[digit(1, 5)], .destinationColor = kSources[digit(5, 5)], .colorOperation = kOperations[digit(25, 5)], .sourceAlpha = digit(125, 2) == 0 ? Device::BlendFactor::One : Device::BlendFactor::SourceAlpha};
        constexpr std::array<Device::ColorMask, 4> kMasks{Device::ColorMask::All, Device::ColorMask::Rgb, Device::ColorMask::Red, Device::ColorMask::Green};
        const std::array<Device::ColorTarget, 1> colors{{{.writeMask = kMasks[digit(250, 4)], .blend = blend}}};
        pipelines.push_back(device().makePipeline({.program = plane, .colors = colors, .compileQueue = &queue, .label = "haylen-test-thousand"}));
    }

    // clang-format off
    const auto isCompiling = [&] {
        return std::ranges::any_of(pipelines, [&](Device::Pipeline pipeline) { return device().getPipelineState(pipeline) == Device::PipelineState::Compiling; });
    };
    // clang-format on
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(120);
    while (isCompiling() && std::chrono::steady_clock::now() < deadline) {
        draw(device(), ready, target);
        test::EventLoop::yield();
    }

    ASSERT_FALSE(isCompiling());
    for (const Device::Pipeline pipeline : pipelines) {
        ASSERT_EQ(device().getPipelineState(pipeline), Device::PipelineState::Ready);
        draw(device(), pipeline, target);
    }

    draw(device(), ready, target);
    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), kColor));
    for (const Device::Pipeline pipeline : pipelines) {
        device().destroy(pipeline);
    }
}

// A device that a person closes the app of ends while its pipelines still wait behind another job of the queue, which reaches their places only once the device is gone.
TEST_P(GpuPipelineCacheTest, EndsWhileItsPipelinesWaitToCompile) {
    std::promise<void> leave;
    queue.post([left = leave.get_future()] { left.wait(); });
    {
        std::unique_ptr<test::OffscreenSurface> canvas;
        const std::unique_ptr<Device> ending = makeDevice(GetParam(), canvas, getDeviceOptions());
        const auto released = std::make_shared<graphics::ResourceGraveyard>();
        {
            graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
            shader.getResource()->graveyard = released;
            const std::array<Device::ColorTarget, 1> formats{};
            for (int index = 0; index < 8; ++index) {
                static_cast<void>(ending->makePipeline({.program = shader.getResource()->getProgram(*ending, getPreparations(), "plane").program.get(), .colors = formats, .compileQueue = &queue, .label = "haylen-test-ending"}));
            }
        }

        collect(*ending, *released);
    }

    takeContextBack();
    leave.set_value();
    EXPECT_FALSE(queue.drain());
}

// The second run of an app draws the same through the pipelines that the first one kept, and a run that finds damaged files in their place compiles them again without an error.
TEST_P(GpuPipelineCacheTest, TakesThePipelinesThatAnEarlierRunKept) {
    if (GetParam() == Api::Metal || GetParam() == Api::WebGpu || GetParam() == Api::WebGl2) {
        GTEST_SKIP() << "Metal and the browsers keep the pipelines of an app between its runs themselves, so their devices keep none.";
    }

    const test::TemporaryDirectory folder;
    const Run first = play(folder.getPath());
    takeContextBack();
    EXPECT_TRUE(isNear(first.drawn, kColor));
    EXPECT_GT(first.counts.compiled, 0U);
    if (std::filesystem::is_empty(folder.getPath())) {
        GTEST_SKIP() << "The driver of this machine hands no compiled programs over, so the device keeps none.";
    }

    const Run second = play(folder.getPath());
    EXPECT_TRUE(isNear(second.drawn, kColor));
    EXPECT_GT(second.counts.restored, 0U);

    // Storage that lost the end of every file.
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder.getPath())) {
        std::filesystem::resize_file(entry.path(), entry.file_size() / 2);
    }

    const Run damaged = play(folder.getPath());
    takeContextBack();
    EXPECT_TRUE(isNear(damaged.drawn, kColor));
    EXPECT_EQ(damaged.counts, first.counts);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuPipelineCacheTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuPipelineCacheTest);

} // namespace haylen::gpu
