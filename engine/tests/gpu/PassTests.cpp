#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "support/ContractRule.hpp"
#include "support/EventLoop.hpp"

namespace haylen::gpu {

class GpuPassTest : public test::GpuFixture {
  protected:
    static constexpr int kSize = 8;

    // Opens a pass into the target that keeps what it holds, with the viewport over the whole target.
    void beginKeptPass(Device::Image target) {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .load = Device::Load::Keep}}};
        device().beginPass({.colors = colors, .label = "haylen-test-kept"});
        device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    }
};

// A cleared render target reads back in the color of the clear, every pixel of it.
TEST_P(GpuPassTest, ClearsRenderTargetsToTheirColor) {
    const math::Color color{0.2F, 0.4F, 0.6F, 0.8F};
    const Pixels pixels = clearAndRead(color, 4, 2);
    for (int y = 0; y < 2; ++y) {
        for (int x = 0; x < 4; ++x) {
            EXPECT_TRUE(isNear(pixels.at(x, y), color)) << x << ", " << y;
        }
    }
}

// Where the image of a pass holds the rate of two by two pixels, a pipeline of coarse shading shades each block of them once, while it shades every pixel where the image says so, and a pipeline without coarse shading every pixel of the pass.
TEST_P(GpuPassTest, ShadesTheTilesOfAPassAtTheRatesOfItsImage) {
    const int tile = capabilities().shadingRateTile;
    if (tile == 0) {
        GTEST_SKIP() << "This device has no variable rate shading by an image.";
    }

    // Neighbors of the texture never share a color, so a block of one color was shaded once.
    const int width = tile * 2;
    std::vector<std::byte> texels;
    for (int texel = 0; texel < width * tile; ++texel) {
        const std::array<int, 4> channels{(texel % width) % 16 * 16, (texel / width) % 16 * 16, 0, 255};
        for (const int channel : channels) {
            texels.push_back(static_cast<std::byte>(channel));
        }
    }

    const std::array<std::span<const std::byte>, 1> levels{texels};
    const Device::Image texture = makeImage({.width = width, .height = tile, .levels = levels, .label = "haylen-test-texels"});
    std::vector<std::byte> bytes(Device::kBlockRowAlignment);
    bytes[1] = std::byte{5};
    const Device::Buffer buffer = device().makeBuffer({.data = bytes, .usage = {.storage = true, .copySource = true}, .label = "haylen-test-rates"});
    const Device::Image rates = makeImage({.width = 2, .height = 1, .format = Device::PixelFormat::R8, .kind = Device::ImageKind::ShadingRate, .label = "haylen-test-rates"});
    device().copyBlocks(buffer, 0, rates, 0, 0);

    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .label = "haylen-test-nearest"});
    for (const bool coarse : {true, false}) {
        const Device::Image target = makeTarget(width, tile);
        const std::array<Device::ColorTarget, 1> formats{};
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
        const Device::Pipeline pipeline = device().makePipeline({.program = program("textured"), .colors = formats, .coarseShading = coarse, .label = "haylen-test-rates"});
        Device::Bindings bindings;
        bindings.textures[0] = texture;
        bindings.samplers[0] = sampler;
        const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
        device().beginPass({.colors = colors, .shadingRates = rates});
        device().applyPipeline(pipeline);
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        const Pixels pixels = read(target, width, tile);
        EXPECT_FALSE(isNear(pixels.at(0, 0), pixels.at(1, 0)));
        EXPECT_FALSE(isNear(pixels.at(0, 0), pixels.at(0, 1)));
        for (int y = 0; y < tile; y += 2) {
            for (int x = tile; x < width; x += 2) {
                EXPECT_EQ(static_cast<bool>(isNear(pixels.at(x, y), pixels.at(x + 1, y), 0)), coarse) << x << ", " << y;
                EXPECT_EQ(static_cast<bool>(isNear(pixels.at(x, y), pixels.at(x, y + 1), 0)), coarse) << x << ", " << y;
            }
        }

        device().destroy(pipeline);
    }

    device().destroy(sampler);
    device().destroy(buffer);
}

// The viewport and the scissor count from the top-left corner of the target, and the rows read back with the top row first on every API.
TEST_P(GpuPassTest, PlacesViewportsAndScissorsFromTheTopLeftCorner) {
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};

    device().beginPass({.colors = colors});
    device().applyPipeline(plane);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize) / 2.0F});
    drawPlane({1.0F, 0.0F, 0.0F, 1.0F});
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    device().applyScissor({6.0F, 6.0F, 2.0F, 2.0F});
    drawPlane({0.0F, 1.0F, 0.0F, 1.0F});
    device().endPass();
    device().commit();

    const Pixels pixels = read(target, kSize, kSize);
    EXPECT_TRUE(isNear(pixels.at(0, 0), {1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(7, 3), {1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(0, 4), math::Color::black()));
    EXPECT_TRUE(isNear(pixels.at(5, 5), math::Color::black()));
    EXPECT_TRUE(isNear(pixels.at(6, 6), {0.0F, 1.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(7, 7), {0.0F, 1.0F, 0.0F, 1.0F}));
}

// A pass that keeps what the target holds draws over the pass before it, in the same frame and in the next one.
TEST_P(GpuPassTest, KeepsWhatTheTargetHeldWhenItLoadsIt) {
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    const std::array<Device::ColorAttachment, 1> cleared{{{.image = target, .clear = {0.0F, 0.0F, 1.0F, 1.0F}}}};
    device().beginPass({.colors = cleared});
    device().endPass();

    beginKeptPass(target);
    device().applyPipeline(plane);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize) / 2.0F, static_cast<float>(kSize)});
    drawPlane({1.0F, 1.0F, 0.0F, 1.0F});
    device().endPass();
    device().commit();

    beginKeptPass(target);
    device().applyPipeline(plane);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), 2.0F});
    drawPlane({1.0F, 0.0F, 1.0F, 1.0F});
    device().endPass();
    device().commit();

    const Pixels pixels = read(target, kSize, kSize);
    EXPECT_TRUE(isNear(pixels.at(1, 1), {1.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(1, 5), {1.0F, 1.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(6, 5), {0.0F, 0.0F, 1.0F, 1.0F}));
}

// Two targets take turns between the target of a pass and the texture of the next one, eight times within one frame, so each pass reads what the pass before it finished drawing and every column that a pass added stays.
TEST_P(GpuPassTest, OrdersThePassesOfAFrameThatDrawAndSampleTwoTargetsInTurns) {
    const std::array<Device::Image, 2> targets{makeTarget(kSize, kSize), makeTarget(kSize, kSize)};
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    const Device::Pipeline copy = device().makePipeline({.program = program("textured"), .colors = formats, .label = "haylen-test-turns"});
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    const std::array<Device::ColorAttachment, 1> first{{{.image = targets[1], .clear = math::Color::black()}}};
    device().beginPass({.colors = first, .label = "haylen-test-first-turn"});
    device().endPass();

    const auto side = static_cast<float>(kSize);
    const std::array<float, 4> lookup{0.0F, 0.0F, 0.0F, 1.0F};
    for (int turn = 0; turn < kSize; ++turn) {
        const auto drawn = static_cast<std::size_t>(turn % 2);
        const std::array<Device::ColorAttachment, 1> colors{{{.image = targets[drawn], .clear = math::Color::white()}}};
        device().beginPass({.colors = colors, .label = "haylen-test-turn"});
        device().applyPipeline(copy);
        Device::Bindings bindings;
        bindings.textures[0] = targets[1 - drawn];
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().applyPipeline(plane);
        device().applyViewport({static_cast<float>(turn), 0.0F, 1.0F, side});
        drawPlane({static_cast<float>(turn + 1) / side, 0.0F, 1.0F, 1.0F});
        device().endPass();
    }

    device().commit();
    const Pixels pixels = read(targets[(kSize - 1) % 2], kSize, kSize);
    for (int x = 0; x < kSize; ++x) {
        EXPECT_TRUE(isNear(pixels.at(x, 0), {static_cast<float>(x + 1) / side, 0.0F, 1.0F, 1.0F})) << x;
        EXPECT_TRUE(isNear(pixels.at(x, kSize - 1), {static_cast<float>(x + 1) / side, 0.0F, 1.0F, 1.0F})) << x;
    }

    device().destroy(copy);
    device().destroy(sampler);
}

// One draw writes a color of its own into each of four targets.
TEST_P(GpuPassTest, DrawsIntoFourTargetsAtOnce) {
    std::array<Device::Image, Device::kMaxColorTargets> targets{};
    std::array<Device::ColorAttachment, Device::kMaxColorTargets> colors{};
    for (std::size_t index = 0; index < targets.size(); ++index) {
        targets[index] = makeTarget(kSize, kSize);
        colors[index] = {.image = targets[index], .clear = math::Color::transparent()};
    }

    const std::array<Device::ColorTarget, Device::kMaxColorTargets> formats{};
    const Device::Pipeline pipeline = device().makePipeline({.program = program("targets"), .colors = formats, .label = "haylen-test-targets"});

    device().beginPass({.colors = colors});
    device().applyPipeline(pipeline);
    device().applyBindings({});
    device().draw(0, 3, 1);
    device().endPass();
    device().commit();

    const std::array<math::Color, 4> expected{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}, math::Color::white()}};
    for (std::size_t index = 0; index < targets.size(); ++index) {
        EXPECT_TRUE(isNear(read(targets[index], kSize, kSize).at(3, 3), expected[index])) << index;
    }

    device().destroy(pipeline);
}

// A multisampled target resolves into a target of one sample, where the edge of a triangle covers part of the samples of its pixels.
TEST_P(GpuPassTest, ResolvesMultisampledTargets) {
    if ((capabilities().getFormat(Device::PixelFormat::Rgba8).sampleCounts & 4U) == 0) {
        GTEST_SKIP() << "The device resolves no render target of four samples.";
    }

    const Device::Image samples = makeTarget(kSize, kSize, Device::PixelFormat::Rgba8, 4);
    const Device::Image resolved = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = device().makePipeline({.program = program("color"), .buffers = std::array<Device::VertexBufferLayout, 1>{{{.stride = 28}}}, .attributes = std::array<Device::VertexAttribute, 2>{{{.location = attribute("color", "position"), .format = Device::VertexFormat::Float3}, {.location = attribute("color", "color0"), .offset = 12, .format = Device::VertexFormat::Float4}}}, .colors = formats, .sampleCount = 4, .label = "haylen-test-multisampled"});

    // The triangle covers the half of the target below its diagonal.
    const std::array<float, 21> vertices{-1.0F, -1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, -1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F, -1.0F, 1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F};
    const Device::Buffer buffer = device().makeBuffer({.data = std::as_bytes(std::span(vertices)), .usage = {.vertex = true}, .label = "haylen-test-triangle"});
    const std::array<float, 8> uniforms{0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F};
    const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .store = Device::Store::Discard, .clear = math::Color::black(), .resolve = resolved}}};

    device().beginPass({.colors = colors});
    device().applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = buffer;
    device().applyBindings(bindings);
    device().applyUniforms(0, std::as_bytes(std::span(uniforms)));
    device().draw(0, 3, 1);
    device().endPass();
    device().commit();

    const Pixels pixels = read(resolved, kSize, kSize);
    EXPECT_TRUE(isNear(pixels.at(1, 6), math::Color::white()));
    EXPECT_TRUE(isNear(pixels.at(6, 1), math::Color::black()));
    int partial = 0;
    for (int index = 0; index < kSize; ++index) {
        const float gray = pixels.at(index, index).r;
        partial += gray > 0.1F && gray < 0.9F ? 1 : 0;
    }

    EXPECT_GT(partial, 0) << "No pixel on the edge of the triangle mixes its samples.";
    device().destroy(buffer);
    device().destroy(pipeline);
}

// A pass that keeps its first target and clears a later target of four samples clears every sample of that target, so the resolve of that target reads the whole clear color while the first one keeps what it held.
TEST_P(GpuPassTest, ClearsEverySampleOfALaterTargetOfFourSamples) {
    if ((capabilities().getFormat(Device::PixelFormat::Rgba8).sampleCounts & 4U) == 0) {
        GTEST_SKIP() << "The device resolves no render target of four samples.";
    }

    std::array<Device::Image, 2> samples{};
    std::array<Device::Image, 2> resolved{};
    for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] = makeTarget(kSize, kSize, Device::PixelFormat::Rgba8, 4);
        resolved[index] = makeTarget(kSize, kSize);
    }

    const math::Color red{1.0F, 0.0F, 0.0F, 1.0F};
    const math::Color blue{0.0F, 0.0F, 1.0F, 1.0F};
    const std::array<Device::ColorAttachment, 2> cleared{{{.image = samples[0], .clear = red}, {.image = samples[1], .clear = red}}};
    device().beginPass({.colors = cleared, .label = "haylen-test-cleared"});
    device().endPass();

    const std::array<Device::ColorAttachment, 2> later{{{.image = samples[0], .load = Device::Load::Keep, .resolve = resolved[0]}, {.image = samples[1], .clear = blue, .resolve = resolved[1]}}};
    device().beginPass({.colors = later, .label = "haylen-test-later"});
    device().endPass();
    device().commit();

    EXPECT_TRUE(isNear(read(resolved[0], kSize, kSize).at(3, 3), red));
    EXPECT_TRUE(isNear(read(resolved[1], kSize, kSize).at(3, 3), blue));
}

// Every graphics API of the engine but WebGL2 and OpenGL ES before 3.1 reads the samples of a multisampled image one by one, so its device reports it for the target of four samples of the bytes of each color that every device draws, Direct3D 12 among them.
TEST_P(GpuPassTest, ReportsTheReadsOfSamplesOnEveryGraphicsApiThatHasThem) {
    const Api api = GetParam();
    if (api == Api::WebGl2 || api == Api::OpenGlEs) {
        GTEST_SKIP() << "WebGL2 lacks multisampled textures, and OpenGL ES has them only from 3.1 on, which not every device of it reaches.";
    }

    EXPECT_TRUE(capabilities().multisampledTextures);
    EXPECT_NE(capabilities().getFormat(Device::PixelFormat::Rgba8).sampledCounts & 4U, 0U);
}

// A program reads each sample of a multisampled target apart, so the samples of a pixel on the edge of a triangle are each the triangle or the clear, and their mean is what the resolve of the target gives that pixel.
TEST_P(GpuPassTest, ReadsTheSamplesOfMultisampledTargetsOneByOne) {
    if (!capabilities().multisampledTextures || (capabilities().getFormat(Device::PixelFormat::Rgba8).sampledCounts & 4U) == 0) {
        GTEST_SKIP() << "The device reads no samples of a render target of four samples.";
    }

    const Device::Image samples = makeTarget(kSize, kSize, Device::PixelFormat::Rgba8, 4);
    const Device::Image resolved = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline drawing = device().makePipeline({.program = program("color"), .buffers = std::array<Device::VertexBufferLayout, 1>{{{.stride = 28}}}, .attributes = std::array<Device::VertexAttribute, 2>{{{.location = attribute("color", "position"), .format = Device::VertexFormat::Float3}, {.location = attribute("color", "color0"), .offset = 12, .format = Device::VertexFormat::Float4}}}, .colors = formats, .sampleCount = 4, .label = "haylen-test-multisampled"});
    const std::array<float, 21> vertices{-1.0F, -1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, -1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F, -1.0F, 1.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F};
    const Device::Buffer buffer = device().makeBuffer({.data = std::as_bytes(std::span(vertices)), .usage = {.vertex = true}, .label = "haylen-test-triangle"});
    const std::array<float, 8> uniforms{0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F};
    const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .clear = math::Color::black(), .resolve = resolved}}};

    device().beginPass({.colors = colors});
    device().applyPipeline(drawing);
    Device::Bindings vertexBindings;
    vertexBindings.vertexBuffers[0] = buffer;
    device().applyBindings(vertexBindings);
    device().applyUniforms(0, std::as_bytes(std::span(uniforms)));
    device().draw(0, 3, 1);
    device().endPass();

    // Each sample lands in a target of its own, through a pass that reads it at every pixel.
    const Device::Pipeline reading = device().makePipeline({.program = program("samples"), .colors = formats, .label = "haylen-test-samples"});
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    std::array<Device::Image, 4> perSample{};
    for (std::size_t index = 0; index < perSample.size(); ++index) {
        perSample[index] = makeTarget(kSize, kSize);
        const std::array<Device::ColorAttachment, 1> target{{{.image = perSample[index]}}};
        const std::array<float, 4> lookup{static_cast<float>(index), 0.0F, 0.0F, 0.0F};
        device().beginPass({.colors = target});
        device().applyPipeline(reading);
        Device::Bindings bindings;
        bindings.textures[0] = samples;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
    }

    device().commit();

    const Pixels average = read(resolved, kSize, kSize);
    std::array<Pixels, 4> fetched{};
    for (std::size_t index = 0; index < fetched.size(); ++index) {
        fetched[index] = read(perSample[index], kSize, kSize);
    }

    int mixed = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            float sum = 0.0F;
            int covered = 0;
            for (const Pixels& sample : fetched) {
                const float gray = sample.at(x, y).r;
                EXPECT_TRUE(gray < 0.01F || gray > 0.99F) << "The sample at " << x << ", " << y << " is " << gray << ", not the triangle or the clear.";
                sum += gray;
                covered += gray > 0.5F ? 1 : 0;
            }

            EXPECT_NEAR(average.at(x, y).r, sum / 4.0F, 2.0F / 255.0F) << "The pixel at " << x << ", " << y;
            mixed += covered > 0 && covered < 4 ? 1 : 0;
        }
    }

    EXPECT_GT(mixed, 0) << "No pixel on the edge of the triangle mixes its samples.";
    device().destroy(sampler);
    device().destroy(reading);
    device().destroy(buffer);
    device().destroy(drawing);
}

// A device that reads the samples of multisampled images makes a program with a multisampled texture slot, and one that reads none, such as WebGL2 and OpenGL ES 3.0, refuses it before it compiles a stage.
TEST_P(GpuPassTest, TakesMultisampledTextureSlotsOnlyWhereTheDeviceReadsSamples) {
    if (capabilities().multisampledTextures) {
        EXPECT_NO_THROW(static_cast<void>(program("samples")));
        return;
    }

    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0, .sampleType = Device::SampleType::UnfilterableFloat, .multisampled = true}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0, .type = Device::SamplerType::NonFiltering}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().makeProgram({.textures = textures, .samplers = samplers, .label = "haylen-test-samples"})); }), gpu::ContractError::Rule::Program);
}

// Multisampled color and depth that live only inside their pass test depth there and resolve their color, whether the device keeps them in the memory of its tiles or in images of their own.
TEST_P(GpuPassTest, DrawsIntoTransientAttachmentsWithinTheirPass) {
    const Device::PixelFormat depthFormat = capabilities().getFormat(Device::PixelFormat::Depth24Stencil8).render ? Device::PixelFormat::Depth24Stencil8 : Device::PixelFormat::Depth32FloatStencil8;
    if ((capabilities().getFormat(Device::PixelFormat::Rgba8).sampleCounts & 4U) == 0 || (capabilities().getFormat(depthFormat).sampleCounts & 4U) == 0) {
        GTEST_SKIP() << "The device draws into no color and depth of four samples.";
    }

    const Device::Image samples = makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-test-transient-color"});
    const Device::Image depth = makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .format = depthFormat, .kind = Device::ImageKind::DepthStencil, .transient = true, .label = "haylen-test-transient-depth"});
    const Device::Image resolved = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = makePlanePipeline(formats, {.format = depthFormat, .depthCompare = Device::CompareFunction::Less, .depthWrite = true}, 4);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .load = Device::Load::Clear, .store = Device::Store::Discard, .clear = math::Color::black(), .resolve = resolved}}};

    // The near plane covers the left half, so the far plane drawn after it shows only on the right half.
    device().beginPass({.colors = colors, .depthStencil = Device::DepthStencilAttachment{.image = depth, .depthLoad = Device::Load::Clear, .depthStore = Device::Store::Discard, .clearDepth = 1.0F, .stencilLoad = Device::Load::DontCare}});
    device().applyPipeline(pipeline);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize) / 2.0F, static_cast<float>(kSize)});
    drawPlane({0.0F, 0.0F, 1.0F, 1.0F}, 0.25F);
    device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
    drawPlane({1.0F, 0.0F, 0.0F, 1.0F}, 0.5F);
    device().endPass();
    device().commit();

    const Pixels pixels = read(resolved, kSize, kSize);
    EXPECT_TRUE(isNear(pixels.at(1, 4), {0.0F, 0.0F, 1.0F, 1.0F}));
    EXPECT_TRUE(isNear(pixels.at(6, 4), {1.0F, 0.0F, 0.0F, 1.0F}));
}

// A multisampled depth resolves into a depth image of one sample by each mode the device has: the pixels that every sample of a triangle covers take its depth, the pixels it misses keep the clear, and on its edge the smallest of the samples is the triangle and the largest is the clear.
TEST_P(GpuPassTest, ResolvesDepthByEachModeOfTheDevice) {
    if (capabilities().depthResolves == 0) {
        GTEST_SKIP() << "The graphics API of the device resolves no depth.";
    }

    const Device::PixelFormat format = capabilities().getFormat(Device::PixelFormat::Depth32Float).render ? Device::PixelFormat::Depth32Float : Device::PixelFormat::Depth16;
    if ((capabilities().getFormat(format).sampleCounts & 4U) == 0 || (capabilities().getFormat(Device::PixelFormat::Rgba8).sampleCounts & 4U) == 0) {
        GTEST_SKIP() << "The device draws into no color and depth of four samples.";
    }

    const Device::Image samples = makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .transient = true, .label = "haylen-test-depth-resolve-color"});
    const Device::Image depthSamples = makeImage({.width = kSize, .height = kSize, .sampleCount = 4, .format = format, .kind = Device::ImageKind::DepthStencil, .transient = true, .label = "haylen-test-depth-resolve-samples"});
    const Device::Image resolvedColor = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline drawing = device().makePipeline({.program = program("color"), .buffers = std::array<Device::VertexBufferLayout, 1>{{{.stride = 28}}}, .attributes = std::array<Device::VertexAttribute, 2>{{{.location = attribute("color", "position"), .format = Device::VertexFormat::Float3}, {.location = attribute("color", "color0"), .offset = 12, .format = Device::VertexFormat::Float4}}}, .colors = formats, .depthStencil = {.format = format, .depthCompare = Device::CompareFunction::Always, .depthWrite = true}, .sampleCount = 4, .label = "haylen-test-depth-resolve"});

    // The triangle covers the half of the target below its diagonal at the depth 0.25, which the API stores as 0.25 or 0.625, both nearer than the reference of the lookup.
    const std::array<float, 21> vertices{-1.0F, -1.0F, 0.25F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, -1.0F, 0.25F, 1.0F, 1.0F, 1.0F, 1.0F, -1.0F, 1.0F, 0.25F, 1.0F, 1.0F, 1.0F, 1.0F};
    const Device::Buffer triangle = device().makeBuffer({.data = std::as_bytes(std::span(vertices)), .usage = {.vertex = true}, .label = "haylen-test-triangle"});
    const std::array<float, 8> uniforms{0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 1.0F, 1.0F, 1.0F};
    const Device::Image target = makeTarget(kSize, kSize);
    const Device::Pipeline sampling = device().makePipeline({.program = program("shadow"), .colors = formats, .label = "haylen-test-shadow"});
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest, .compare = Device::CompareFunction::LessEqual});
    const std::array<float, 4> lookup{0.0F, 0.0F, 0.8F, 1.0F};

    std::array<int, core::EnumNames<Device::DepthResolve>::kNames.size()> nearEdges{};
    for (const auto& [name, mode] : core::EnumNames<Device::DepthResolve>::kNames) {
        if (!capabilities().hasDepthResolve(mode)) {
            continue;
        }

        const Device::Image resolved = makeImage({.width = kSize, .height = kSize, .format = format, .kind = Device::ImageKind::DepthStencil, .label = "haylen-test-resolved-depth"});
        const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .store = Device::Store::Discard, .clear = math::Color::black(), .resolve = resolvedColor}}};
        device().beginPass({.colors = colors, .depthStencil = Device::DepthStencilAttachment{.image = depthSamples, .clearDepth = 1.0F, .resolve = resolved, .resolveMode = mode}});
        device().applyPipeline(drawing);
        Device::Bindings drawn;
        drawn.vertexBuffers[0] = triangle;
        device().applyBindings(drawn);
        device().applyUniforms(0, std::as_bytes(std::span(uniforms)));
        device().draw(0, 3, 1);
        device().endPass();

        // A pixel lies behind the reference, and draws white, only where the resolve kept the depth of the clear.
        const std::array<Device::ColorAttachment, 1> lookups{{{.image = target}}};
        device().beginPass({.colors = lookups});
        device().applyPipeline(sampling);
        Device::Bindings bindings;
        bindings.textures[0] = resolved;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        const Pixels pixels = read(target, kSize, kSize);
        EXPECT_TRUE(isNear(pixels.at(1, 6), math::Color::black())) << name;
        EXPECT_TRUE(isNear(pixels.at(6, 1), math::Color::white())) << name;
        for (int index = 0; index < kSize; ++index) {
            nearEdges[static_cast<std::size_t>(mode)] += pixels.at(index, index).r < 0.5F ? 1 : 0;
        }
    }

    if (capabilities().hasDepthResolve(Device::DepthResolve::Min) && capabilities().hasDepthResolve(Device::DepthResolve::Max)) {
        EXPECT_GT(nearEdges[static_cast<std::size_t>(Device::DepthResolve::Min)], nearEdges[static_cast<std::size_t>(Device::DepthResolve::Max)]) << "No pixel on the edge of the triangle resolves its samples apart.";
    }

    device().destroy(sampler);
    device().destroy(sampling);
    device().destroy(triangle);
    device().destroy(drawing);
}

// A pipeline with alpha to coverage writes a draw into as many samples of each pixel as its alpha covers, so a plane of half alpha resolves to about half its color over black, while the same plane without it covers every sample.
TEST_P(GpuPassTest, CoversTheSamplesThatTheAlphaOfADrawCovers) {
    if ((capabilities().getFormat(Device::PixelFormat::Rgba8).sampleCounts & 4U) == 0) {
        GTEST_SKIP() << "The device draws into no render target of four samples.";
    }

    const Device::Image samples = makeTarget(kSize, kSize, Device::PixelFormat::Rgba8, 4);
    const Device::Image resolved = makeTarget(kSize, kSize);
    const std::array<Device::ColorTarget, 1> formats{};
    for (const bool coverage : {true, false}) {
        const Device::Pipeline pipeline = device().makePipeline({.program = program("plane"), .colors = formats, .sampleCount = 4, .alphaToCoverage = coverage, .label = "haylen-test-coverage"});
        const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .store = Device::Store::Discard, .clear = math::Color::black(), .resolve = resolved}}};
        device().beginPass({.colors = colors});
        device().applyPipeline(pipeline);
        device().applyViewport({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)});
        drawPlane({1.0F, 1.0F, 1.0F, 0.5F});
        device().endPass();
        device().commit();

        const Pixels pixels = read(resolved, kSize, kSize);
        float sum = 0.0F;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                sum += pixels.at(x, y).r;
            }
        }

        const float average = sum / static_cast<float>(kSize * kSize);
        if (coverage) {
            EXPECT_GT(average, 0.25F);
            EXPECT_LT(average, 0.75F);
        } else {
            EXPECT_GT(average, 0.99F);
        }

        device().destroy(pipeline);
    }
}

// A pass draws into a mip level and a layer of a render target, which a draw samples back.
TEST_P(GpuPassTest, DrawsIntoMipLevelsAndLayers) {
    const Device::Image layered = makeImage({.type = Device::TextureType::Array, .width = kSize, .height = kSize, .layers = 2, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-layered"});
    const std::array<std::array<Device::ColorAttachment, 1>, 4> parts{{
        {{{.image = layered, .mipLevel = 0, .layer = 0, .clear = {1.0F, 0.0F, 0.0F, 1.0F}}}},
        {{{.image = layered, .mipLevel = 0, .layer = 1, .clear = {0.0F, 1.0F, 0.0F, 1.0F}}}},
        {{{.image = layered, .mipLevel = 1, .layer = 0, .clear = {0.0F, 0.0F, 1.0F, 1.0F}}}},
        {{{.image = layered, .mipLevel = 1, .layer = 1, .clear = {1.0F, 1.0F, 0.0F, 1.0F}}}},
    }};

    for (const std::array<Device::ColorAttachment, 1>& part : parts) {
        device().beginPass({.colors = part});
        device().endPass();
    }

    const Device::Image target = makeTarget(1, 1);
    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline pipeline = device().makePipeline({.program = program("array"), .colors = formats, .label = "haylen-test-array"});
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    const std::array<math::Color, 4> expected{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 0.0F, 1.0F}}};
    for (std::size_t part = 0; part < parts.size(); ++part) {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
        const std::array<float, 4> lookup{static_cast<float>(part / 2), static_cast<float>(part % 2), 0.0F, 1.0F};
        device().beginPass({.colors = colors});
        device().applyPipeline(pipeline);
        Device::Bindings bindings;
        bindings.textures[0] = layered;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();
        EXPECT_TRUE(isNear(read(target, 1, 1).at(0, 0), expected[part])) << part;
    }

    device().destroy(sampler);
    device().destroy(pipeline);
}

// Passes that draw one layer after another of an array or a volume, without the old contents of the layer that they draw into, leave what the passes before them drew into the other layers.
TEST_P(GpuPassTest, DrawsLayersWithoutTheirOldContentsBesideTheOthers) {
    // The coordinate that a lookup reads the first layer at and the way to the next one count layers in an array and parts of the depth in a volume.
    struct Case {
        Device::TextureType type;
        const char* program;
        float first;
        float step;
    };

    static constexpr std::array<Case, 2> kCases{{
        {.type = Device::TextureType::Array, .program = "array", .first = 0.0F, .step = 1.0F},
        {.type = Device::TextureType::Volume, .program = "volume", .first = 1.0F / 6.0F, .step = 1.0F / 3.0F},
    }};
    static constexpr std::array<math::Color, 3> kExpected{{{1.0F, 0.0F, 0.0F, 1.0F}, {0.0F, 1.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F, 1.0F}}};

    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline plane = makePlanePipeline(formats);
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    const Device::Image target = makeTarget(1, 1);
    for (const Case& each : kCases) {
        const Device::Image layered = makeImage({.type = each.type, .width = kSize, .height = kSize, .layers = static_cast<int>(kExpected.size()), .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-layered"});
        for (std::size_t layer = 0; layer < kExpected.size(); ++layer) {
            const std::array<Device::ColorAttachment, 1> colors{{{.image = layered, .layer = static_cast<int>(layer), .load = Device::Load::DontCare}}};
            device().beginPass({.colors = colors});
            device().applyPipeline(plane);
            drawPlane(kExpected[layer]);
            device().endPass();
        }

        const Device::Pipeline pipeline = device().makePipeline({.program = program(each.program), .colors = formats, .label = "haylen-test-layer"});
        Device::Bindings bindings;
        bindings.textures[0] = layered;
        bindings.samplers[0] = sampler;
        for (std::size_t layer = 0; layer < kExpected.size(); ++layer) {
            const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
            const std::array<float, 4> lookup{0.0F, each.first + (each.step * static_cast<float>(layer)), 0.0F, 1.0F};
            device().beginPass({.colors = colors});
            device().applyPipeline(pipeline);
            device().applyBindings(bindings);
            device().applyUniforms(0, std::as_bytes(std::span(lookup)));
            device().draw(0, 3, 1);
            device().endPass();
            device().commit();
            EXPECT_TRUE(isNear(read(target, 1, 1).at(0, 0), kExpected[layer])) << each.program << ", layer " << layer;
        }

        device().destroy(pipeline);
    }

    device().destroy(sampler);
}

// A pass of two views draws every draw into two layers of an array at once, the first one where the pass starts, with the view and the instances that the vertex stage reads, and leaves the other layers as they were.
TEST_P(GpuPassTest, DrawsTwoViewsIntoTwoLayersInOnePass) {
    if (!capabilities().multiview) {
        GTEST_SKIP() << "The device draws no pass of two views.";
    }

    const Device::Image layers = makeImage({.type = Device::TextureType::Array, .width = kSize, .height = kSize, .layers = 3, .kind = Device::ImageKind::RenderTarget, .label = "haylen-test-views"});
    const math::Color untouched{0.0F, 0.0F, 1.0F, 1.0F};
    const std::array<Device::ColorAttachment, 1> first{{{.image = layers, .layer = 0, .clear = untouched}}};
    device().beginPass({.colors = first});
    device().endPass();

    const std::array<Device::ColorTarget, 1> formats{};
    const Device::Pipeline views = device().makePipeline({.program = program("views"), .colors = formats, .label = "haylen-test-views"});
    const std::array<Device::ColorAttachment, 1> both{{{.image = layers, .layer = 1, .clear = math::Color::black()}}};
    const std::array<float, 8> viewColors{1.0F, 0.0F, 0.0F, 1.0F, 0.0F, 1.0F, 0.0F, 1.0F};
    device().beginPass({.colors = both, .label = "haylen-test-views", .views = Device::kMultiviewViews});
    device().applyPipeline(views);
    device().applyUniforms(0, std::as_bytes(std::span(viewColors)));
    device().draw(0, 6, 2);
    device().endPass();
    device().commit();

    const Device::Image target = makeTarget(kSize, kSize);
    const Device::Pipeline array = device().makePipeline({.program = program("array"), .colors = formats, .label = "haylen-test-array"});
    const Device::Sampler sampler = device().makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    const std::array<std::array<math::Color, 2>, 3> expected{{
        {untouched, untouched},
        {math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.5F, 0.0F, 0.0F, 1.0F}},
        {math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.5F, 0.0F, 1.0F}},
    }};
    for (int layer = 0; layer < 3; ++layer) {
        const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
        const std::array<float, 4> lookup{0.0F, static_cast<float>(layer), 0.0F, 1.0F};
        device().beginPass({.colors = colors});
        device().applyPipeline(array);
        Device::Bindings bindings;
        bindings.textures[0] = layers;
        bindings.samplers[0] = sampler;
        device().applyBindings(bindings);
        device().applyUniforms(0, std::as_bytes(std::span(lookup)));
        device().draw(0, 3, 1);
        device().endPass();
        device().commit();

        const Pixels pixels = read(target, kSize, kSize);
        const std::array<math::Color, 2>& halves = expected[static_cast<std::size_t>(layer)];
        EXPECT_TRUE(isNear(pixels.at(1, 4), halves[0], 3)) << "Layer " << layer;
        EXPECT_TRUE(isNear(pixels.at(6, 4), halves[1], 3)) << "Layer " << layer;
    }

    device().destroy(sampler);
    device().destroy(array);
    device().destroy(views);
}

// A pass that fails to begin, into an image that is not a render target or into more targets than a pass holds, leaves no pass open, so the next pass draws.
TEST_P(GpuPassTest, OpensNoPassWhenAPassFailsToBegin) {
    const Device::Image dynamic = makeImage({.width = kSize, .height = kSize, .kind = Device::ImageKind::Dynamic, .label = "haylen-test-dynamic"});
    const std::array<Device::ColorAttachment, 1> notTarget{{{.image = dynamic}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().beginPass({.colors = notTarget})); }), gpu::ContractError::Rule::PassAttachments);

    std::array<Device::ColorAttachment, Device::kMaxColorTargets + 1> tooMany{};

    for (Device::ColorAttachment& color : tooMany) {
        color.image = makeTarget(kSize, kSize);
    }

    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().beginPass({.colors = tooMany})); }), gpu::ContractError::Rule::PassAttachments);

    const math::Color color{0.0F, 1.0F, 0.0F, 1.0F};
    EXPECT_TRUE(isNear(clearAndRead(color, 2, 2).at(1, 1), color));
}

// A readback copies only a region inside its render target, and hands its pixels over once.
TEST_P(GpuPassTest, ReadsBackRegionsOfTheTargetOnce) {
    const Device::Image target = makeTarget(kSize, kSize);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().readImage(target, kSize + 1, kSize, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device().readImage(target, kSize, 0, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);

    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::white()}}};
    device().beginPass({.colors = colors});
    device().endPass();
    device().commit();
    const std::unique_ptr<Device::Readback> copy = device().readImage(target, kSize, kSize, Device::ReadbackLayout::Rgba8);
    EXPECT_EQ(finishCopy(*copy).size(), static_cast<std::size_t>(kSize * kSize * 4));
    device().commit();
    EXPECT_FALSE(copy->poll().has_value());
}

// A readback of floats hands over the light of a float render target as the target holds it, above 1 and below 0, four floats a pixel, while a readback of bytes clamps the same pixels to the range of a byte.
TEST_P(GpuPassTest, ReadsTheLightOfAFloatTargetAsItIs) {
    if (!device().getCapabilities().getFormat(Device::PixelFormat::Rgba16Float).render) {
        GTEST_SKIP() << "The device draws into no render targets of half floats.";
    }

    const Device::Image target = makeTarget(4, 2, Device::PixelFormat::Rgba16Float);
    const math::Color light{2.5F, -0.5F, 0.25F, 1.0F};
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = light}}};
    device().beginPass({.colors = colors});
    device().endPass();
    device().commit();

    const std::unique_ptr<Device::Readback> floats = device().readImage(target, 4, 2, Device::ReadbackLayout::RgbaFloat);
    const std::vector<std::uint8_t> read = finishCopy(*floats);
    ASSERT_EQ(read.size(), std::size_t{4 * 2 * 16});
    std::array<float, 4 * 2 * 4> values{};
    std::memcpy(values.data(), read.data(), read.size());
    for (std::size_t pixel = 0; pixel < 4 * 2; ++pixel) {
        EXPECT_EQ(values[pixel * 4], 2.5F) << pixel;
        EXPECT_EQ(values[pixel * 4 + 1], -0.5F) << pixel;
        EXPECT_EQ(values[pixel * 4 + 2], 0.25F) << pixel;
        EXPECT_EQ(values[pixel * 4 + 3], 1.0F) << pixel;
    }

    const std::unique_ptr<Device::Readback> bytes = device().readImage(target, 4, 2, Device::ReadbackLayout::Rgba8);
    const std::vector<std::uint8_t> clamped = finishCopy(*bytes);
    ASSERT_EQ(clamped.size(), std::size_t{4 * 2 * 4});
    EXPECT_EQ(clamped[0], 255);
    EXPECT_EQ(clamped[1], 0);
    EXPECT_EQ(clamped[2], 64);
    EXPECT_EQ(clamped[3], 255);
}

// The platform waits for the display outside a pass, after the readbacks that it starts once a frame committed and the objects with contents that a frame which draws nothing makes, which some devices record into the next frame.
TEST_P(GpuPassTest, WaitsForTheDisplayOutsidePassesAfterReadbacksAndUploads) {
    const Device::Image target = makeTarget(4, 4);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
    device().beginPass({.colors = colors, .label = "haylen-test-open-pass"});
    EXPECT_EQ(test::ContractRule::of([&] { device().waitForDisplay(); }), gpu::ContractError::Rule::PassOrder);
    device().endPass();
    device().commit();
    const std::unique_ptr<Device::Readback> copy = device().readImage(target, 4, 4, Device::ReadbackLayout::Rgba8);
    device().waitForDisplay();

    const std::array<std::byte, 16> pixels{};
    const std::array<std::span<const std::byte>, 1> levels{pixels};
    const Device::Image uploaded = makeImage({.width = 2, .height = 2, .levels = levels, .label = "haylen-test-uploaded"});
    EXPECT_TRUE(uploaded.isValid());
    device().waitForDisplay();
    EXPECT_EQ(finishCopy(*copy).size(), std::size_t{64});
    EXPECT_FALSE(device().isLost());
}

// A device whose thread may never wait, WebGPU and WebGL2 in a page, takes no frame while the GPU runs as many frames as it keeps in flight, so the platform holds its frames back until the GPU catches up instead of queuing frames without end, while every other device waits for its frames in flight itself.
TEST_P(GpuPassTest, TakesAFrameOnlyOnceTheGpuRunsFewerThanItsFramesInFlight) {
    const Device::Image target = makeTarget(kSize, kSize);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target, .clear = math::Color::black()}}};
    for (int frame = 0; frame < 3; ++frame) {
        device().beginPass({.colors = colors});
        device().endPass();
        device().commit();
    }

    // The page settles the work of the queue and the fences of WebGL2 only in a turn of its event loop, which the frames above never gave it.
    const bool waitsItself = GetParam() != Api::WebGpu && GetParam() != Api::WebGl2;
    EXPECT_EQ(device().canTakeFrame(), waitsItself);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!device().canTakeFrame() && std::chrono::steady_clock::now() < deadline) {
        test::EventLoop::yield();
    }

    EXPECT_TRUE(device().canTakeFrame()) << "The GPU did not finish the frames in flight within 10 seconds.";
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuPassTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuPassTest);

} // namespace haylen::gpu
