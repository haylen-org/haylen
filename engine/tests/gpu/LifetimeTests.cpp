#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/graphics/Shader.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EventLoop.hpp"
#include "varn/runtime/Scheduler.h"
#include "varn/runtime/TaskPool.h"

namespace haylen::gpu {

class GpuLifetimeTest : public test::GpuFixture {
  protected:
    static constexpr int kSize = 8;

    // Draws a frame of the plane into the target with the uniforms of the color and a dynamic buffer of the frame, like the steady frames of an app.
    void drawFrame(Device::Image target, Device::Pipeline pipeline, Device::Buffer buffer, math::Color color) {
        const std::array<float, 4> written{color.r, color.g, color.b, color.a};
        device().writeBuffer(buffer, 0, std::as_bytes(std::span(written)));
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        device().pushDebugGroup("haylen-test-frame");
        device().beginPass({.colors = colors, .label = "haylen-test-frame"});
        device().pushDebugGroup("haylen-test-planes");
        device().applyPipeline(pipeline);

        for (int draw = 0; draw < 4; ++draw) {
            drawPlane(color);
        }

        device().popDebugGroup();
        device().endPass();
        device().popDebugGroup();
        device().commit();
    }
};

// Objects destroyed right after the frame that uses them was committed stay alive for the GPU until that frame ends, so the frames draw what they recorded.
TEST_P(GpuLifetimeTest, DestroysObjectsWhileTheirFramesAreInFlight) {
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Image target = makeTarget(kSize, kSize);
    const Device::Sampler sampler = device().makeSampler({});
    for (int frame = 0; frame < 32; ++frame) {
        const math::Color color{static_cast<float>(frame % 4) / 3.0F, 0.5F, 1.0F, 1.0F};
        const std::array<std::byte, 4> texel{static_cast<std::byte>(frame * 8), std::byte{128}, std::byte{255}, std::byte{255}};
        const std::array<std::span<const std::byte>, 1> levels{texel};
        const Device::Image texture = device().makeImage({.width = 1, .height = 1, .levels = levels, .label = "haylen-test-transient"});
        const Device::Image transient = device().makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-transient-target"});
        const Device::Pipeline plane = device().makePipeline({.program = program("plane"), .colors = formats, .label = "haylen-test-transient-plane"});
        const Device::Pipeline copy = device().makePipeline({.program = program("textured"), .colors = formats, .label = "haylen-test-transient-copy"});

        const std::array<Device::ColorAttachment, 1> first{{{.image = transient, .clear = math::Color::black()}}};
        device().beginPass({.colors = first});
        device().applyPipeline(plane);
        drawPlane(color);
        device().endPass();

        const std::array<Device::ColorAttachment, 1> second{{{.image = target}}};
        const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
        device().beginPass({.colors = second});
        device().applyPipeline(copy);
        Device::Bindings bindings;
        bindings.textures[0] = frame % 2 == 0 ? transient : texture;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        device().destroy(texture);
        device().destroy(transient);
        device().destroy(plane);
        device().destroy(copy);
    }

    // The last frame copied the texel of frame 31.
    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), math::Color::fromRgba8(248, 128, 255, 255)));
    device().destroy(sampler);
}

// A readback that goes before its copy ran leaves the copy its memory, which the device keeps until the frame that copies finished, so the frames after it draw and read as before.
TEST_P(GpuLifetimeTest, LetsGoOfReadbacksBeforeTheirCopiesRan) {
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<std::byte, 16> bytes{};
    const Device::Buffer buffer = device().makeBuffer({.data = bytes, .usage = {.copySource = true}, .label = "haylen-test-dropped-copies"});
    const Device::Pipeline plane = device().makePipeline({.program = program("plane"), .colors = formats, .label = "haylen-test-dropped-plane"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
    for (int frame = 0; frame < 8; ++frame) {
        device().beginPass({.colors = colors});
        device().applyPipeline(plane);
        drawPlane({0.0F, 0.0F, 1.0F, 1.0F});
        device().endPass();
        device().commit();

        std::unique_ptr<Device::Readback> image = device().readImage(target, kSize, kSize, Device::ReadbackLayout::Rgba8);
        std::unique_ptr<Device::Readback> range = device().readBuffer(buffer, 0, bytes.size());
        image.reset();
        range.reset();
    }

    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), {0.0F, 0.0F, 1.0F, 1.0F}));
    device().destroy(plane);
    device().destroy(buffer);
}

// Frames that draw what the frames before them drew allocate nothing and keep every pool of the device as it was.
TEST_P(GpuLifetimeTest, RunsManyFramesWithoutGrowing) {
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = makePlanePipeline(formats);
    const Device::Buffer buffer = device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-steady"});
    for (int frame = 0; frame < 60; ++frame) {
        drawFrame(target, pipeline, buffer, math::Color::white());
    }

    std::vector<Device::Pool> before;
    device().readPools(before);

    const test::AllocationTracker tracker;

    for (int frame = 0; frame < 240; ++frame) {
        drawFrame(target, pipeline, buffer, math::Color::white());
    }

    EXPECT_EQ(tracker.getTotal(), 0U);

    std::vector<Device::Pool> after;
    device().readPools(after);
    ASSERT_EQ(after.size(), before.size());

    for (std::size_t index = 0; index < after.size(); ++index) {
        EXPECT_EQ(after[index].used, before[index].used) << after[index].name;
    }

    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), math::Color::white()));
    device().destroy(buffer);
}

// The destroys of a device must not fail, so destroying objects that a frame in flight drew with allocates nothing, whichever kinds they are.
TEST_P(GpuLifetimeTest, DestroysObjectsWithoutAllocating) {
    const std::array<Device::ColorTarget, 1> formats{};
    const std::array<std::byte, 4> texel{std::byte{255}, std::byte{0}, std::byte{0}, std::byte{255}};
    const std::array<std::span<const std::byte>, 1> levels{texel};
    const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
    std::vector<Device::Image> madeImages;
    std::vector<Device::Pipeline> pipelines;
    std::vector<Device::Sampler> samplers;
    std::vector<Device::Buffer> buffers;
    for (int object = 0; object < 8; ++object) {
        madeImages.push_back(device().makeImage({.width = 1, .height = 1, .levels = levels, .label = "haylen-test-destroyed-texture"}));
        madeImages.push_back(device().makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-destroyed-target"}));
        pipelines.push_back(device().makePipeline({.program = program("textured"), .colors = formats, .label = "haylen-test-destroyed-pipeline"}));
        samplers.push_back(device().makeSampler({.label = "haylen-test-destroyed-sampler"}));
        buffers.push_back(device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-destroyed-buffer"}));
    }

    for (std::size_t object = 0; object < pipelines.size(); ++object) {
        const std::array<float, 4> written{1.0F, 1.0F, 1.0F, 1.0F};
        device().writeBuffer(buffers[object], 0, std::as_bytes(std::span(written)));
        const std::array<Device::ColorAttachment, 1> colors{{{.image = madeImages[(object * 2) + 1]}}};
        device().beginPass({.colors = colors});
        device().applyPipeline(pipelines[object]);
        Device::Bindings bindings;
        bindings.textures[0] = madeImages[object * 2];
        bindings.samplers[0] = samplers[object];
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
    }

    device().commit();

    const test::AllocationTracker tracker;
    for (std::size_t object = 0; object < pipelines.size(); ++object) {
        device().destroy(madeImages[object * 2]);
        device().destroy(madeImages[(object * 2) + 1]);
        device().destroy(pipelines[object]);
        device().destroy(samplers[object]);
        device().destroy(buffers[object]);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A device that measures the GPU reports the time of the frames it finished.
TEST_P(GpuLifetimeTest, MeasuresTheFramesOfTheGpuWhereItCan) {
    if (!capabilities().gpuTiming) {
        EXPECT_FALSE(device().getGpuFrameSeconds().has_value());
        return;
    }

    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = makePlanePipeline(formats);
    const Device::Buffer buffer = device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-timed"});
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (!device().getGpuFrameSeconds() && std::chrono::steady_clock::now() < deadline) {
        drawFrame(target, pipeline, buffer, math::Color::white());
        test::EventLoop::yield();
    }

    ASSERT_TRUE(device().getGpuFrameSeconds().has_value());
    EXPECT_GE(*device().getGpuFrameSeconds(), 0.0);
    device().destroy(buffer);
}

// Programs prepared ahead on the queue of preparations are made from the same descriptions and draw like the others, and no preparation starts a worker of the I/O pool, whose workers end once idle and whose bursts start one for each waiting job, while a driver may keep memory for every thread that calls it.
TEST_P(GpuLifetimeTest, MakesProgramsThatItPreparedAhead) {
    core::JobSystem ownJobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue ownPreparations(ownJobs, core::JobSystem::Pool::Task);
    const graphics::Shader prepared = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
    static_cast<void>(prepared.getResource()->request(device(), ownPreparations, "plane"));
    EXPECT_EQ(ownPreparations.drain(), nullptr);
    prepared.getResource()->prepare(device(), ownPreparations, "plane");
    EXPECT_EQ(ownPreparations.drain(), nullptr);
    EXPECT_EQ(ownJobs.getScheduler().ioPool().threadCount(), 0U);

    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = device().makePipeline({.program = prepared.getResource()->getProgram(device(), ownPreparations, "plane").program.get(), .colors = formats, .label = "haylen-test-prepared"});
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
    device().beginPass({.colors = colors});
    device().applyPipeline(pipeline);
    drawPlane({0.0F, 1.0F, 0.0F, 1.0F});
    device().endPass();
    device().commit();
    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), {0.0F, 1.0F, 0.0F, 1.0F}));

    device().destroy(pipeline);
    device().destroy(prepared.getResource()->getProgram(device(), ownPreparations, "plane").program.get());
    prepared.getResource()->compiled.clear();
}

// A device that the engine releases is no lost device, so the end of it that WebGPU reports in a later turn of the event loop logs no error. The devices of the other APIs report no end of a device that the engine releases.
TEST_P(GpuLifetimeTest, ReleasesADeviceWithoutReportingItLost) {
    if (GetParam() != Device::Api::WebGpu) {
        GTEST_SKIP() << "Only WebGPU reports the end of a device that the engine releases.";
    }

    std::unique_ptr<test::OffscreenSurface> releasedSurface;
    std::unique_ptr<Device> released = makeDevice(GetParam(), releasedSurface);
    EXPECT_FALSE(released->isLost());
    released.reset();

    for (int turn = 0; turn < 8; ++turn) {
        test::EventLoop::yield();
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuLifetimeTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuLifetimeTest);

} // namespace haylen::gpu
