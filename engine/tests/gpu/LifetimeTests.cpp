#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/NativeCommands.hpp"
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

        std::unique_ptr<Device::Readback> image = device().readImage(target, kSize, kSize, Device::PixelLayout::Rgba8);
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

// Objects that a hundred rounds make, draw with and destroy, as the scenes of an app that come and go do, leave the pools of the device as the first rounds left them, which made what the device keeps for all its frames.
TEST_P(GpuLifetimeTest, MakesAndDestroysObjectsAHundredTimesWithoutKeepingOne) {
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Program plane = program("plane");
    const Device::Program textured = program("textured");
    const Device::Image kept = makeTarget(kSize, kSize);
    const std::array<std::byte, 4> texel{std::byte{0}, std::byte{255}, std::byte{0}, std::byte{255}};
    const std::array<std::span<const std::byte>, 1> levels{texel};
    const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
    const std::array<float, 4> written{1.0F, 1.0F, 1.0F, 1.0F};
    // clang-format off
    const auto play = [&](bool reads) {
        const Device::Image texture = device().makeImage({.width = 1, .height = 1, .levels = levels, .label = "haylen-test-round-texture"});
        const Device::Image target = device().makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-round-target"});
        const Device::Image depth = device().makeImage({.width = kSize, .height = kSize, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "haylen-test-round-depth"});
        const Device::Sampler sampler = device().makeSampler({.label = "haylen-test-round-sampler"});
        const Device::Buffer buffer = device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-round-buffer"});
        const Device::DepthStencil depthStencil{.format = Device::PixelFormat::Depth32Float, .depthWrite = true};
        const Device::Pipeline filled = device().makePipeline({.program = plane, .colors = formats, .depthStencil = depthStencil, .label = "haylen-test-round-plane"});
        const Device::Pipeline copied = device().makePipeline({.program = textured, .colors = formats, .depthStencil = depthStencil, .label = "haylen-test-round-copy"});

        device().writeBuffer(buffer, 0, std::as_bytes(std::span(written)));
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        device().beginPass({.colors = colors, .depthStencil = Device::DepthStencilAttachment{.image = depth}});
        device().applyPipeline(filled);
        drawPlane(math::Color::white());
        device().applyPipeline(copied);
        Device::Bindings bindings;
        bindings.textures[0] = texture;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        if (reads) {
            EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), {0.0F, 1.0F, 0.0F, 1.0F}));
        }

        device().destroy(copied);
        device().destroy(filled);
        device().destroy(buffer);
        device().destroy(sampler);
        device().destroy(depth);
        device().destroy(target);
        device().destroy(texture);
    };

    // The read of the first frame waits until the GPU finished with what the rounds destroyed, and the second frame lets go of it.
    const auto readSettledPools = [&](std::vector<Device::Pool>& pools) {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = kept, .clear = math::Color::white()}}};
        for (int frame = 0; frame < 2; ++frame) {
            device().beginPass({.colors = colors, .label = "haylen-test-settle"});
            device().endPass();
            device().commit();
            EXPECT_TRUE(isNear(read(kept, kSize, kSize).at(4, 4), math::Color::white()));
        }

        device().readPools(pools);
    };
    // clang-format on

    for (int round = 0; round < 8; ++round) {
        play(false);
    }

    std::vector<Device::Pool> before;
    readSettledPools(before);
    for (int round = 0; round < 100; ++round) {
        play(round == 99);
    }

    std::vector<Device::Pool> after;
    readSettledPools(after);
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t index = 0; index < after.size(); ++index) {
        EXPECT_EQ(after[index].used, before[index].used) << after[index].name;
    }
}

// A thousand pipelines of different blends, made before the frames that draw with them, each fill a pixel of their own, and a frame that changes the pipeline for every draw makes none and allocates nothing.
TEST_P(GpuLifetimeTest, DrawsWithAThousandPipelinesWithoutMakingOneInAFrame) {
    using Factor = Device::BlendFactor;
    constexpr int kColumns = 40;
    constexpr int kRows = 25;
    constexpr std::size_t kCount = 1000;

    // Over opaque black, each of these factors keeps the color of an opaque source, and no factor of the destination adds any.
    constexpr std::array<Factor, 4> kSources{Factor::One, Factor::SourceAlpha, Factor::DestinationAlpha, Factor::OneMinusDestinationColor};
    constexpr std::array<Factor, 7> kDestinations{Factor::Zero, Factor::One, Factor::SourceColor, Factor::OneMinusSourceColor, Factor::SourceAlpha, Factor::OneMinusSourceAlpha, Factor::DestinationColor};
    constexpr std::array<Factor, 6> kAlphas{Factor::Zero, Factor::One, Factor::SourceAlpha, Factor::OneMinusSourceAlpha, Factor::DestinationAlpha, Factor::OneMinusDestinationAlpha};
    static_assert(kSources.size() * kDestinations.size() * kAlphas.size() * kAlphas.size() >= kCount);

    std::vector<Device::Pipeline> pipelines;
    for (std::size_t index = 0; index < kCount; ++index) {
        const std::size_t destination = index / kSources.size();
        const std::size_t alpha = destination / kDestinations.size();
        const Device::Blend blend{.enabled = true, .sourceColor = kSources[index % kSources.size()], .destinationColor = kDestinations[destination % kDestinations.size()], .sourceAlpha = kAlphas[alpha % kAlphas.size()], .destinationAlpha = kAlphas[alpha / kAlphas.size()]};
        const std::array<Device::ColorTarget, 1> colors{{{.blend = blend}}};
        pipelines.push_back(device().makePipeline({.program = program("plane"), .colors = colors, .label = "haylen-test-thousand"}));
    }

    // clang-format off
    const auto colorOf = [](std::size_t index) {
        return math::Color{static_cast<float>(index % kColumns) / static_cast<float>(kColumns - 1), static_cast<float>(index / kColumns) / static_cast<float>(kRows - 1), 1.0F, 1.0F};
    };
    // clang-format on
    const Device::Image target = makeTarget(kColumns, kRows);
    // clang-format off
    const auto drawAll = [&] {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
        device().beginPass({.colors = colors, .label = "haylen-test-thousand"});
        for (std::size_t index = 0; index < kCount; ++index) {
            device().applyPipeline(pipelines[index]);
            device().applyScissor({static_cast<float>(index % kColumns), static_cast<float>(index / kColumns), 1.0F, 1.0F});
            drawPlane(colorOf(index));
        }

        device().endPass();
        device().commit();
    };
    // clang-format on

    // The first frames grow the memory of the uniforms of every frame in flight.
    for (int frame = 0; frame < 16; ++frame) {
        drawAll();
    }

    std::vector<Device::Pool> before;
    device().readPools(before);
    const test::AllocationTracker tracker;
    drawAll();
    EXPECT_EQ(tracker.getTotal(), 0U);

    std::vector<Device::Pool> after;
    device().readPools(after);
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t index = 0; index < after.size(); ++index) {
        EXPECT_EQ(after[index].used, before[index].used) << after[index].name;
    }

    const Pixels pixels = read(target, kColumns, kRows);
    for (std::size_t index = 0; index < kCount; ++index) {
        math::Color seen = pixels.at(static_cast<int>(index % kColumns), static_cast<int>(index / kColumns));
        seen.a = 1.0F;
        EXPECT_TRUE(isNear(seen, colorOf(index))) << index;
    }

    for (const Device::Pipeline pipeline : pipelines) {
        device().destroy(pipeline);
    }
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

// A device that measures the GPU reports the time of the frames it finished, each under a number of its own.
TEST_P(GpuLifetimeTest, MeasuresTheFramesOfTheGpuWhereItCan) {
    if (!capabilities().gpuTiming) {
        EXPECT_FALSE(device().getGpuFrameTime().has_value());
        return;
    }

    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = makePlanePipeline(formats);
    const Device::Buffer buffer = device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-timed"});
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    std::vector<Device::GpuFrameTime> times;
    while (times.size() < 3 && std::chrono::steady_clock::now() < deadline) {
        drawFrame(target, pipeline, buffer, math::Color::white());
        test::EventLoop::yield();
        const std::optional<Device::GpuFrameTime> time = device().getGpuFrameTime();
        if (time && (times.empty() || time->frame != times.back().frame)) {
            times.push_back(*time);
        }
    }

    ASSERT_EQ(times.size(), 3U);
    EXPECT_TRUE(std::ranges::is_sorted(times, {}, &Device::GpuFrameTime::frame));
    EXPECT_TRUE(std::ranges::all_of(times, [](const Device::GpuFrameTime& time) { return time.seconds >= 0.0; }));
    device().destroy(buffer);
}

// A device that measures passes reports the time of each pass of a frame it finished by its label, in the order of the frame, while the engine asks for them, and any other device reports none.
TEST_P(GpuLifetimeTest, MeasuresEachPassOfTheGpuWhereItCan) {
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = makePlanePipeline(formats);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
    // clang-format off
    const auto drawPasses = [&] {
        for (const std::string_view label : {"haylen-test-first", "haylen-test-second"}) {
            device().beginPass({.colors = colors, .label = label});
            device().applyPipeline(pipeline);
            drawPlane(math::Color::white());
            device().endPass();
        }

        device().commit();
        test::EventLoop::yield();
    };
    // clang-format on

    device().setPassTiming(true);
    drawPasses();
    if (!capabilities().passTiming) {
        EXPECT_TRUE(device().getPassTimes().empty());
        return;
    }

    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (device().getPassTimes().empty() && std::chrono::steady_clock::now() < deadline) {
        drawPasses();
    }

    const std::span<const Device::PassTime> times = device().getPassTimes();
    ASSERT_EQ(times.size(), 2U);
    EXPECT_EQ(times[0].label, "haylen-test-first");
    EXPECT_EQ(times[1].label, "haylen-test-second");
    EXPECT_GE(times[0].seconds, 0.0);
    EXPECT_GE(times[1].seconds, 0.0);
    EXPECT_LT(times[0].seconds + times[1].seconds, 1.0);

    device().setPassTiming(false);
    EXPECT_TRUE(device().getPassTimes().empty());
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

// A program that nothing drew with yet, such as one of a scene that the person left while it loaded, goes while the driver still compiles it, and the frames after it draw without an error.
TEST_P(GpuLifetimeTest, DestroysProgramsThatTheDriverStillCompiles) {
    core::JobSystem ownJobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue ownPreparations(ownJobs, core::JobSystem::Pool::Task);
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
    for (int round = 0; round < 8; ++round) {
        device().destroy(shader.getResource()->getProgram(device(), ownPreparations, "plane").program.get());
        shader.getResource()->compiled.clear();
        EXPECT_TRUE(isNear(clearAndRead({0.0F, 0.0F, 1.0F, 1.0F}, kSize, kSize).at(4, 4), {0.0F, 0.0F, 1.0F, 1.0F}));
    }
}

// A pipeline needs its program no longer than its make, so it draws after the program was destroyed.
TEST_P(GpuLifetimeTest, DrawsWithAPipelineWhoseProgramWasDestroyed) {
    core::JobSystem ownJobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue ownPreparations(ownJobs, core::JobSystem::Pool::Task);
    const graphics::Shader shader = graphics::Shader::parse(core::EmbeddedFiles::getConformanceShader());
    const Device::Program plane = shader.getResource()->getProgram(device(), ownPreparations, "plane").program.get();
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = device().makePipeline({.program = plane, .colors = formats, .label = "haylen-test-outlived"});
    device().destroy(plane);
    shader.getResource()->compiled.clear();

    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
    device().beginPass({.colors = colors});
    device().applyPipeline(pipeline);
    drawPlane({0.0F, 1.0F, 0.0F, 1.0F});
    device().endPass();
    device().commit();
    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), {0.0F, 1.0F, 0.0F, 1.0F}));
    device().destroy(pipeline);
}

// A device that the engine releases is no lost device, so the end of it that WebGPU reports in a later turn of the event loop logs no error. The devices of the other APIs report no end of a device that the engine releases.
TEST_P(GpuLifetimeTest, ReleasesADeviceWithoutReportingItLost) {
    if (GetParam() != Api::WebGpu) {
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

// The devices of one page draw on the one context of its canvas, and the end of one of them leaves no context current, so a device asks for the loss of the context that it was made on and reports none. A device of OpenGL elsewhere draws only while its own context is current, which the end of another device takes away.
TEST_P(GpuLifetimeTest, ReportsNoLossOnceAnotherDeviceOfItsCanvasEnded) {
    if (GetParam() != Api::WebGl2) {
        GTEST_SKIP() << "Only the devices of WebGL2 share the one context of a canvas.";
    }

    {
        std::unique_ptr<test::OffscreenSurface> canvas;
        const std::unique_ptr<Device> ended = makeDevice(GetParam(), canvas);
    }

    device().commit();
    EXPECT_FALSE(device().isLost());
}

// A device whose GPU goes away finds its loss as it commits frames, logs it once, and from then on hands out handles that name nothing on it, each of its own, fails its reads and draws and destroys without throwing, so the platform can replace it. The devices of Vulkan and OpenGL lose theirs in suites of their own.
TEST_P(GpuLifetimeTest, StopsWithoutThrowingOnceItsGpuIsTakenAway) {
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = makePlanePipeline(formats);
    const Device::Buffer buffer = device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-lost"});
    drawFrame(target, pipeline, buffer, math::Color::white());
    if (!test::NativeCommands::make(device(), offscreen())->takeGpu()) {
        GTEST_SKIP() << "The graphics API lets no program take the GPU away from its device.";
    }

    EXPECT_NO_THROW(static_cast<void>(device().makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-at-loss"})));
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (!device().isLost() && std::chrono::steady_clock::now() < deadline) {
        drawFrame(target, pipeline, buffer, math::Color::white());
        test::EventLoop::yield();
    }

    ASSERT_TRUE(device().isLost());
    EXPECT_TRUE(getErrors().take("lost"));
    EXPECT_NO_THROW(drawFrame(target, pipeline, buffer, math::Color::white()));
    EXPECT_NE(device().makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-after-loss"}).id, target.id);
    EXPECT_NE(device().makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "haylen-test-after-loss"}).id, buffer.id);
    EXPECT_THROW(static_cast<void>(device().readImage(target, kSize, kSize, Device::PixelLayout::Rgba8)->poll()), std::runtime_error);
    EXPECT_NO_THROW(device().destroy(buffer));
}

// A pipeline of a queue draws once the device compiled it, whichever way its graphics API compiles in the background, and one that is destroyed with its program while it compiles leaves nothing behind.
TEST_P(GpuLifetimeTest, DrawsWithThePipelinesOfAQueueOnceTheyCompiled) {
    core::JobSystem compiles([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(compiles, core::JobSystem::Pool::Task);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline dropped = device().makePipeline({.program = program("textured"), .colors = formats, .compileQueue = &queue, .label = "haylen-test-dropped"});
    device().destroy(dropped);

    const Device::Pipeline plane = device().makePipeline({.program = program("plane"), .colors = formats, .compileQueue = &queue, .label = "haylen-test-queued"});
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (device().getPipelineState(plane) == Device::PipelineState::Compiling && std::chrono::steady_clock::now() < deadline) {
        device().beginPass({.colors = colors});
        device().endPass();
        device().commit();
        test::EventLoop::yield();
    }

    ASSERT_EQ(device().getPipelineState(plane), Device::PipelineState::Ready);
    const math::Color color{0.2F, 0.4F, 0.6F, 1.0F};
    device().beginPass({.colors = colors});
    device().applyPipeline(plane);
    drawPlane(color);
    device().endPass();
    device().commit();
    EXPECT_TRUE(isNear(read(target, kSize, kSize).at(4, 4), color));
    device().destroy(plane);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuLifetimeTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuLifetimeTest);

} // namespace haylen::gpu
