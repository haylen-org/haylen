#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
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
#include "haylen/gpu/PipelineFile.hpp"
#include "haylen/graphics/Shader.hpp"
#include "support/EventLoop.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::gpu {

// The pipelines of a device away from the frames: many that compile on a queue while frames play, and those that a later device takes from the folder of an earlier one.
class GpuPipelineCacheTest : public test::GpuFixture {
  protected:
    static constexpr int kSize = 8;
    static constexpr math::Color kColor{0.2F, 0.4F, 0.6F, 1.0F};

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

// A level that needs a hundred pipelines asks for them all at once, and each of them draws once the device compiled it. The frames that play meanwhile wait for none of them, which shows where the device compiles on the queue, since the queue holds every pipeline back until those frames came back. The other graphics APIs compile in their driver, whose pace no test holds.
TEST_P(GpuPipelineCacheTest, PlaysFramesWhileTheQueueHoldsAHundredPipelinesBack) {
    constexpr std::array<Device::BlendFactor, 5> kSources{Device::BlendFactor::Zero, Device::BlendFactor::One, Device::BlendFactor::SourceAlpha, Device::BlendFactor::OneMinusSourceAlpha, Device::BlendFactor::DestinationAlpha};
    constexpr std::array<Device::BlendOperation, 5> kOperations{Device::BlendOperation::Add, Device::BlendOperation::Subtract, Device::BlendOperation::ReverseSubtract, Device::BlendOperation::Minimum, Device::BlendOperation::Maximum};
    constexpr std::array<Device::ColorMask, 4> kMasks{Device::ColorMask::All, Device::ColorMask::Rgb, Device::ColorMask::Red, Device::ColorMask::Green};
    const Device::Program plane = program("plane");
    const Device::Image target = makeTarget(kSize, kSize);
    const Device::Pipeline ready = makePlanePipeline(std::array<Device::ColorTarget, 1>{});

    // A frame that waits for the queue comes back only once the queue gives up, and a test that ends early lets the queue go with the promise.
    const bool queued = GetParam() == Api::Vulkan || GetParam() == Api::Direct3D12;
    const auto gaveUp = std::make_shared<std::atomic<bool>>(false);
    std::promise<void> framesPlayed;
    if (queued) {
        // clang-format off
        static_cast<void>(queue.post([gaveUp, played = framesPlayed.get_future().share()] {
            gaveUp->store(played.wait_for(std::chrono::seconds(20)) == std::future_status::timeout);
        }));
        // clang-format on
    }

    // The factors and the operations give 25 blends, and the write masks make four pipelines of each one.
    std::vector<Device::Pipeline> pipelines;
    for (std::size_t index = 0; index < 100; ++index) {
        const Device::Blend blend{.enabled = true, .sourceColor = kSources[index % 5], .destinationColor = Device::BlendFactor::One, .colorOperation = kOperations[index / 5 % 5]};
        const std::array<Device::ColorTarget, 1> colors{{{.writeMask = kMasks[index / 25], .blend = blend}}};
        pipelines.push_back(device().makePipeline({.program = plane, .colors = colors, .compileQueue = &queue, .label = "haylen-test-hundred"}));
    }

    for (int frame = 0; frame < 4; ++frame) {
        draw(device(), ready, target);
    }

    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), kColor));
    // clang-format off
    const auto countCompiling = [&] {
        return std::ranges::count_if(pipelines, [&](Device::Pipeline pipeline) { return device().getPipelineState(pipeline) == Device::PipelineState::Compiling; });
    };
    // clang-format on
    if (queued) {
        EXPECT_EQ(countCompiling(), std::ssize(pipelines)) << "The device compiled a pipeline away from its queue.";
        EXPECT_FALSE(gaveUp->load()) << "A frame waited for the pipelines of the queue.";
    }

    framesPlayed.set_value();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(120);
    while (countCompiling() > 0 && std::chrono::steady_clock::now() < deadline) {
        draw(device(), ready, target);
        test::EventLoop::yield();
    }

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

// The second run of an app draws the same through the pipelines that the first one kept, and a run that finds damaged files in their place compiles them again without an error.
TEST_P(GpuPipelineCacheTest, TakesThePipelinesThatAnEarlierRunKept) {
    if (GetParam() == Api::Metal || GetParam() == Api::WebGpu || GetParam() == Api::WebGl2) {
        GTEST_SKIP() << "Metal and the browsers keep the pipelines of an app between its runs themselves, so their devices keep none.";
    }

    const test::TemporaryDirectory folder;
    const Run first = play(folder.getPath());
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
    EXPECT_TRUE(isNear(damaged.drawn, kColor));
    EXPECT_EQ(damaged.counts, first.counts);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuPipelineCacheTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuPipelineCacheTest);

} // namespace haylen::gpu
