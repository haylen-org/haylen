#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Language.hpp"
#include "support/ContractRule.hpp"
#include "support/EventLoop.hpp"

namespace haylen::gpu {

class GpuComputeTest : public test::GpuFixture {
  protected:
    static constexpr int kGroupSize = 64;
    static constexpr int kSide = 4;

    void TearDown() override {
        if (!IsSkipped()) {
            for (const Device::Buffer buffer : buffers) {
                device().destroy(buffer);
            }

            for (const Device::Pipeline pipeline : pipelines) {
                device().destroy(pipeline);
            }

            for (const Device::Sampler sampler : samplers) {
                device().destroy(sampler);
            }
        }

        GpuFixture::TearDown();
    }

    [[nodiscard]] Device::Buffer makeBuffer(const Device::BufferDesc& desc) {
        buffers.push_back(device().makeBuffer(desc));
        return buffers.back();
    }

    [[nodiscard]] Device::Pipeline makeComputePipeline(std::string_view name) {
        pipelines.push_back(device().makeComputePipeline({.program = program(name), .label = "haylen-test-compute"}));
        return pipelines.back();
    }

    // Commits empty frames until the pipeline left its compilation in the background, and returns how it ended.
    [[nodiscard]] Device::PipelineState finish(Device::Pipeline pipeline) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (device().getPipelineState(pipeline) == Device::PipelineState::Compiling && std::chrono::steady_clock::now() < deadline) {
            device().commit();
            test::EventLoop::yield();
        }

        return device().getPipelineState(pipeline);
    }

    [[nodiscard]] std::vector<std::uint32_t> readWords(Device::Buffer buffer, std::size_t count) {
        const std::unique_ptr<Device::Readback> copy = device().readBuffer(buffer, 0, count * sizeof(std::uint32_t));
        const std::vector<std::uint8_t> bytes = finishCopy(*copy);
        std::vector<std::uint32_t> words(count);
        std::memcpy(words.data(), bytes.data(), words.size() * sizeof(std::uint32_t));
        return words;
    }

    std::vector<Device::Buffer> buffers;
    std::vector<Device::Pipeline> pipelines;
    std::vector<Device::Sampler> samplers;
};

// Each dispatch sees what the dispatches before it wrote, an indirect dispatch takes its workgroups from a buffer where the device reads its arguments, and a readback reads what they wrote, while a device without compute programs refuses the compute pass.
TEST_P(GpuComputeTest, WritesStorageBuffersThatDispatchesAndReadbacksRead) {
    if (!capabilities().compute) {
        EXPECT_EQ(test::ContractRule::of([&] { device().beginComputePass("haylen-test-refused"); }), ContractError::Rule::Dispatch);
        EXPECT_THROW(static_cast<void>(program("fill")), std::runtime_error);
        return;
    }

    std::array<std::int32_t, 64> params{3};
    const std::array<std::uint32_t, 3> groups{1, 1, 1};
    const Device::Buffer uniforms = makeBuffer({.data = std::as_bytes(std::span(params)), .usage = {.uniform = true}, .label = "haylen-test-fill-params"});
    const Device::BufferDesc arguments{.data = std::as_bytes(std::span(groups)), .usage = {.indirect = true}, .label = "haylen-test-fill-groups"};
    Device::Buffer indirect;
    if (capabilities().indirectBuffers) {
        indirect = makeBuffer(arguments);
    } else {
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().makeBuffer(arguments)); }), ContractError::Rule::Buffer);
    }

    const std::size_t count = 1 + (2 * kGroupSize);
    const std::vector<std::uint32_t> zeros(count);
    const Device::Buffer filled = makeBuffer({.size = count * sizeof(std::uint32_t), .usage = {.storage = true, .copySource = true, .copyDestination = true}, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-filled"});
    device().writeBuffer(filled, 0, std::as_bytes(std::span(zeros)));

    Device::ComputeBindings bindings;
    bindings.uniformBuffers[0] = {.buffer = uniforms};
    bindings.storageBuffers[0] = filled;
    device().beginComputePass("haylen-test-fill");
    device().applyComputePipeline(makeComputePipeline("fill"));
    device().applyComputeBindings(bindings);
    device().dispatch(2, 1, 1);
    if (indirect.isValid()) {
        device().dispatchIndirect(indirect, 0);
    } else {
        device().dispatch(groups[0], groups[1], groups[2]);
    }

    device().endComputePass();
    device().commit();

    const std::vector<std::uint32_t> words = readWords(filled, count);
    EXPECT_EQ(words[0], static_cast<std::uint32_t>(3 * kGroupSize));
    for (std::size_t index = 0; index + 1 < count; ++index) {
        EXPECT_EQ(words[index + 1], static_cast<std::uint32_t>(index * 3)) << "Value " << index;
    }
}

// Programs whose buffers bind alike and hold arrays of elements of other sizes each run with a layout of their own, since a layout names the fewest bytes that its buffer holds.
TEST_P(GpuComputeTest, RunsProgramsWhoseArraysHoldElementsOfOtherSizes) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    constexpr std::size_t kVectorWords = 16;
    const std::vector<std::uint32_t> zeros(kVectorWords);
    const Device::BufferUsage usage{.storage = true, .copySource = true, .copyDestination = true};
    const Device::Buffer counted = makeBuffer({.size = kVectorWords * sizeof(std::uint32_t), .usage = usage, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-words"});
    const Device::Buffer placed = makeBuffer({.size = kVectorWords * sizeof(std::uint32_t), .usage = usage, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-vectors"});
    device().writeBuffer(counted, 0, std::as_bytes(std::span(zeros)));
    device().writeBuffer(placed, 0, std::as_bytes(std::span(zeros)));

    device().beginComputePass("haylen-test-elements");
    for (const auto& [name, buffer] : {std::pair("words", counted), std::pair("vectors", placed)}) {
        Device::ComputeBindings bindings;
        bindings.storageBuffers[0] = buffer;
        device().applyComputePipeline(makeComputePipeline(name));
        device().applyComputeBindings(bindings);
        device().dispatch(1, 1, 1);
    }

    device().endComputePass();
    device().commit();

    const std::vector<std::uint32_t> words = readWords(counted, kVectorWords);
    const std::vector<std::uint32_t> vectors = readWords(placed, kVectorWords);
    for (std::uint32_t index = 0; index < kVectorWords; ++index) {
        EXPECT_EQ(words[index], index < 4 ? index + 1 : 0) << "Word " << index;
        EXPECT_EQ(vectors[index], index + 1) << "Component " << index;
    }
}

// A copy reads what the compute pass before it wrote, and the compute pass after it writes the same buffer only once the copy read it, so each step sees the one before it without a validation message.
TEST_P(GpuComputeTest, OrdersCopiesBetweenComputePassesThatWriteOneBuffer) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    const std::array<std::int32_t, 64> first{3};
    const std::array<std::int32_t, 64> second{5};
    const Device::Buffer firstFactor = makeBuffer({.data = std::as_bytes(std::span(first)), .usage = {.uniform = true}, .label = "haylen-test-first-factor"});
    const Device::Buffer secondFactor = makeBuffer({.data = std::as_bytes(std::span(second)), .usage = {.uniform = true}, .label = "haylen-test-second-factor"});
    const std::size_t count = 1 + (2 * kGroupSize);
    const std::vector<std::uint32_t> zeros(count);
    const std::size_t size = count * sizeof(std::uint32_t);
    const Device::BufferUsage usage{.storage = true, .copySource = true, .copyDestination = true};
    const Device::Buffer filled = makeBuffer({.size = size, .usage = usage, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-filled"});
    const Device::Buffer kept = makeBuffer({.size = size, .usage = usage, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-kept"});
    device().writeBuffer(filled, 0, std::as_bytes(std::span(zeros)));
    const Device::Pipeline pipeline = makeComputePipeline("fill");

    Device::ComputeBindings bindings;
    bindings.uniformBuffers[0] = {.buffer = firstFactor};
    bindings.storageBuffers[0] = filled;
    device().beginComputePass("haylen-test-first-fill");
    device().applyComputePipeline(pipeline);
    device().applyComputeBindings(bindings);
    device().dispatch(2, 1, 1);
    device().endComputePass();
    device().copyBuffer(filled, 0, kept, 0, size);

    bindings.uniformBuffers[0] = {.buffer = secondFactor};
    device().beginComputePass("haylen-test-second-fill");
    device().applyComputePipeline(pipeline);
    device().applyComputeBindings(bindings);
    device().dispatch(2, 1, 1);
    device().endComputePass();
    device().commit();

    const std::vector<std::uint32_t> copied = readWords(kept, count);
    const std::vector<std::uint32_t> refilled = readWords(filled, count);
    EXPECT_EQ(copied[0], static_cast<std::uint32_t>(2 * kGroupSize));
    EXPECT_EQ(refilled[0], static_cast<std::uint32_t>(4 * kGroupSize));
    for (std::size_t index = 0; index + 1 < count; ++index) {
        EXPECT_EQ(copied[index + 1], static_cast<std::uint32_t>(index * 3)) << "Value " << index;
        EXPECT_EQ(refilled[index + 1], static_cast<std::uint32_t>(index * 5)) << "Value " << index;
    }
}

// A storage image that a dispatch writes reaches the passes after it as a texture that a draw samples.
TEST_P(GpuComputeTest, WritesStorageImagesThatDrawsSample) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    const Device::Image painted = makeImage({.width = kSide, .height = kSide, .format = Device::PixelFormat::Rgba8, .kind = Device::ImageKind::Storage, .label = "haylen-test-painted"});
    Device::ComputeBindings bindings;
    bindings.storageImages[0] = {.image = painted};
    device().beginComputePass("haylen-test-paint");
    device().applyComputePipeline(makeComputePipeline("paint"));
    device().applyComputeBindings(bindings);
    device().dispatch(1, 1, 1);
    device().endComputePass();

    samplers.push_back(device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest}));
    const Device::Image target = makeTarget(kSide, kSide);
    const std::array<Device::ColorTarget, 1> formats{};
    pipelines.push_back(device().makePipeline({.program = program("textured"), .colors = formats, .label = "haylen-test-painted-draw"}));
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
    const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
    device().beginPass({.colors = colors});
    device().applyPipeline(pipelines.back());
    Device::Bindings sampled;
    sampled.textures[0] = painted;
    sampled.samplers[0] = samplers.back();
    device().applyBindings(sampled);
    device().applyUniforms(0, std::as_bytes(std::span(lookup)));
    device().draw(0, 3, 1);
    device().endPass();
    device().commit();

    const Pixels pixels = read(target, kSide, kSide);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            const math::Color expected{static_cast<float>(x) / 3.0F, static_cast<float>(y) / 3.0F, 0.0F, 1.0F};
            EXPECT_TRUE(isNear(pixels.at(x, y), expected)) << "Pixel " << x << ", " << y;
        }
    }
}

// A dispatch runs after a pass that sets its viewport and draws nothing, as one does while its pipelines still compile, in a frame that bound no graphics pipeline yet.
TEST_P(GpuComputeTest, RunsAfterAPassThatDrawsNothing) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    std::array<std::int32_t, 64> params{3};
    const Device::Buffer uniforms = makeBuffer({.data = std::as_bytes(std::span(params)), .usage = {.uniform = true}, .label = "haylen-test-after-params"});
    const Device::Buffer filled = makeBuffer({.size = (1 + kGroupSize) * sizeof(std::uint32_t), .usage = {.storage = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-after"});
    const Device::Pipeline fill = makeComputePipeline("fill");
    const std::array<Device::ColorAttachment, 1> colors{{{.image = makeTarget(kSide, kSide), .clear = math::Color::black()}}};
    device().commit();

    device().beginPass({.colors = colors, .label = "haylen-test-empty"});
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)});
    device().applyScissor({0.0F, 0.0F, static_cast<float>(kSide), static_cast<float>(kSide)});
    device().endPass();

    Device::ComputeBindings bindings;
    bindings.uniformBuffers[0] = {.buffer = uniforms};
    bindings.storageBuffers[0] = filled;
    device().beginComputePass("haylen-test-after");
    device().applyComputePipeline(fill);
    device().applyComputeBindings(bindings);
    device().dispatch(1, 1, 1);
    device().endComputePass();
    device().commit();

    const std::vector<std::uint32_t> words = readWords(filled, 1 + kGroupSize);
    EXPECT_EQ(words.back(), static_cast<std::uint32_t>((kGroupSize - 1) * 3));
}

// The variants of a compute program that differ only in a constant share one code, which the device specializes with the constant of each variant.
TEST_P(GpuComputeTest, SpecializesTheConstantsOfEachVariant) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    for (const auto& [name, mark] : std::array<std::pair<std::string_view, std::uint32_t>, 2>{{{"marked", 2}, {"marked_red", 1}}}) {
        const Device::Buffer marked = makeBuffer({.size = sizeof(std::uint32_t), .usage = {.storage = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-marked"});
        Device::ComputeBindings bindings;
        bindings.storageBuffers[0] = marked;
        device().beginComputePass("haylen-test-marked");
        device().applyComputePipeline(makeComputePipeline(name));
        device().applyComputeBindings(bindings);
        device().dispatch(1, 1, 1);
        device().endComputePass();
        device().commit();

        EXPECT_EQ(readWords(marked, 1).front(), mark) << "The variant \"" << name << "\" wrote another mark.";
    }
}

// A compute pipeline of a queue returns at once and compiles while frames go on, and once it is ready its dispatches write the numbers that a pipeline made at once writes.
TEST_P(GpuComputeTest, RunsThePipelinesOfAQueueOnceTheyCompiled) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    core::JobSystem compiles([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(compiles, core::JobSystem::Pool::Task);
    const Device::Pipeline pipeline = device().makeComputePipeline({.program = program("fill"), .compileQueue = &queue, .label = "haylen-test-queued-compute"});
    pipelines.push_back(pipeline);
    ASSERT_EQ(finish(pipeline), Device::PipelineState::Ready);

    const std::array<std::int32_t, 64> params{3};
    const Device::Buffer uniforms = makeBuffer({.data = std::as_bytes(std::span(params)), .usage = {.uniform = true}, .label = "haylen-test-queued-params"});
    const std::vector<std::uint32_t> zeros(1 + kGroupSize);
    const Device::Buffer filled = makeBuffer({.size = zeros.size() * sizeof(std::uint32_t), .usage = {.storage = true, .copySource = true, .copyDestination = true}, .update = Device::BufferUpdate::Dynamic, .label = "haylen-test-queued-filled"});
    device().writeBuffer(filled, 0, std::as_bytes(std::span(zeros)));
    Device::ComputeBindings bindings;
    bindings.uniformBuffers[0] = {.buffer = uniforms};
    bindings.storageBuffers[0] = filled;
    device().beginComputePass("haylen-test-queued-fill");
    device().applyComputePipeline(pipeline);
    device().applyComputeBindings(bindings);
    device().dispatch(1, 1, 1);
    device().endComputePass();
    device().commit();

    const std::vector<std::uint32_t> words = readWords(filled, zeros.size());
    EXPECT_EQ(words[0], static_cast<std::uint32_t>(kGroupSize));
    EXPECT_EQ(words[kGroupSize], static_cast<std::uint32_t>((kGroupSize - 1) * 3));
}

// A program that the compiler of the device refuses keeps nobody waiting: its preparation ends, and then the program does not make or its pipeline fails.
TEST_P(GpuComputeTest, EndsTheCompileOfAProgramThatDoesNotCompile) {
    if (!capabilities().compute) {
        GTEST_SKIP() << "The device runs no compute programs, as the test of storage buffers checks.";
    }

    if (device().getLanguage() == Language::Spirv) {
        GTEST_SKIP() << "The programs of Vulkan reach the driver compiled, and Vulkan lets no program hand it code that is not valid.";
    }

    core::JobSystem compiles([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(compiles, core::JobSystem::Pool::Task);

    // A device whose programs are DXIL takes them as bytes, and every other one here as text.
    constexpr std::string_view kText = "This text is no program.";
    Device::StageCode stage{.entry = "main", .profile = "cs_5_0"};
    if (device().getLanguage() == Language::Dxil) {
        stage.bytecode = std::as_bytes(std::span(kText));
    } else {
        stage.source = kText;
    }

    const Device::ProgramDesc broken{.compute = stage, .label = "haylen-test-broken"};
    const Device::Preparation preparation = device().prepareProgram(broken, getPreparations());
    const auto deadline = std::chrono::steady_clock::now() + kReadTimeout;
    while (!preparation.isDone() && std::chrono::steady_clock::now() < deadline) {
        device().commit();
        test::EventLoop::yield();
    }

    ASSERT_TRUE(preparation.isDone());
    Device::Program refused;
    Device::PipelineState state = Device::PipelineState::Failed;
    try {
        refused = device().makeProgram(broken);
        pipelines.push_back(device().makeComputePipeline({.program = refused, .compileQueue = &queue, .label = "haylen-test-broken"}));
        state = finish(pipelines.back());
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string_view(error.what()), "");
    }

    EXPECT_EQ(state, Device::PipelineState::Failed);
    if (refused.isValid()) {
        device().destroy(refused);
    }

    // The device logs why the pipeline failed, in as many messages as its graphics API gives.
    while (getErrors().take("")) {}
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuComputeTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuComputeTest);

} // namespace haylen::gpu
