#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/Accesses.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "support/AllocationTracker.hpp"
#include "support/ContractRule.hpp"

namespace haylen::gpu {

class NullDeviceTest : public ::testing::Test {
  protected:
    [[nodiscard]] static Device::Image makeDynamic(NullDevice& device) {
        return device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::Dynamic, .label = "dynamic"});
    }

    // A frame of 8 by 4 pixels of a buffer of the kind in the format with the fence, whose release counts in `releases`.
    [[nodiscard]] static Device::ExternalFrame makeFrame(FrameKind kind, FrameFormat format, std::int64_t fence, int& releases) {
        return {.kind = kind, .handle = 1, .width = 8, .height = 4, .format = format, .matrix = ColorMatrix::Bt709, .range = ColorRange::Video, .fence = fence, .release = [&releases]() { ++releases; }};
    }

    // Draws one pass into the swapchain with a pipeline that writes the color channels.
    static void drawFrame(NullDevice& device, Device::Pipeline pipeline) {
        device.beginPass({.load = Device::Load::Clear, .clear = math::Color::white()});
        device.applyPipeline(pipeline);
        device.draw(0, 3, 1);
        device.endPass();
        device.commit();
    }

    std::array<std::byte, 16> pixels{};
    std::array<std::uint32_t, 1> words{0x07230203U};
};

// A device stages every image of a frame before it copies any, so a frame writes its images in one call before its first pass.
TEST_F(NullDeviceTest, WritesTheImagesOfAFrameInOneCallBeforeItsPasses) {
    NullDevice device;
    const Device::Image image = makeDynamic(device);
    const std::array<Device::ImageWrite, 1> writes{{{.image = image, .region = {0, 0, 2, 2}, .pixels = pixels}}};
    device.writeImages(writes);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(writes)); }), gpu::ContractError::Rule::ImageWrite);
    device.commit();
    EXPECT_EQ(device.getLastFrame().imageWrites, 1);
    EXPECT_EQ(device.getLastFrame().imageWriteBytes, pixels.size());

    device.beginPass({});
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(writes)); }), gpu::ContractError::Rule::ImageWrite);
    device.commit();
    device.writeImages(writes);

    const Device::Image texture = device.makeImage({.width = 2, .height = 2, .levels = std::array<std::span<const std::byte>, 1>{pixels}, .label = "texture"});
    const std::array<Device::ImageWrite, 1> fixed{{{.image = texture, .region = {0, 0, 2, 2}, .pixels = pixels}}};
    device.commit();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(fixed)); }), gpu::ContractError::Rule::ImageWrite);
}

// A write replaces a region inside its image with the pixels of that region alone, and each image takes one write in a call, so no copy of the call waits for another.
TEST_F(NullDeviceTest, WritesOneRegionInsideEachDynamicImage) {
    NullDevice device;
    const Device::Image image = makeDynamic(device);
    const std::span<const std::byte> texel = std::span(pixels).first(4);
    const std::array<Device::ImageWrite, 1> part{{{.image = image, .region = {1, 0, 1, 1}, .pixels = texel}}};
    device.writeImages(part);
    device.commit();
    EXPECT_EQ(device.getLastFrame().imageWriteBytes, texel.size());

    const std::array<Device::Region, 4> outside{{{2, 0, 1, 1}, {-1, 0, 1, 1}, {0, 1, 1, 2}, {0, 0, 0, 1}}};
    for (const Device::Region region : outside) {
        const std::array<Device::ImageWrite, 1> writes{{{.image = image, .region = region, .pixels = texel}}};
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(writes)); }), gpu::ContractError::Rule::ImageWrite) << region.x << ", " << region.y;
        device.commit();
    }

    const std::array<Device::ImageWrite, 1> tooFewPixels{{{.image = image, .region = {0, 0, 2, 1}, .pixels = texel}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(tooFewPixels)); }), gpu::ContractError::Rule::ImageWrite);
    device.commit();

    const std::array<Device::ImageWrite, 2> twice{{{.image = image, .region = {0, 0, 1, 1}, .pixels = texel}, {.image = image, .region = {0, 0, 1, 1}, .pixels = texel}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(twice)); }), gpu::ContractError::Rule::ImageWrite);
    device.commit();

    const std::array<Device::ImageWrite, 2> apart{{{.image = image, .region = {0, 0, 1, 1}, .pixels = texel}, {.image = image, .region = {1, 1, 1, 1}, .pixels = texel}}};
    EXPECT_NO_THROW(device.writeImages(apart));
}

// The device holds room for a bounded number of objects of each kind, like a real one, and reports it.
TEST_F(NullDeviceTest, RunsOutOfRoomLikeARealDevice) {
    NullDevice device;
    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> colors{};
    std::vector<Device::Pipeline> pipelines;
    std::string error;
    try {
        while (pipelines.size() <= static_cast<std::size_t>(NullDevice::kPipelinePoolSize)) {
            pipelines.push_back(device.makePipeline({.program = program, .colors = colors, .label = "empty"}));
        }
    } catch (const std::runtime_error& failure) {
        error = failure.what();
    }

    EXPECT_EQ(error, "The graphics device has no room for another pipeline. At most 2048 pipelines can exist at once.");
    EXPECT_EQ(pipelines.size(), static_cast<std::size_t>(NullDevice::kPipelinePoolSize));

    std::vector<Device::Pool> pools;
    device.readPools(pools);
    for (const Device::Pool& pool : pools) {
        if (pool.name == "pipelines") {
            EXPECT_EQ(pool.used, NullDevice::kPipelinePoolSize);
        }
    }

    device.destroy(pipelines.back());
    EXPECT_NO_THROW(static_cast<void>(device.makePipeline({.program = program, .colors = colors, .label = "empty"})));
}

// A device without independent blending applies the blend and the write mask of the first color to every color, so the engine never asks it for different ones, and a device with it takes them.
TEST_F(NullDeviceTest, RejectsPipelinesWhoseColorsBlendApartWithoutIndependentBlending) {
    NullDevice device;
    const Device::Program program = device.makeProgram({.label = "empty"});
    const Device::Blend adding{.enabled = true, .sourceColor = Device::BlendFactor::SourceAlpha, .destinationColor = Device::BlendFactor::One};
    const std::array<Device::ColorTarget, 2> alike{{{.blend = adding}, {.blend = adding}}};
    EXPECT_NO_THROW(static_cast<void>(device.makePipeline({.program = program, .colors = alike, .label = "alike"})));
    const std::array<Device::ColorTarget, 2> blends{{{.blend = adding}, {}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = blends, .label = "blends"})); }), gpu::ContractError::Rule::Pipeline);
    const std::array<Device::ColorTarget, 2> masks{{{.blend = adding}, {.writeMask = Device::ColorMask::None, .blend = adding}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = masks, .label = "masks"})); }), gpu::ContractError::Rule::Pipeline);

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.independentBlend = true;
    NullDevice independent(Language::None, capabilities);
    const Device::Program made = independent.makeProgram({.label = "empty"});
    EXPECT_NO_THROW(static_cast<void>(independent.makePipeline({.program = made, .colors = blends, .label = "blends"})));

    const std::array<Device::ColorTarget, 1> wide{{{.format = Device::PixelFormat::Rgba32Float, .blend = adding}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = wide, .label = "wide"})); }), gpu::ContractError::Rule::Pipeline);
}

// A pipeline takes no more color targets and vertex buffers than the contract holds.
TEST_F(NullDeviceTest, RefusesPipelinesBeyondTheLimitsOfTheContract) {
    NullDevice device;
    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, Device::kMaxColorTargets + 1> colors{};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = colors, .label = "colors"})); }), gpu::ContractError::Rule::Pipeline);

    const std::array<Device::VertexBufferLayout, Device::kMaxVertexBuffers + 1> buffers{};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .buffers = buffers, .colors = std::span(colors).first(1), .label = "buffers"})); }), gpu::ContractError::Rule::Pipeline);
}

// A program binds its blocks, textures and samplers only at the slots of the contract, one binding of a kind and a stage at each.
TEST_F(NullDeviceTest, RefusesProgramsWithSlotsOutsideTheContract) {
    NullDevice device;
    const std::array<Device::BlockBinding, 1> block{{{.slot = static_cast<int>(Device::kMaxBlocks), .size = 16}}};
    const std::array<Device::TextureBinding, 1> texture{{{.slot = static_cast<int>(Device::kMaxTextures)}}};
    const std::array<Device::SamplerBinding, 1> sampler{{{.slot = -1}}};
    const std::array<Device::TextureBinding, 2> shared{{{.slot = 1, .binding = 0}, {.slot = 1, .binding = 1}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.blocks = block, .label = "block"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.textures = texture, .label = "texture"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.samplers = sampler, .label = "sampler"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.textures = shared, .label = "shared"})); }), gpu::ContractError::Rule::Program);
}

// The attributes of a pipeline name one of its vertex buffers and lie on whole words inside its stride, whatever the format takes, which some graphics APIs refuse and others read past.
TEST_F(NullDeviceTest, RefusesVertexLayoutsThatReachPastTheirBuffers) {
    NullDevice device;
    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> colors{};
    // clang-format off
    const auto make = [&](int stride, Device::VertexAttribute attribute) {
        const std::array<Device::VertexBufferLayout, 1> buffers{{{.stride = stride}}};
        static_cast<void>(device.makePipeline({.program = program, .buffers = buffers, .attributes = std::span(&attribute, 1), .colors = colors, .label = "layout"}));
    };
    // clang-format on
    EXPECT_NO_THROW(make(16, {.offset = 12, .format = Device::VertexFormat::UInt1010102Normalized}));
    EXPECT_NO_THROW(make(16, {.offset = 8, .format = Device::VertexFormat::UShort4}));

    const std::array<std::pair<int, Device::VertexAttribute>, 7> refused{{
        {16, {.offset = 12, .format = Device::VertexFormat::Short4Normalized}},
        {16, {.offset = 8, .format = Device::VertexFormat::Float3}},
        {16, {.offset = 2, .format = Device::VertexFormat::Half2}},
        {16, {.offset = -4, .format = Device::VertexFormat::Float}},
        {14, {.format = Device::VertexFormat::Float}},
        {16, {.buffer = 1, .format = Device::VertexFormat::Float}},
        {16, {.location = static_cast<int>(Device::kMaxAttributes), .format = Device::VertexFormat::Float}},
    }};
    for (const auto& [stride, attribute] : refused) {
        EXPECT_EQ(test::ContractRule::of([&] { make(stride, attribute); }), gpu::ContractError::Rule::Pipeline) << "Stride " << stride << ", offset " << attribute.offset;
    }
}

// The device counts only the images of other owners, and takes the foveation of the owner of a texture only where its capability says so and never for a framebuffer.
TEST_F(NullDeviceTest, ImportsTheFoveationOfAnOwnerOnlyWhereItHasTheCapability) {
    NullDevice device;
    static_cast<void>(makeDynamic(device));
    EXPECT_EQ(device.getExternalImageCount(), 0U);
    const Device::ExternalImage foveated{.handle = 1, .width = 64, .height = 64, .format = Device::PixelFormat::Rgba16Float, .foveation = 2, .label = "foveated"};
    const Device::Image image = device.importImage(foveated);
    EXPECT_EQ(device.getExternalImageCount(), 1U);
    device.destroy(image);
    EXPECT_EQ(device.getExternalImageCount(), 0U);

    const Device::ExternalImage framebuffer{.kind = Device::ExternalImage::Kind::Framebuffer, .handle = 1, .width = 64, .height = 64, .foveation = 2, .label = "framebuffer"};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importImage(framebuffer)); }), gpu::ContractError::Rule::Image);

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.foveatedImages = false;
    NullDevice plain(Language::None, capabilities);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(plain.importImage(foveated)); }), gpu::ContractError::Rule::Image);
    EXPECT_NO_THROW(static_cast<void>(plain.importImage({.handle = 1, .width = 64, .height = 64, .format = Device::PixelFormat::Rgba16Float, .label = "plain"})));
}

// A frame of a buffer of the platform, in colors or in planes of video, becomes a texture that the device lets go of when it ends, and a frame that breaks the contract runs its release before the device refuses it. Only a buffer of Android leaves the colors of its video to the driver.
TEST_F(NullDeviceTest, ImportsFramesOfBuffersWithinTheContract) {
    NullDevice device;
    int releases = 0;
    Device::ExternalFrame driverColors = makeFrame(FrameKind::HardwareBuffer, FrameFormat::Nv12, 3, releases);
    driverColors.matrix = gpu::ColorMatrix::Unknown;
    driverColors.range = gpu::ColorRange::Unknown;
    const Device::Image image = device.importFrame(std::move(driverColors));
    EXPECT_EQ(device.getFrameImageCount(), 1U);
    EXPECT_EQ(releases, 0);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeView({.image = image, .label = "frame"})); }), gpu::ContractError::Rule::View);
    device.destroy(image);
    EXPECT_EQ(device.getFrameImageCount(), 0U);
    EXPECT_EQ(releases, 1);

    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importFrame(makeFrame(FrameKind::PixelBuffer, FrameFormat::Bgra8, 3, releases))); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importFrame(makeFrame(FrameKind::DmaBuf, FrameFormat::Bgra8, -1, releases))); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importFrame(makeFrame(FrameKind::HardwareBuffer, FrameFormat::Bgra8, -1, releases))); }), gpu::ContractError::Rule::Image);
    Device::ExternalFrame odd = makeFrame(FrameKind::PixelBuffer, FrameFormat::P010, -1, releases);
    odd.width = 7;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importFrame(std::move(odd))); }), gpu::ContractError::Rule::Image);
    Device::ExternalFrame chroma = makeFrame(FrameKind::PixelBuffer, FrameFormat::Nv12, -1, releases);
    chroma.chromaHandle = 4;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importFrame(std::move(chroma))); }), gpu::ContractError::Rule::Image);
    Device::ExternalFrame unnamed = makeFrame(FrameKind::PixelBuffer, FrameFormat::Nv12, -1, releases);
    unnamed.range = gpu::ColorRange::Unknown;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.importFrame(std::move(unnamed))); }), gpu::ContractError::Rule::Image);
    Device::ExternalFrame planes = makeFrame(FrameKind::DmaBuf, FrameFormat::Nv12, -1, releases);
    planes.stride = 8;
    planes.chromaHandle = 4;
    planes.chromaStride = 8;
    const Device::Image video = device.importFrame(std::move(planes));
    device.destroy(video);
    EXPECT_EQ(releases, 8);

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.frameFormats = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::Rgba8));
    NullDevice plain(Language::None, capabilities);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(plain.importFrame(makeFrame(FrameKind::VideoFrame, FrameFormat::Nv12, -1, releases))); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(releases, 9);
}

// Every draw needs a pass and a pipeline, and the record of the last frame says what each pass cleared to and wrote.
TEST_F(NullDeviceTest, ChecksDrawsAndRecordsTheFramesWithoutAllocatingOnceSteady) {
    NullDevice device;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.draw(0, 3, 1)); }), gpu::ContractError::Rule::PassOrder);
    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> colors{{{.writeMask = Device::ColorMask::Rgb}}};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = colors, .swapchain = true, .label = "swapchain"});
    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({})); }), gpu::ContractError::Rule::PassOrder);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.draw(0, 3, 1)); }), gpu::ContractError::Rule::PipelineState);
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyPipeline(pipeline)); }), gpu::ContractError::Rule::PassOrder);
    device.commit();

    drawFrame(device, pipeline);
    ASSERT_EQ(device.getLastFrame().passes.size(), 1U);
    const NullDevice::PassRecord& pass = device.getLastFrame().passes.front();
    EXPECT_TRUE(pass.swapchain);
    EXPECT_EQ(pass.clear, math::Color::white());
    ASSERT_EQ(pass.masks.size(), 1U);
    EXPECT_EQ(pass.masks.front(), Device::ColorMask::Rgb);
    EXPECT_EQ(pass.draws, 1);

    const test::AllocationTracker tracker;

    for (int frame = 0; frame < 4; ++frame) {
        drawFrame(device, pipeline);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A device lost in the middle of a pass, as a reset of the GPU leaves it, ends that frame without an exception, makes inert objects that every destroy ignores, draws nothing and fails its reads with the sentence of a copy that the GPU never finished.
TEST_F(NullDeviceTest, ActsTheSameWayOnEveryCallOnceLost) {
    NullDevice device;
    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> colors{{{.writeMask = Device::ColorMask::Rgb}}};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = colors, .swapchain = true, .label = "swapchain"});
    device.beginPass({});
    device.pushDebugGroup("lost");

    device.lose();
    EXPECT_NO_THROW(device.applyPipeline(pipeline));
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    EXPECT_NO_THROW(device.endPass());
    EXPECT_NO_THROW(device.commit());

    const Device::Image image = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    EXPECT_NO_THROW(drawFrame(device, {}));
    EXPECT_NO_THROW(device.destroy(image));

    const std::unique_ptr<Device::Readback> read = device.readImage(image, 2, 2, Device::ReadbackLayout::Rgba8);
    try {
        static_cast<void>(read->poll());
        ADD_FAILURE() << "A read of a lost device delivered pixels.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string(error.what()), "The GPU could not hand over the pixels of a render target, as when its device is lost. Read again once the app has its new graphics device.");
    }
}

// Images fit their type, layers, mip levels and sample count, textures bring the pixels of every layer of every level, and depth formats belong to depth stencil images alone.
TEST_F(NullDeviceTest, ChecksTheShapeLevelsAndFormatOfImages) {
    NullDevice device;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 2, .height = 2, .layers = 2, .kind = Device::ImageKind::RenderTarget, .label = "flat"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Cube, .width = 2, .height = 2, .layers = 4, .kind = Device::ImageKind::RenderTarget, .label = "cube"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .mipLevels = 4, .kind = Device::ImageKind::RenderTarget, .label = "levels"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .sampleCount = 3, .kind = Device::ImageKind::RenderTarget, .label = "samples"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .kind = Device::ImageKind::Dynamic, .label = "multisampled"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::RenderTarget, .label = "depth"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::DepthStencil, .label = "color"})); }), gpu::ContractError::Rule::Image);
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.width = 4, .height = 4, .mipLevels = 3, .kind = Device::ImageKind::RenderTarget, .label = "levels"})));
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::Depth24Stencil8, .kind = Device::ImageKind::DepthStencil, .label = "depth"})));

    // An array keeps its layers at every level, and a volume halves its slices with its sides.
    const std::vector<std::byte> arrayBase(2 * 2 * 3 * 4);
    const std::vector<std::byte> arrayTop(1 * 1 * 3 * 4);
    const std::array<std::span<const std::byte>, 2> arrayLevels{arrayBase, arrayTop};
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::Array, .width = 2, .height = 2, .layers = 3, .mipLevels = 2, .levels = arrayLevels, .label = "array"})));
    const std::vector<std::byte> volumeBase(2 * 2 * 2 * 4);
    const std::vector<std::byte> volumeTop(1 * 1 * 1 * 4);
    const std::array<std::span<const std::byte>, 2> volumeLevels{volumeBase, volumeTop};
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::Volume, .width = 2, .height = 2, .layers = 2, .mipLevels = 2, .levels = volumeLevels, .label = "volume"})));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Volume, .width = 2, .height = 2, .layers = 2, .mipLevels = 2, .levels = arrayLevels, .label = "volume"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 2, .height = 2, .mipLevels = 1, .levels = volumeLevels, .label = "texture"})); }), gpu::ContractError::Rule::Image);
}

// An image and a pipeline take only the sample counts that the capabilities give their formats, and a volume and a cube only the sizes of their own limits.
TEST_F(NullDeviceTest, ChecksTheSampleCountsAndTheSizesOfEachKindOfImage) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.getFormat(Device::PixelFormat::R32Float).sampleCounts = 1;
    capabilities.getFormat(Device::PixelFormat::Depth24Stencil8).sampleCounts = 1 | 4;
    capabilities.maxVolumeSize = 16;
    capabilities.maxCubeSize = 32;
    NullDevice device(Language::None, capabilities);

    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::R32Float, .kind = Device::ImageKind::RenderTarget, .label = "floats"})); }), gpu::ContractError::Rule::Image);
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.width = 4, .height = 4, .sampleCount = 8, .format = Device::PixelFormat::Rgba16Float, .kind = Device::ImageKind::RenderTarget, .label = "halves"})));

    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> floats{{{.format = Device::PixelFormat::R32Float}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = floats, .sampleCount = 4, .label = "floats"})); }), gpu::ContractError::Rule::Pipeline);
    const std::array<Device::ColorTarget, 1> colors{};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = colors, .depthStencil = {.format = Device::PixelFormat::Depth24Stencil8}, .sampleCount = 2, .label = "depth"})); }), gpu::ContractError::Rule::Pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = colors, .alphaToCoverage = true, .label = "coverage"})); }), gpu::ContractError::Rule::Pipeline);

    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Volume, .width = 16, .height = 16, .layers = 17, .kind = Device::ImageKind::RenderTarget, .label = "volume"})); }), gpu::ContractError::Rule::Image);
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::Volume, .width = 16, .height = 16, .layers = 16, .kind = Device::ImageKind::RenderTarget, .label = "volume"})));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Cube, .width = 64, .height = 64, .layers = 6, .kind = Device::ImageKind::RenderTarget, .label = "cube"})); }), gpu::ContractError::Rule::Image);
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::Cube, .width = 32, .height = 32, .layers = 6, .kind = Device::ImageKind::RenderTarget, .label = "cube"})));
}

// The attachments of a pass share one size and sample count, a multisampled color resolves into a render target of one sample of its format, and every pipeline drawn in a pass draws into its attachments.
TEST_F(NullDeviceTest, ChecksTheAttachmentsOfPassesAndThePipelinesDrawnInThem) {
    NullDevice device;
    const Device::Image samples = device.makeImage({.width = 8, .height = 8, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "samples"});
    const Device::Image resolved = device.makeImage({.width = 8, .height = 8, .kind = Device::ImageKind::RenderTarget, .label = "resolved"});
    const Device::Image halfFloat = device.makeImage({.width = 8, .height = 8, .format = Device::PixelFormat::Rgba16Float, .kind = Device::ImageKind::RenderTarget, .label = "half"});
    const Device::Image depth = device.makeImage({.width = 8, .height = 8, .sampleCount = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    const Device::Image small = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "small"});

    const std::array<Device::ColorAttachment, 1> wrongResolve{{{.image = samples, .resolve = halfFloat}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.colors = wrongResolve})); }), gpu::ContractError::Rule::PassAttachments);
    const std::array<Device::ColorAttachment, 1> singleResolve{{{.image = resolved, .resolve = halfFloat}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.colors = singleResolve})); }), gpu::ContractError::Rule::PassAttachments);
    const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .store = Device::Store::Discard, .resolve = resolved}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.colors = colors, .depthStencil = Device::DepthStencilAttachment{.image = small}})); }), gpu::ContractError::Rule::PassAttachments);

    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline single = device.makePipeline({.program = program, .colors = targets, .depthStencil = {.format = Device::PixelFormat::Depth32Float}, .label = "single"});
    const Device::Pipeline matching = device.makePipeline({.program = program, .colors = targets, .depthStencil = {.format = Device::PixelFormat::Depth32Float}, .sampleCount = 4, .label = "matching"});
    const Device::Pipeline swapchain = device.makePipeline({.program = program, .colors = targets, .swapchain = true, .label = "swapchain"});
    device.beginPass({.colors = colors, .depthStencil = Device::DepthStencilAttachment{.image = depth}});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyPipeline(single)); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyPipeline(swapchain)); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_NO_THROW(device.applyPipeline(matching));
    device.endPass();
    device.commit();
}

// The rates of an image of a byte for each tile reach the draws of the pipelines of coarse shading alone, and only an offscreen pass of one view that the tiles cover takes such an image.
TEST_F(NullDeviceTest, ShadesTheDrawsThatAskForItByTheRatesOfTheirPass) {
    NullDevice device;
    const int tile = device.getCapabilities().shadingRateTile;
    const Device::Image color = device.makeImage({.width = tile * 2, .height = tile + 1, .kind = Device::ImageKind::RenderTarget, .label = "color"});
    const Device::Image rates = device.makeImage({.width = 2, .height = 2, .format = Device::PixelFormat::R8, .kind = Device::ImageKind::ShadingRate, .label = "rates"});
    const Device::Image few = device.makeImage({.width = 2, .height = 1, .format = Device::PixelFormat::R8, .kind = Device::ImageKind::ShadingRate, .label = "few"});
    const Device::Buffer bytes = device.makeBuffer({.size = 512, .usage = {.storage = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "bytes"});
    device.copyBlocks(bytes, 0, rates, 0, 0);

    const std::array<Device::ColorAttachment, 1> colors{{{.image = color}}};
    const auto begin = [&device](const Device::PassDesc& desc) { return test::ContractRule::of([&] { device.beginPass(desc); }); };
    EXPECT_EQ(begin({.colors = colors, .shadingRates = few}), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(begin({.colors = colors, .shadingRates = color}), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(begin({.shadingRates = rates}), gpu::ContractError::Rule::PassAttachments);

    const Device::Program program = device.makeProgram({.label = "program"});
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline coarse = device.makePipeline({.program = program, .colors = targets, .coarseShading = true, .label = "coarse"});
    const Device::Pipeline fine = device.makePipeline({.program = program, .colors = targets, .label = "fine"});
    for (const Device::Image image : {rates, Device::Image{}}) {
        device.beginPass({.colors = colors, .shadingRates = image});
        device.applyPipeline(coarse);
        device.draw(0, 3, 1);
        device.applyPipeline(fine);
        device.draw(0, 3, 1);
        device.endPass();
    }

    device.commit();
    EXPECT_EQ(device.getLastFrame().passes.front().coarseDraws, 1);
    EXPECT_EQ(device.getLastFrame().passes.back().coarseDraws, 0);

    Device::Capabilities capabilities = device.getCapabilities();
    capabilities.shadingRateTile = 0;
    NullDevice without(gpu::Language::None, capabilities);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(without.makeImage({.width = 2, .height = 2, .format = Device::PixelFormat::R8, .kind = Device::ImageKind::ShadingRate, .label = "rates"})); }), gpu::ContractError::Rule::Image);
}

// A pass of two views draws offscreen into two layers of arrays, or of cubes on a device with image views, only with the pipelines of programs of two views, which draw nowhere else, and the record of the pass keeps its views.
TEST_F(NullDeviceTest, ChecksThePassesOfTwoViewsAndThePipelinesDrawnInThem) {
    NullDevice device;
    const Device::Image layers = device.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 3, .kind = Device::ImageKind::RenderTarget, .label = "layers"});
    const Device::Image depth = device.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 2, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    const Device::Image cube = device.makeImage({.type = Device::TextureType::Cube, .width = 8, .height = 8, .layers = 6, .kind = Device::ImageKind::RenderTarget, .label = "cube"});
    const Device::Image flat = device.makeImage({.width = 8, .height = 8, .kind = Device::ImageKind::RenderTarget, .label = "flat"});

    const std::array<Device::ColorAttachment, 1> both{{{.image = layers, .layer = 1}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.colors = both, .views = 3})); }), gpu::ContractError::Rule::PassAttachments);
    const std::array<Device::ColorAttachment, 1> pastTheEnd{{{.image = layers, .layer = 2}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.colors = pastTheEnd, .views = Device::kMultiviewViews})); }), gpu::ContractError::Rule::PassAttachments);
    const std::array<Device::ColorAttachment, 1> flatColor{{{.image = flat}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.colors = flatColor, .views = Device::kMultiviewViews})); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.views = Device::kMultiviewViews})); }), gpu::ContractError::Rule::PassAttachments);

    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.views = 3, .label = "three"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.compute = {.entry = "main"}, .views = Device::kMultiviewViews, .label = "compute"})); }), gpu::ContractError::Rule::Program);
    const Device::Program program = device.makeProgram({.views = Device::kMultiviewViews, .label = "views"});
    const std::array<Device::ColorTarget, 1> targets{};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = targets, .swapchain = true, .label = "swapchain"})); }), gpu::ContractError::Rule::Pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = targets, .sampleCount = 4, .label = "samples"})); }), gpu::ContractError::Rule::Pipeline);
    const Device::Pipeline views = device.makePipeline({.program = program, .colors = targets, .depthStencil = {.format = Device::PixelFormat::Depth32Float}, .label = "views"});
    const Device::Pipeline single = device.makePipeline({.program = device.makeProgram({.label = "single"}), .colors = targets, .depthStencil = {.format = Device::PixelFormat::Depth32Float}, .label = "single"});

    device.beginPass({.colors = both, .depthStencil = Device::DepthStencilAttachment{.image = depth}, .views = Device::kMultiviewViews});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyPipeline(single)); }), gpu::ContractError::Rule::PassAttachments);
    device.applyPipeline(views);
    device.draw(0, 3, 1);
    device.endPass();
    device.beginPass({.colors = flatColor, .depthStencil = Device::DepthStencilAttachment{.image = device.makeImage({.width = 8, .height = 8, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "flat-depth"})}});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyPipeline(views)); }), gpu::ContractError::Rule::PassAttachments);
    device.endPass();
    device.commit();
    ASSERT_EQ(device.getLastFrame().passes.size(), 2U);
    EXPECT_EQ(device.getLastFrame().passes.front().views, Device::kMultiviewViews);
    EXPECT_EQ(device.getLastFrame().passes.back().views, 1);

    const std::array<Device::ColorAttachment, 1> faces{{{.image = cube, .layer = 4}}};
    EXPECT_NO_THROW(device.beginPass({.colors = faces, .views = Device::kMultiviewViews}));
    device.endPass();
    device.commit();

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.imageViews = false;
    NullDevice withoutViews(Language::None, capabilities);
    const Device::Image arrayed = withoutViews.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 2, .kind = Device::ImageKind::RenderTarget, .label = "arrayed"});
    const Device::Image faced = withoutViews.makeImage({.type = Device::TextureType::Cube, .width = 8, .height = 8, .layers = 6, .kind = Device::ImageKind::RenderTarget, .label = "faced"});
    const std::array<Device::ColorAttachment, 1> arrayedColor{{{.image = arrayed}}};
    const std::array<Device::ColorAttachment, 1> facedColor{{{.image = faced}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(withoutViews.beginPass({.colors = facedColor, .views = Device::kMultiviewViews})); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_NO_THROW(withoutViews.beginPass({.colors = arrayedColor, .views = Device::kMultiviewViews}));
    withoutViews.endPass();

    capabilities = NullDevice::getDefaultCapabilities();
    capabilities.multiview = false;
    NullDevice oneView(Language::None, capabilities);
    const Device::Image oneViewLayers = oneView.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 2, .kind = Device::ImageKind::RenderTarget, .label = "layers"});
    const std::array<Device::ColorAttachment, 1> oneViewColor{{{.image = oneViewLayers}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(oneView.makeProgram({.views = Device::kMultiviewViews, .label = "views"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(oneView.beginPass({.colors = oneViewColor, .views = Device::kMultiviewViews})); }), gpu::ContractError::Rule::PassAttachments);
}

// A pipeline that the device still compiles in the background draws nothing, a pass applies it once it compiled, and no pipeline of the swapchain compiles in the background.
TEST_F(NullDeviceTest, AppliesAPipelineOfAQueueOnlyOnceItCompiled) {
    NullDevice device;
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(jobs, core::JobSystem::Pool::Task);
    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::ColorTarget, 1> targets{};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makePipeline({.program = program, .colors = targets, .swapchain = true, .compileQueue = &queue, .label = "swapchain"})); }), gpu::ContractError::Rule::Pipeline);

    device.holdPipelines(true);
    const Device::Pipeline made = device.makePipeline({.program = program, .colors = targets, .label = "made"});
    const Device::Pipeline later = device.makePipeline({.program = program, .colors = targets, .compileQueue = &queue, .label = "later"});
    EXPECT_EQ(device.getPipelineState(made), Device::PipelineState::Ready);
    EXPECT_EQ(device.getPipelineState(later), Device::PipelineState::Compiling);

    const Device::Image color = device.makeImage({.width = 8, .height = 8, .kind = Device::ImageKind::RenderTarget, .label = "color"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = color}}};
    device.beginPass({.colors = colors});
    EXPECT_NO_THROW(device.applyPipeline(made));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyPipeline(later)); }), gpu::ContractError::Rule::PipelineCompile);
    device.endPass();
    device.commit();

    device.holdPipelines(false);
    EXPECT_EQ(device.getPipelineState(later), Device::PipelineState::Ready);
    device.beginPass({.colors = colors});
    EXPECT_NO_THROW(device.applyPipeline(later));
    device.endPass();
    device.commit();

    // A pipeline that compiled stays ready while the device holds those that come after it.
    device.holdPipelines(true);
    EXPECT_EQ(device.getPipelineState(later), Device::PipelineState::Ready);
}

// A draw samples no attachment of its own pass, takes images of the type and kind of its texture slots, and reads the bindings and every uniform block that came after its pipeline.
TEST_F(NullDeviceTest, RequiresTheBindingsAndUniformsOfEveryDraw) {
    NullDevice device;
    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    const std::array<Device::BlockBinding, 1> blocks{{{.slot = 0, .size = 16}}};
    const Device::Program program = device.makeProgram({.blocks = blocks, .textures = textures, .samplers = samplers, .label = "textured"});
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = targets, .label = "textured"});
    const Device::Image target = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const Device::Image other = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "other"});
    const Device::Sampler sampler = device.makeSampler({});
    const Device::Sampler comparing = device.makeSampler({.compare = Device::CompareFunction::Less});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};

    device.beginPass({.colors = colors});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.textures[0] = target;
    bindings.samplers[0] = sampler;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyBindings(bindings)); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[0] = other;
    bindings.samplers[0] = comparing;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyBindings(bindings)); }), gpu::ContractError::Rule::Bindings);
    bindings.samplers[0] = sampler;
    device.applyBindings(bindings);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.draw(0, 3, 1)); }), gpu::ContractError::Rule::PipelineState);
    device.applyUniforms(0, pixels);
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    device.applyPipeline(pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.draw(0, 3, 1)); }), gpu::ContractError::Rule::PipelineState);
    device.endPass();
    device.commit();
}

// A stream frame names a flat texture of floats with the flat texture of its chroma and its conversion block of its stage, which the device binds, so a draw leaves both out and samples a frame of any format only at the slot of a frame.
TEST_F(NullDeviceTest, SamplesFramesOnlyAtTheSlotsOfStreamFrames) {
    int releases = 0;
    NullDevice device;
    const std::array<Device::TextureBinding, 3> textures{{{.slot = 0}, {.slot = 1}, {.slot = 2}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    const std::array<Device::BlockBinding, 1> blocks{{{.slot = 1, .stages = {.fragment = true}, .size = 64}}};
    const std::array<Device::FrameBinding, 1> frames{{{.texture = 0, .planes = Device::FrameBinding::Planes{.chroma = 1, .conversion = 1}}}};
    const std::array<Device::FrameBinding, 1> selfChroma{{{.texture = 0, .planes = Device::FrameBinding::Planes{.chroma = 0, .conversion = 1}}}};
    const std::array<Device::FrameBinding, 1> missingBlock{{{.texture = 0, .planes = Device::FrameBinding::Planes{.chroma = 1, .conversion = 3}}}};
    const std::array<Device::FrameBinding, 1> together{{{.texture = 0}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.blocks = blocks, .textures = textures, .samplers = samplers, .frames = selfChroma, .label = "frame"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.blocks = blocks, .textures = textures, .samplers = samplers, .frames = missingBlock, .label = "frame"})); }), gpu::ContractError::Rule::Program);

    const Device::Program program = device.makeProgram({.blocks = blocks, .textures = textures, .samplers = samplers, .frames = frames, .label = "frame"});
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = targets, .label = "frame"});
    const Device::Image target = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const Device::Image plain = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "plain"});
    const Device::Buffer uniforms = device.makeBuffer({.size = Device::kUniformBufferAlignment, .usage = {.uniform = true}, .update = Device::BufferUpdate::Dynamic, .label = "uniforms"});
    const Device::Image video = device.importFrame(makeFrame(FrameKind::PixelBuffer, FrameFormat::Nv12, -1, releases));
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};

    device.beginPass({.colors = colors});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.textures[0] = video;
    bindings.textures[2] = plain;
    bindings.samplers[0] = device.makeSampler({});
    EXPECT_NO_THROW(device.applyBindings(bindings));
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    EXPECT_EQ(test::ContractRule::of([&] { device.applyUniforms(1, pixels); }), gpu::ContractError::Rule::Uniforms);
    bindings.textures[1] = plain;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[1] = {};
    bindings.uniformBuffers[1] = {.buffer = uniforms};
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.uniformBuffers[1] = {};
    bindings.textures[0] = plain;
    bindings.textures[2] = video;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[2] = plain;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    device.endPass();
    device.commit();

    NullDevice combined(Language::Spirv, NullDevice::getDefaultCapabilities());
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(combined.makeProgram({.vertex = {.bytecode = std::as_bytes(std::span(words))}, .fragment = {.bytecode = std::as_bytes(std::span(words))}, .blocks = blocks, .textures = textures, .samplers = samplers, .frames = frames, .label = "frame"})); }), gpu::ContractError::Rule::Program);
    EXPECT_NO_THROW(static_cast<void>(combined.makeProgram({.vertex = {.bytecode = std::as_bytes(std::span(words))}, .fragment = {.bytecode = std::as_bytes(std::span(words))}, .textures = textures, .samplers = samplers, .frames = together, .label = "frame"})));

    NullDevice rgba;
    const Device::Pipeline plainPipeline = rgba.makePipeline({.program = rgba.makeProgram({.textures = textures, .samplers = samplers, .label = "plain"}), .colors = targets, .label = "plain"});
    const Device::Pipeline framePipeline = rgba.makePipeline({.program = rgba.makeProgram({.textures = textures, .samplers = samplers, .frames = together, .label = "frame"}), .colors = targets, .label = "frame"});
    const Device::Image colorTarget = rgba.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const Device::Image colorPlain = rgba.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "plain"});
    const Device::Image colorFrame = rgba.importFrame(makeFrame(FrameKind::PixelBuffer, FrameFormat::Rgba8, -1, releases));
    const std::array<Device::ColorAttachment, 1> colorAttachments{{{.image = colorTarget}}};

    rgba.beginPass({.colors = colorAttachments});
    Device::Bindings colorBindings;
    colorBindings.textures[0] = colorFrame;
    colorBindings.textures[1] = colorPlain;
    colorBindings.textures[2] = colorPlain;
    colorBindings.samplers[0] = rgba.makeSampler({});
    rgba.applyPipeline(plainPipeline);
    EXPECT_EQ(test::ContractRule::of([&] { rgba.applyBindings(colorBindings); }), gpu::ContractError::Rule::Bindings);
    rgba.applyPipeline(framePipeline);
    EXPECT_NO_THROW(rgba.applyBindings(colorBindings));
    rgba.endPass();
    rgba.commit();
}

// A compute pass runs between passes, each dispatch needs a compute pipeline and the bindings of its program, a buffer that a dispatch writes is bound there once and gives no indirect dispatch of those bindings its workgroups, and a texture never samples the mip level that a storage image writes.
TEST_F(NullDeviceTest, ChecksTheOrderAndTheHazardsOfDispatches) {
    NullDevice device;
    const std::array<Device::StorageBinding, 2> storage{{{.slot = 0, .stage = Device::Stage::Compute, .size = 16, .writable = true}, {.slot = 1, .stage = Device::Stage::Compute, .size = 16}}};
    const std::array<Device::StorageImageBinding, 1> images{{{.slot = 0}}};
    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0, .stage = Device::Stage::Compute}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0, .stage = Device::Stage::Compute}}};
    const Device::Program program = device.makeProgram({.compute = {.entry = "main"}, .workgroupSize = {8, 8, 1}, .storageBuffers = storage, .storageImages = images, .textures = textures, .samplers = samplers, .label = "compute"});
    const Device::Pipeline pipeline = device.makeComputePipeline({.program = program, .label = "compute"});
    const Device::Buffer written = device.makeBuffer({.size = 64, .usage = {.storage = true, .indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "written"});
    const Device::Buffer read = device.makeBuffer({.size = 64, .usage = {.storage = true, .indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "read"});
    const Device::Image image = device.makeImage({.width = 4, .height = 4, .mipLevels = 2, .kind = Device::ImageKind::Storage, .label = "storage"});
    const Device::Image level = device.makeView({.image = image, .baseMipLevel = 1, .label = "level"});
    const Device::Sampler sampler = device.makeSampler({});

    EXPECT_EQ(test::ContractRule::of([&] { device.dispatch(1, 1, 1); }), ContractError::Rule::PassOrder);
    device.beginComputePass("compute");
    EXPECT_EQ(test::ContractRule::of([&] { device.dispatch(1, 1, 1); }), ContractError::Rule::PipelineState);
    device.applyComputePipeline(pipeline);
    Device::ComputeBindings bindings;
    bindings.storageBuffers = {written, written};
    bindings.storageImages[0] = {.image = image};
    bindings.textures[0] = level;
    bindings.samplers[0] = sampler;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyComputeBindings(bindings); }), ContractError::Rule::Bindings);
    bindings.storageBuffers[1] = read;
    bindings.storageImages[0] = {.image = image, .mipLevel = 1};
    EXPECT_EQ(test::ContractRule::of([&] { device.applyComputeBindings(bindings); }), ContractError::Rule::Bindings);
    bindings.storageImages[0] = {.image = image};
    device.applyComputeBindings(bindings);
    EXPECT_NO_THROW(device.dispatch(1, 1, 1));
    EXPECT_EQ(test::ContractRule::of([&] { device.dispatch(-1, 1, 1); }), ContractError::Rule::Dispatch);
    EXPECT_EQ(test::ContractRule::of([&] { device.dispatchIndirect(written, 0); }), ContractError::Rule::Dispatch);
    EXPECT_EQ(test::ContractRule::of([&] { device.dispatchIndirect(read, 56); }), ContractError::Rule::Dispatch);
    EXPECT_NO_THROW(device.dispatchIndirect(read, 0));
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({}); }), ContractError::Rule::PassOrder);
    device.endComputePass();
    device.commit();
}

// A dispatch waits only for the writes before it of what it reads or writes and for the reads before it of what it writes, and a compute pass makes its writes visible to every read that the usages of what it wrote allow as it ends, so a later pass that reads them needs no barrier.
TEST_F(NullDeviceTest, RecordsTheBarriersThatTheStatesOfBuffersAsk) {
    NullDevice device;
    const std::array<Device::StorageBinding, 2> storage{{{.slot = 0, .stage = Device::Stage::Compute, .size = 16, .writable = true}, {.slot = 1, .stage = Device::Stage::Compute, .size = 16}}};
    const Device::Program program = device.makeProgram({.compute = {.entry = "main"}, .workgroupSize = {8, 1, 1}, .storageBuffers = storage, .label = "compute"});
    const Device::Pipeline pipeline = device.makeComputePipeline({.program = program, .label = "compute"});
    const Device::BufferUsage usage{.vertex = true, .storage = true};
    const Device::Buffer first = device.makeBuffer({.size = 64, .usage = usage, .update = Device::BufferUpdate::Dynamic, .label = "first"});
    const Device::Buffer second = device.makeBuffer({.size = 64, .usage = usage, .update = Device::BufferUpdate::Dynamic, .label = "second"});
    Device::ComputeBindings bindings;

    device.beginComputePass("write first");
    device.applyComputePipeline(pipeline);
    bindings.storageBuffers = {first, second};
    device.applyComputeBindings(bindings);
    device.dispatch(1, 1, 1);
    device.dispatch(1, 1, 1);
    device.endComputePass();

    device.beginComputePass("write second");
    device.applyComputePipeline(pipeline);
    bindings.storageBuffers = {second, first};
    device.applyComputeBindings(bindings);
    device.dispatch(1, 1, 1);
    device.endComputePass();
    device.commit();

    const Accesses written = Accesses::of(Accesses::Kind::ComputeWrite);
    const Accesses read = Accesses::of(Accesses::Kind::ComputeRead);
    const std::vector<NullDevice::BarrierRecord>& barriers = device.getLastFrame().barriers;
    ASSERT_EQ(barriers.size(), 4U);
    EXPECT_EQ(barriers[0].resource, "first");
    EXPECT_EQ(barriers[0].before, written);
    EXPECT_EQ(barriers[0].after, written);
    EXPECT_EQ(barriers[1].resource, "first");
    EXPECT_EQ(barriers[1].before, written);
    EXPECT_EQ(barriers[1].after, Accesses::readsOf(usage));
    EXPECT_EQ(barriers[2].resource, "second");
    EXPECT_EQ(barriers[2].before, read);
    EXPECT_EQ(barriers[2].after, written);
    EXPECT_EQ(barriers[3].resource, "second");
    EXPECT_EQ(barriers[3].before, written);
    EXPECT_EQ(barriers[3].after, Accesses::readsOf(usage));
}

// A call that would race with the GPU names its hazard with the label of the pass that is open and the label of the buffer or image it reaches.
TEST_F(NullDeviceTest, NamesThePassAndTheResourceOfEachHazard) {
    NullDevice device;
    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    const std::array<Device::VertexBufferLayout, 1> layouts{{{.stride = 16}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Program textured = device.makeProgram({.textures = textures, .samplers = samplers, .label = "textured"});
    const Device::Pipeline pipeline = device.makePipeline({.program = textured, .buffers = layouts, .colors = targets, .label = "textured"});
    const Device::Image color = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "color"});
    const Device::Buffer vertices = device.makeBuffer({.size = 64, .usage = {.vertex = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "vertices"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = color}}};
    const std::array<Device::ColorAttachment, 2> twice{{{.image = color}, {.image = color}}};
    const Device::Image dynamic = makeDynamic(device);

    const std::optional<ContractError> duplicated = test::ContractRule::caught([&] { device.beginPass({.colors = twice, .label = "twice"}); });
    ASSERT_TRUE(duplicated.has_value());
    EXPECT_EQ(duplicated->getRule(), ContractError::Rule::PassAttachments);
    EXPECT_EQ(duplicated->getHazard(), ContractError::Hazard::WriteAfterWrite);
    EXPECT_EQ(duplicated->getPass(), "twice");
    EXPECT_EQ(duplicated->getResource(), "color");

    device.writeBuffer(vertices, 0, pixels);
    device.beginPass({.colors = colors, .label = "scene"});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    bindings.textures[0] = color;
    bindings.samplers[0] = device.makeSampler({});
    const std::optional<ContractError> sampled = test::ContractRule::caught([&] { device.applyBindings(bindings); });
    ASSERT_TRUE(sampled.has_value());
    EXPECT_EQ(sampled->getHazard(), ContractError::Hazard::SampledAttachment);
    EXPECT_EQ(sampled->getPass(), "scene");
    EXPECT_EQ(sampled->getResource(), "color");

    bindings.textures[0] = dynamic;
    device.applyBindings(bindings);
    const std::optional<ContractError> outside = test::ContractRule::caught([&] { device.draw(0, 5, 1); });
    ASSERT_TRUE(outside.has_value());
    EXPECT_EQ(outside->getRule(), ContractError::Rule::Draw);
    EXPECT_EQ(outside->getHazard(), ContractError::Hazard::OutOfBounds);
    EXPECT_EQ(outside->getPass(), "scene");
    EXPECT_EQ(outside->getResource(), "vertices");
    device.endPass();

    const std::optional<ContractError> early = test::ContractRule::caught([&] { static_cast<void>(device.readBuffer(vertices, 0, 16)); });
    ASSERT_TRUE(early.has_value());
    EXPECT_EQ(early->getRule(), ContractError::Rule::Readback);
    EXPECT_EQ(early->getHazard(), ContractError::Hazard::ReadAfterWrite);
    EXPECT_TRUE(early->getPass().empty());
    EXPECT_EQ(early->getResource(), "vertices");
    device.commit();
    EXPECT_NO_THROW(static_cast<void>(device.readBuffer(vertices, 0, 16)));
}

// The image that a multisampled attachment resolves into takes the pixels of the pass as it ends, so a draw of that pass never samples it.
TEST_F(NullDeviceTest, SamplesNoImageThatThePassResolvesInto) {
    NullDevice device;
    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.textures = textures, .samplers = samplers, .label = "textured"}), .colors = targets, .sampleCount = 4, .label = "textured"});
    const Device::Image samples = device.makeImage({.width = 2, .height = 2, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "samples"});
    const Device::Image resolved = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "resolved"});
    const Device::Image other = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "other"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = samples, .resolve = resolved}}};

    device.beginPass({.colors = colors});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.textures[0] = resolved;
    bindings.samplers[0] = device.makeSampler({});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyBindings(bindings)); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[0] = other;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    device.endPass();
    device.commit();
}

// A pass that draws depth samples no depth that it writes, such as a view of a render target whose material reads the depth of the same target, while the depth of another target stays readable.
TEST_F(NullDeviceTest, SamplesNoDepthThatThePassDrawsInto) {
    NullDevice device;
    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0, .sampleType = Device::SampleType::Depth}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0, .type = Device::SamplerType::Comparison}}};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.textures = textures, .samplers = samplers, .label = "depth"}), .depthStencil = {.format = Device::PixelFormat::Depth32Float}, .label = "depth"});
    const Device::Image depth = device.makeImage({.width = 2, .height = 2, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    const Device::Image other = device.makeImage({.width = 2, .height = 2, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "other"});

    device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = depth}});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.textures[0] = depth;
    bindings.samplers[0] = device.makeSampler({.compare = Device::CompareFunction::Less});
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[0] = other;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    device.endPass();
    device.commit();
}

// A multisampled texture slot is flat and reads unfilterable floats or integers on a device with multisampled textures, and it takes a multisampled color image whose format and count the device reads, while a slot of one sample takes none.
TEST_F(NullDeviceTest, ReadsTheSamplesOfMultisampledImagesThroughMultisampledSlots) {
    NullDevice device;
    const std::array<Device::TextureBinding, 1> filtered{{{.slot = 0, .multisampled = true}}};
    const std::array<Device::TextureBinding, 1> layered{{{.slot = 0, .type = Device::TextureType::Array, .sampleType = Device::SampleType::UnfilterableFloat, .multisampled = true}}};
    const std::array<Device::TextureBinding, 1> textures{{{.slot = 0, .sampleType = Device::SampleType::UnfilterableFloat, .multisampled = true}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0, .type = Device::SamplerType::NonFiltering}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.textures = filtered, .samplers = samplers, .label = "filtered"})); }), gpu::ContractError::Rule::Program);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.textures = layered, .samplers = samplers, .label = "layered"})); }), gpu::ContractError::Rule::Program);

    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.textures = textures, .samplers = samplers, .label = "samples"}), .colors = targets, .label = "samples"});
    const Device::Image samples = device.makeImage({.width = 2, .height = 2, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "samples"});
    const Device::Image depth = device.makeImage({.width = 2, .height = 2, .sampleCount = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    const Device::Image flat = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "flat"});
    const Device::Image target = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};

    device.beginPass({.colors = colors});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.samplers[0] = device.makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    bindings.textures[0] = samples;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    bindings.textures[0] = depth;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[0] = flat;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    device.endPass();
    device.commit();

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.multisampledTextures = false;
    NullDevice limited(Language::None, capabilities);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(limited.makeProgram({.textures = textures, .samplers = samplers, .label = "samples"})); }), gpu::ContractError::Rule::Program);
}

// A sampler takes anisotropy only within the device and with linear filters, levels of detail in order, a bias only within the device and a border color only on a device that reads one.
TEST_F(NullDeviceTest, ChecksSamplersAgainstTheCapabilities) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.maxAnisotropy = 8;
    capabilities.maxLodBias = 0.0F;
    capabilities.borderColors = false;
    NullDevice device(Language::None, capabilities);

    EXPECT_NO_THROW(static_cast<void>(device.makeSampler({.mipmap = Device::Filter::Linear, .maxAnisotropy = 8, .label = "anisotropic"})));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeSampler({.mipmap = Device::Filter::Linear, .maxAnisotropy = 16})); }), gpu::ContractError::Rule::Sampler);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeSampler({.maxAnisotropy = 2})); }), gpu::ContractError::Rule::Sampler);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeSampler({.minLod = 3.0F, .maxLod = 2.0F})); }), gpu::ContractError::Rule::Sampler);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeSampler({.lodBias = 0.5F})); }), gpu::ContractError::Rule::Sampler);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeSampler({.wrapW = Device::Wrap::ClampToBorder})); }), gpu::ContractError::Rule::Sampler);

    NullDevice full;
    EXPECT_NO_THROW(static_cast<void>(full.makeSampler({.wrapU = Device::Wrap::ClampToBorder, .lodBias = -2.0F, .borderColor = Device::BorderColor::OpaqueWhite, .label = "border"})));
}

// A block compressed format makes only textures whose sides hold whole blocks and whose levels hold their rows of blocks, never an attachment or a volume, only on a device that samples it, and as a dynamic image only where the device copies blocks into it.
TEST_F(NullDeviceTest, MakesCompressedTexturesOfWholeBlocks) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.getFormat(Device::PixelFormat::Astc6x6).sample = false;
    capabilities.getFormat(Device::PixelFormat::Bc5).blockCopies = false;
    NullDevice device(Language::None, capabilities);

    // A level of 8 by 8 pixels holds four blocks of BC7, and its second level of 4 by 4 pixels one block.
    const std::vector<std::byte> large(64);
    const std::vector<std::byte> small(16);
    const std::array<std::span<const std::byte>, 2> levels{large, small};
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.width = 8, .height = 8, .mipLevels = 2, .format = Device::PixelFormat::Bc7, .levels = levels, .label = "blocks"})));

    // The levels of an image of ASTC 5x4 round up to whole blocks, down to one block for the levels smaller than a block.
    const std::vector<std::byte> astc(4 * 16);
    const std::vector<std::byte> block(16);
    const std::array<std::span<const std::byte>, 3> astcLevels{astc, block, block};
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.width = 10, .height = 8, .mipLevels = 3, .format = Device::PixelFormat::Astc5x4, .levels = astcLevels, .label = "astc"})));

    const std::array<std::span<const std::byte>, 1> one{small};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 6, .height = 4, .format = Device::PixelFormat::Bc1, .levels = one, .label = "partial"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Bc7, .kind = Device::ImageKind::RenderTarget, .label = "target"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Bc5, .kind = Device::ImageKind::Dynamic, .label = "dynamic"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Volume, .width = 4, .height = 4, .format = Device::PixelFormat::Bc7, .levels = one, .label = "volume"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Bc1, .levels = one, .label = "short"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 6, .height = 6, .format = Device::PixelFormat::Astc6x6, .levels = one, .label = "unsupported"})); }), gpu::ContractError::Rule::Image);
    EXPECT_FALSE(device.getCapabilities().getFormat(Device::PixelFormat::Bc7).render);
    EXPECT_EQ(device.getCapabilities().getFormat(Device::PixelFormat::Bc7).sampleCounts, 0);
}

// A slot that filters takes only images of the formats the device filters, and a sampler slot that does not filter takes no sampler with a linear filter, as WebGPU requires.
TEST_F(NullDeviceTest, FiltersOnlyTheFormatsTheDeviceFilters) {
    NullDevice device;
    EXPECT_FALSE(device.getCapabilities().getFormat(Device::PixelFormat::R32Float).filter);
    const std::array<Device::TextureBinding, 1> filtered{{{.slot = 0}}};
    const std::array<Device::TextureBinding, 1> unfiltered{{{.slot = 0, .sampleType = Device::SampleType::UnfilterableFloat}}};
    const std::array<Device::SamplerBinding, 1> filtering{{{.slot = 0}}};
    const std::array<Device::SamplerBinding, 1> nonFiltering{{{.slot = 0, .type = Device::SamplerType::NonFiltering}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline filters = device.makePipeline({.program = device.makeProgram({.textures = filtered, .samplers = filtering, .label = "filters"}), .colors = targets, .label = "filters"});
    const Device::Pipeline reads = device.makePipeline({.program = device.makeProgram({.textures = unfiltered, .samplers = nonFiltering, .label = "reads"}), .colors = targets, .label = "reads"});
    const Device::Image floats = device.makeImage({.width = 2, .height = 2, .format = Device::PixelFormat::R32Float, .kind = Device::ImageKind::RenderTarget, .label = "floats"});
    const Device::Image target = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const Device::Sampler linear = device.makeSampler({});
    const Device::Sampler nearest = device.makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};

    device.beginPass({.colors = colors});
    Device::Bindings bindings;
    bindings.textures[0] = floats;
    bindings.samplers[0] = linear;
    device.applyPipeline(filters);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyBindings(bindings)); }), gpu::ContractError::Rule::Bindings);
    device.applyPipeline(reads);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.applyBindings(bindings)); }), gpu::ContractError::Rule::Bindings);
    bindings.samplers[0] = nearest;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    device.endPass();
    device.commit();
}

// An indirect draw reads whole records of arguments inside a buffer of the usage `indirect` that is no stream, and a count from such a buffer only on a device that reads one, in a pass of one view and with its indices from the start of their buffer.
TEST_F(NullDeviceTest, DrawsTheIndirectRecordsThatLieInsideTheirBuffers) {
    NullDevice device;
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Program program = device.makeProgram({.label = "empty"});
    const Device::Pipeline plain = device.makePipeline({.program = program, .colors = targets, .swapchain = true, .label = "plain"});
    const Device::Pipeline indexed = device.makePipeline({.program = program, .indexType = Device::IndexType::Uint16, .colors = targets, .swapchain = true, .label = "indexed"});
    const Device::Buffer arguments = device.makeBuffer({.size = 64, .usage = {.indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "arguments"});
    const Device::Buffer count = device.makeBuffer({.size = 4, .usage = {.indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "count"});
    const Device::Buffer streamed = device.makeBuffer({.size = 64, .usage = {.indirect = true}, .update = Device::BufferUpdate::Stream, .label = "streamed"});
    const Device::Buffer indices = device.makeBuffer({.size = 12, .usage = {.index = true}, .update = Device::BufferUpdate::Dynamic, .label = "indices"});
    const auto refuses = [&device](const Device::IndirectDraws& draws) { return test::ContractRule::of([&] { device.drawIndirect(draws); }) == gpu::ContractError::Rule::Draw; };

    device.beginPass({.label = "scene"});
    device.applyPipeline(plain);
    EXPECT_NO_THROW(device.drawIndirect({.arguments = arguments, .count = 4}));
    EXPECT_NO_THROW(device.drawIndirect({.arguments = arguments, .offset = 32, .count = 2}));
    EXPECT_NO_THROW(device.drawIndirect({.arguments = arguments, .count = 4, .countBuffer = count}));
    EXPECT_TRUE(refuses({.arguments = arguments, .offset = 2}));
    EXPECT_TRUE(refuses({.arguments = arguments, .count = 2, .stride = 8}));
    EXPECT_TRUE(refuses({.arguments = arguments, .count = 2, .stride = 18}));
    EXPECT_TRUE(refuses({.arguments = arguments, .count = -1}));
    EXPECT_TRUE(refuses({.arguments = streamed}));
    EXPECT_TRUE(refuses({.arguments = indices}));
    EXPECT_TRUE(refuses({.arguments = arguments, .countBuffer = streamed}));

    const std::optional<ContractError> past = test::ContractRule::caught([&] { device.drawIndirect({.arguments = arguments, .offset = 16, .count = 4}); });
    ASSERT_TRUE(past.has_value());
    EXPECT_EQ(past->getRule(), ContractError::Rule::Draw);
    EXPECT_EQ(past->getHazard(), ContractError::Hazard::OutOfBounds);
    EXPECT_EQ(past->getPass(), "scene");
    EXPECT_EQ(past->getResource(), "arguments");
    const std::optional<ContractError> pastCount = test::ContractRule::caught([&] { device.drawIndirect({.arguments = arguments, .countBuffer = count, .countOffset = 4}); });
    ASSERT_TRUE(pastCount.has_value());
    EXPECT_EQ(pastCount->getHazard(), ContractError::Hazard::OutOfBounds);
    EXPECT_EQ(pastCount->getResource(), "count");

    device.applyPipeline(indexed);
    Device::Bindings bindings;
    bindings.indexBuffer = indices;
    bindings.indexOffset = 2;
    device.applyBindings(bindings);
    EXPECT_TRUE(refuses({.arguments = arguments}));
    bindings.indexOffset = 0;
    device.applyBindings(bindings);
    EXPECT_NO_THROW(device.drawIndirect({.arguments = arguments, .count = 3}));
    EXPECT_TRUE(refuses({.arguments = arguments, .count = 4}));
    device.endPass();

    const Device::Image layers = device.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 2, .kind = Device::ImageKind::RenderTarget, .label = "layers"});
    const std::array<Device::ColorAttachment, 1> both{{{.image = layers}}};
    device.beginPass({.colors = both, .views = Device::kMultiviewViews});
    device.applyPipeline(device.makePipeline({.program = device.makeProgram({.views = Device::kMultiviewViews, .label = "views"}), .colors = targets, .label = "views"}));
    EXPECT_TRUE(refuses({.arguments = arguments}));
    device.endPass();
    device.commit();
    EXPECT_EQ(device.getLastFrame().passes[0].draws, 4);
    EXPECT_EQ(device.getLastFrame().passes[0].indirectDraws, 4);

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.indirectDrawCount = false;
    NullDevice uncounted(Language::None, capabilities);
    const Device::Buffer records = uncounted.makeBuffer({.size = 16, .usage = {.indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "records"});
    uncounted.beginPass({});
    uncounted.applyPipeline(uncounted.makePipeline({.program = uncounted.makeProgram({.label = "empty"}), .colors = targets, .swapchain = true, .label = "plain"}));
    EXPECT_NO_THROW(uncounted.drawIndirect({.arguments = records}));
    EXPECT_EQ(test::ContractRule::of([&] { uncounted.drawIndirect({.arguments = records, .countBuffer = records}); }), gpu::ContractError::Rule::Draw);
    uncounted.endPass();
    uncounted.commit();
}

// A bundle records pipelines, bindings without stream buffers and draws once outside a pass, and every pass of its attachments runs them as if it made them, which leaves the pass without a pipeline.
TEST_F(NullDeviceTest, RunsTheDrawsOfABundleInEveryPassOfItsAttachments) {
    NullDevice device;
    const std::array<Device::BlockBinding, 1> blocks{{{.slot = 0, .stages = {.vertex = true}, .size = 32}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.blocks = blocks, .label = "tinted"}), .colors = targets, .swapchain = true, .label = "tinted"});
    const Device::Buffer uniforms = device.makeBuffer({.size = 256, .usage = {.uniform = true}, .update = Device::BufferUpdate::Dynamic, .label = "uniforms"});
    const Device::Buffer streamed = device.makeBuffer({.size = 256, .usage = {.uniform = true}, .update = Device::BufferUpdate::Stream, .label = "streamed"});
    const Device::Buffer arguments = device.makeBuffer({.size = 16, .usage = {.indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "arguments"});
    const std::array<std::byte, 32> values{};
    Device::Bindings bindings;
    bindings.uniformBuffers[0] = {.buffer = uniforms};
    Device::Bindings streaming;
    streaming.uniformBuffers[0] = {.buffer = streamed};

    device.beginBundle({.swapchain = true, .label = "static"});
    device.applyPipeline(pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(streaming); }), gpu::ContractError::Rule::Bundle);
    device.applyBindings(bindings);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyUniforms(0, values); }), gpu::ContractError::Rule::Bundle);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyViewport({.width = 8.0F, .height = 8.0F}); }), gpu::ContractError::Rule::Bundle);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyStencilReference(1); }), gpu::ContractError::Rule::Bundle);
    EXPECT_EQ(test::ContractRule::of([&] { device.pushDebugGroup("static"); }), gpu::ContractError::Rule::Bundle);
    device.draw(0, 6, 2);
    device.drawIndirect({.arguments = arguments});
    EXPECT_EQ(test::ContractRule::of([&] { device.endPass(); }), gpu::ContractError::Rule::PassOrder);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({}); }), gpu::ContractError::Rule::PassOrder);
    const Device::Bundle bundle = device.endBundle();

    for (int frame = 0; frame < 2; ++frame) {
        device.beginPass({});
        device.runBundle(bundle);
        EXPECT_EQ(test::ContractRule::of([&] { device.draw(0, 3, 1); }), gpu::ContractError::Rule::PipelineState);
        device.runBundle(bundle);
        device.endPass();
        device.commit();

        const NullDevice::PassRecord& pass = device.getLastFrame().passes[0];
        EXPECT_EQ(pass.bundles, 2);
        EXPECT_EQ(pass.draws, 4);
        EXPECT_EQ(pass.indirectDraws, 2);
        EXPECT_EQ(pass.instances, 4);
    }

    const Device::Image target = device.makeImage({.width = 8, .height = 8, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
    device.beginPass({.colors = colors});
    EXPECT_EQ(test::ContractRule::of([&] { device.runBundle(bundle); }), gpu::ContractError::Rule::PassAttachments);
    device.endPass();

    const std::array<Device::PixelFormat, 1> depth{Device::PixelFormat::Depth32Float};
    EXPECT_EQ(test::ContractRule::of([&] { device.beginBundle({.label = "empty"}); }), gpu::ContractError::Rule::Bundle);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginBundle({.colors = depth, .label = "depth"}); }), gpu::ContractError::Rule::Bundle);

    device.destroy(pipeline);
    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { device.runBundle(bundle); }), gpu::ContractError::Rule::MissingObject);
    device.endPass();
    device.commit();
    device.destroy(bundle);
}

// A frame writes each part of a dynamic buffer once, at an offset that is a multiple of four, and before a pass binds it, and an indexed draw reads only the indices its buffer holds.
TEST_F(NullDeviceTest, WritesBuffersBeforeTheirPassesAndDrawsWithinTheirIndices) {
    NullDevice device;
    const Device::Buffer vertices = device.makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Stream, .label = "vertices"});
    const Device::Buffer indices = device.makeBuffer({.size = 12, .usage = {.index = true}, .update = Device::BufferUpdate::Stream, .label = "indices"});
    device.writeBuffer(vertices, 0, pixels);
    device.writeBuffer(vertices, 16, pixels);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeBuffer(vertices, 8, pixels)); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeBuffer(vertices, 34, std::span<const std::byte>(pixels).first(4))); }), gpu::ContractError::Rule::BufferWrite);

    const Device::Program program = device.makeProgram({.label = "empty"});
    const std::array<Device::VertexBufferLayout, 1> layouts{{{.stride = 8}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .buffers = layouts, .indexType = Device::IndexType::Uint16, .colors = targets, .swapchain = true, .label = "indexed"});
    device.beginPass({});
    device.applyPipeline(pipeline);
    Device::Bindings bindings;
    bindings.vertexBuffers[0] = vertices;
    bindings.indexBuffer = indices;
    bindings.indexOffset = 1;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.indexOffset = 2;
    bindings.vertexOffsets[0] = 2;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.vertexOffsets[0] = 0;
    device.applyBindings(bindings);
    EXPECT_NO_THROW(device.draw(0, 5, 1));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.draw(1, 5, 1)); }), gpu::ContractError::Rule::Draw);
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeBuffer(vertices, 32, pixels)); }), gpu::ContractError::Rule::BufferWrite);
    device.commit();
    EXPECT_NO_THROW(device.writeBuffer(vertices, 0, pixels));
}

// A buffer has a size and a usage that the device has, a uniform buffer and an index buffer serve no other draw, an immutable buffer comes with its data and takes no copy, and a stream buffer is no copy source or destination.
TEST_F(NullDeviceTest, ChecksTheUsagesAndTheUpdateOfBuffers) {
    NullDevice device;
    const auto refuses = [&device](const Device::BufferDesc& desc) { return test::ContractRule::of([&] { static_cast<void>(device.makeBuffer(desc)); }) == gpu::ContractError::Rule::Buffer; };
    EXPECT_TRUE(refuses({.size = 0, .usage = {.vertex = true}, .update = Device::BufferUpdate::Dynamic, .label = "empty"}));
    EXPECT_TRUE(refuses({.size = 64, .update = Device::BufferUpdate::Dynamic, .label = "unused"}));
    EXPECT_TRUE(refuses({.size = 64, .usage = {.vertex = true, .uniform = true}, .update = Device::BufferUpdate::Dynamic, .label = "uniform vertices"}));
    EXPECT_TRUE(refuses({.size = 64, .usage = {.vertex = true, .index = true}, .update = Device::BufferUpdate::Dynamic, .label = "indexed vertices"}));
    EXPECT_TRUE(refuses({.size = 64, .usage = {.vertex = true}, .label = "empty immutable"}));
    EXPECT_TRUE(refuses({.data = pixels, .usage = {.copyDestination = true}, .label = "copied immutable"}));
    EXPECT_TRUE(refuses({.size = 64, .usage = {.vertex = true, .copySource = true}, .update = Device::BufferUpdate::Stream, .label = "copied stream"}));
    EXPECT_TRUE(refuses({.size = 64, .usage = {.storage = true}, .update = Device::BufferUpdate::Stream, .label = "storage stream"}));
    EXPECT_TRUE(refuses({.size = 62, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "storage of half words"}));
    EXPECT_TRUE(refuses({.size = NullDevice::getDefaultCapabilities().maxStorageBufferSize + 4, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "storage past the largest"}));
    EXPECT_TRUE(refuses({.size = NullDevice::getDefaultCapabilities().maxBufferSize + 1, .usage = {.vertex = true}, .update = Device::BufferUpdate::Dynamic, .label = "vertices past the largest"}));
    EXPECT_NO_THROW(static_cast<void>(device.makeBuffer({.size = 64, .usage = {.storage = true, .indirect = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "storage"})));

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.maxVertexStorageBuffers = 0;
    capabilities.maxFragmentStorageBuffers = 0;
    capabilities.compute = false;
    capabilities.indirectBuffers = false;
    NullDevice limited(Language::None, capabilities);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(limited.makeBuffer({.size = 64, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "storage"})); }), gpu::ContractError::Rule::Buffer);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(limited.makeBuffer({.size = 64, .usage = {.indirect = true}, .update = Device::BufferUpdate::Dynamic, .label = "indirect"})); }), gpu::ContractError::Rule::Buffer);
}

// A dynamic buffer takes writes of whole words between passes as often as the frame needs, and copies and readbacks reach whole words inside buffers that are their source and destination.
TEST_F(NullDeviceTest, WritesCopiesAndReadsDynamicBuffersInWholeWords) {
    NullDevice device;
    const Device::Buffer source = device.makeBuffer({.data = pixels, .usage = {.copySource = true}, .label = "source"});
    const Device::Buffer dynamic = device.makeBuffer({.size = 64, .usage = {.vertex = true, .copySource = true, .copyDestination = true}, .update = Device::BufferUpdate::Dynamic, .label = "dynamic"});
    const auto bytes = std::span<const std::byte>(pixels);
    device.writeBuffer(dynamic, 0, bytes);
    device.writeBuffer(dynamic, 0, bytes);
    EXPECT_EQ(test::ContractRule::of([&] { device.writeBuffer(dynamic, 4, bytes.first(6)); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { device.writeBuffer(source, 0, bytes); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { device.writeBuffer(dynamic, 56, bytes); }), gpu::ContractError::Rule::BufferWrite);

    device.copyBuffer(source, 4, dynamic, 48, 12);
    EXPECT_EQ(test::ContractRule::of([&] { device.copyBuffer(source, 2, dynamic, 0, 4); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { device.copyBuffer(source, 0, dynamic, 56, 16); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { device.copyBuffer(dynamic, 0, source, 0, 4); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { device.copyBuffer(dynamic, 0, dynamic, 32, 4); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readBuffer(dynamic, 60, 8)); }), gpu::ContractError::Rule::Readback);

    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { device.writeBuffer(dynamic, 0, bytes); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { device.copyBuffer(source, 0, dynamic, 0, 4); }), gpu::ContractError::Rule::BufferWrite);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readBuffer(dynamic, 0, 4)); }), gpu::ContractError::Rule::Readback);
    device.endPass();
    device.commit();
    EXPECT_EQ(device.getLastFrame().bufferWrites, 2);
    EXPECT_EQ(device.getLastFrame().bufferCopies, 1);

    const std::unique_ptr<Device::Readback> copy = device.readBuffer(dynamic, 8, 16);
    EXPECT_FALSE(copy->poll().has_value());
    EXPECT_EQ(copy->poll(), std::vector<std::uint8_t>(16, 0));
}

// A copy of blocks reads whole rows of 256 bytes from an aligned offset of a storage buffer that is a copy source and fills a whole mip level and layer of a dynamic compressed image between passes, whose blocks no other write reaches.
TEST_F(NullDeviceTest, CopiesBlocksIntoWholeLevelsOfDynamicCompressedImages) {
    NullDevice device;
    const Device::Buffer blocks = device.makeBuffer({.size = 1536, .usage = {.storage = true, .copySource = true}, .update = Device::BufferUpdate::Dynamic, .label = "blocks"});
    const Device::Buffer unread = device.makeBuffer({.size = 1536, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "unread"});
    const Device::Buffer unwritten = device.makeBuffer({.size = 1536, .usage = {.copySource = true, .copyDestination = true}, .update = Device::BufferUpdate::Dynamic, .label = "unwritten"});
    const Device::Image image = device.makeImage({.type = Device::TextureType::Array, .width = 16, .height = 16, .layers = 2, .mipLevels = 5, .format = Device::PixelFormat::Bc7, .kind = Device::ImageKind::Dynamic, .label = "image"});
    const Device::Image plain = device.makeImage({.width = 16, .height = 16, .kind = Device::ImageKind::Dynamic, .label = "plain"});
    const std::vector<std::byte> texture(16);
    const std::array<std::span<const std::byte>, 1> levels{texture};
    const Device::Image fixed = device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Bc7, .levels = levels, .label = "fixed"});
    const auto copy = [&device](Device::Buffer source, std::size_t offset, Device::Image destination, int mipLevel, int layer) { return test::ContractRule::of([&] { device.copyBlocks(source, offset, destination, mipLevel, layer); }); };

    // The first level takes four rows of blocks, so it fits from the offsets 0 and 512 on, while the smallest one takes a row of 256 bytes for its one block.
    device.copyBlocks(blocks, 512, image, 0, 1);
    device.copyBlocks(blocks, 1024, image, 4, 0);
    EXPECT_EQ(copy(blocks, 1024, image, 0, 0), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(blocks, 256, image, 4, 0), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(blocks, 0, image, 5, 0), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(blocks, 0, image, 0, 2), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(unread, 0, image, 0, 0), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(unwritten, 0, image, 0, 0), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(blocks, 0, plain, 0, 0), gpu::ContractError::Rule::ImageWrite);
    EXPECT_EQ(copy(blocks, 0, fixed, 0, 0), gpu::ContractError::Rule::ImageWrite);

    const std::vector<std::byte> whole(256);
    const std::array<Device::ImageWrite, 1> writes{{{.image = image, .region = {.width = 16, .height = 16}, .pixels = whole}}};
    EXPECT_EQ(test::ContractRule::of([&] { device.writeImages(writes); }), gpu::ContractError::Rule::ImageWrite);

    device.beginPass({});
    EXPECT_EQ(copy(blocks, 0, image, 0, 0), gpu::ContractError::Rule::ImageWrite);
    device.endPass();
    device.commit();
    EXPECT_EQ(device.getLastFrame().blockCopies, 2);
}

// A sparse image holds memory only for the tiles that a batch bound, within its pool, and takes pixels only there, whole tiles at a time.
TEST_F(NullDeviceTest, GivesASparseImageTheTilesOfItsPoolThatABatchBinds) {
    using Rule = gpu::ContractError::Rule;
    NullDevice device;
    const Device::TilePool pool = device.makeTilePool({.tiles = 3, .label = "tiles"});
    const Device::ImageDesc desc{.width = 1024, .height = 512, .mipLevels = 11, .format = Device::PixelFormat::Bc7, .kind = Device::ImageKind::Sparse, .tilePool = pool, .label = "ground"};
    EXPECT_EQ(device.getTileLayout(desc), (Device::TileLayout{.tileWidth = 256, .tileHeight = 256, .tailLevel = 2, .tailTiles = 1}));

    const Device::Image image = device.makeImage(desc);
    const Device::Image flat = device.makeImage({.width = 256, .height = 256, .kind = Device::ImageKind::Dynamic, .label = "flat"});
    // clang-format off
    const auto bind = [&device](Device::TileBinding binding) {
        return test::ContractRule::of([&] { device.bindTiles({&binding, 1}); });
    };
    const auto write = [&device, image](int mipLevel, Device::Region region) {
        const std::vector<std::byte> pixels(static_cast<std::size_t>(region.width) * static_cast<std::size_t>(region.height));
        const Device::ImageWrite tile{.image = image, .mipLevel = mipLevel, .region = region, .pixels = pixels};
        return test::ContractRule::of([&] { device.writeImages({&tile, 1}); });
    };
    // clang-format on

    // The level 0 has four columns and two rows of tiles, and the levels from 2 on lie in the tail, which its first level binds.
    EXPECT_EQ(bind({.image = image, .mipLevel = 2}), std::nullopt);
    EXPECT_EQ(bind({.image = image, .x = 3, .y = 1}), std::nullopt);
    EXPECT_EQ(bind({.image = image, .mipLevel = 1, .x = 1}), std::nullopt);
    EXPECT_EQ(device.getBoundTiles(pool), 3);
    EXPECT_EQ(bind({.image = image}), Rule::Tiles) << "The pool has no tile left.";
    EXPECT_EQ(bind({.image = image, .mipLevel = 1, .x = 1, .bound = false}), std::nullopt);
    EXPECT_EQ(bind({.image = image, .mipLevel = 1, .x = 1, .bound = false}), Rule::Tiles) << "The tile holds no memory.";
    for (const Device::TileBinding wrong : std::array<Device::TileBinding, 6>{{{.image = image, .x = 3, .y = 1}, {.image = image, .x = 4}, {.image = image, .y = -1}, {.image = image, .mipLevel = 3}, {.image = image, .mipLevel = 2, .x = 1}, {.image = flat}}}) {
        EXPECT_EQ(bind(wrong), Rule::Tiles) << wrong.mipLevel << ", " << wrong.x << ", " << wrong.y;
    }

    EXPECT_EQ(write(0, {.x = 768, .y = 256, .width = 128, .height = 256}), Rule::ImageWrite) << "The region cuts a tile.";
    device.commit();
    EXPECT_EQ(write(0, {.x = 512, .y = 256, .width = 512, .height = 256}), Rule::ImageWrite) << "One of the tiles holds no memory.";
    device.commit();
    EXPECT_EQ(write(0, {.x = 768, .y = 256, .width = 256, .height = 256}), std::nullopt);
    EXPECT_EQ(bind({.image = image}), Rule::Tiles) << "The frame wrote its images.";
    device.commit();
    EXPECT_EQ(write(4, {.width = 64, .height = 32}), std::nullopt);
    device.commit();

    // The pool gets the tiles back with the image, and an image keeps its pool after the pool itself is destroyed.
    EXPECT_EQ(device.getBoundTiles(pool), 2);
    device.destroy(image);
    EXPECT_EQ(device.getBoundTiles(pool), 0);
    const Device::Image last = device.makeImage(desc);
    device.destroy(pool);
    EXPECT_EQ(bind({.image = last}), std::nullopt);
    const Device::Image view = device.makeView({.image = last, .baseMipLevel = 2, .mipLevels = 9});
    device.destroy(last);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeView({.image = view})); }), Rule::MissingObject) << "The views go with the image.";
}

// Every kind of image but a sparse one refuses a pool, and a sparse one is flat, of a format that takes tiles, and has a pool, on a device that has sparse images at all.
TEST_F(NullDeviceTest, MakesSparseImagesOnlyFlatAndWithAPool) {
    using Rule = gpu::ContractError::Rule;
    NullDevice device;
    const Device::TilePool pool = device.makeTilePool({.tiles = 1, .label = "tiles"});
    // clang-format off
    const auto make = [](NullDevice& maker, const Device::ImageDesc& desc) {
        return test::ContractRule::of([&] { static_cast<void>(maker.makeImage(desc)); });
    };
    // clang-format on
    EXPECT_EQ(make(device, {.width = 256, .height = 256, .kind = Device::ImageKind::Sparse}), Rule::Image);
    EXPECT_EQ(make(device, {.width = 256, .height = 256, .kind = Device::ImageKind::Dynamic, .tilePool = pool}), Rule::Image);
    EXPECT_EQ(make(device, {.type = Device::TextureType::Array, .width = 256, .height = 256, .layers = 2, .kind = Device::ImageKind::Sparse, .tilePool = pool}), Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeTilePool({})); }), Rule::Tiles);

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.sparseImages = false;
    NullDevice plain(Language::None, capabilities);
    EXPECT_FALSE(plain.getTileLayout({.width = 256, .height = 256, .kind = Device::ImageKind::Sparse}).isValid());
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(plain.makeTilePool({.tiles = 1})); }), Rule::Tiles);
}

// A uniform block reads a uniform buffer at an aligned offset with room for the block, or bytes of its size at its slot, never both since the pipeline was applied.
TEST_F(NullDeviceTest, FeedsEachUniformBlockFromABufferOrFromItsUniforms) {
    NullDevice device;
    const std::array<Device::BlockBinding, 1> blocks{{{.slot = 1, .stages = {.fragment = true}, .size = 32}}};
    const Device::Program program = device.makeProgram({.blocks = blocks, .label = "tinted"});
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = targets, .swapchain = true, .label = "tinted"});
    const Device::Buffer uniforms = device.makeBuffer({.size = 512, .usage = {.uniform = true}, .update = Device::BufferUpdate::Dynamic, .label = "uniforms"});
    const Device::Buffer vertices = device.makeBuffer({.data = pixels, .usage = {.vertex = true}, .label = "vertices"});
    const std::array<std::byte, 32> values{};

    device.beginPass({});
    device.applyPipeline(pipeline);
    // clang-format off
    const auto bindsAt = [&](Device::Buffer buffer, std::size_t offset) {
        Device::Bindings bindings;
        bindings.uniformBuffers[1] = {.buffer = buffer, .offset = offset};
        return test::ContractRule::of([&] { device.applyBindings(bindings); });
    };
    // clang-format on
    EXPECT_EQ(bindsAt(uniforms, 128), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(bindsAt(uniforms, 512), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(bindsAt(vertices, 0), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(bindsAt(uniforms, 256), std::nullopt);
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    EXPECT_EQ(test::ContractRule::of([&] { device.applyUniforms(1, values); }), gpu::ContractError::Rule::Uniforms);

    device.applyPipeline(pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyUniforms(1, std::span(values).first(16)); }), gpu::ContractError::Rule::Uniforms);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyUniforms(2, values); }), gpu::ContractError::Rule::Uniforms);
    device.applyUniforms(1, values);
    EXPECT_EQ(bindsAt(uniforms, 0), gpu::ContractError::Rule::Uniforms);
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    device.endPass();
    device.commit();

    const std::array<Device::BlockBinding, 1> large{{{.slot = 0, .size = static_cast<std::uint32_t>(NullDevice::kMaxUniformBlockSize + 16)}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.blocks = large, .label = "large"})); }), gpu::ContractError::Rule::Program);
}

// A storage buffer of a program reads a whole buffer of storage that holds the bytes before its array without a size and one record of that array, every stage reads at most the storage buffers of the device, and a program takes storage buffers at slots of the contract, each slot once, with whole words in the elements of their arrays.
TEST_F(NullDeviceTest, BindsWholeStorageBuffersWithinTheLimitsOfEachStage) {
    NullDevice device;
    const std::array<Device::StorageBinding, 2> storage{{{.slot = 0, .stage = Device::Stage::Vertex, .size = 16, .stride = 16}, {.slot = 3, .stage = Device::Stage::Fragment, .stride = 4, .binding = 3}}};
    const Device::Program program = device.makeProgram({.storageBuffers = storage, .label = "stored"});
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = targets, .swapchain = true, .label = "stored"});
    const Device::Buffer records = device.makeBuffer({.size = 64, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "records"});
    const Device::Buffer small = device.makeBuffer({.size = 8, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "small"});
    const Device::Buffer header = device.makeBuffer({.size = 16, .usage = {.storage = true}, .update = Device::BufferUpdate::Dynamic, .label = "header"});
    const Device::Buffer vertices = device.makeBuffer({.data = pixels, .usage = {.vertex = true}, .label = "vertices"});

    device.beginPass({});
    device.applyPipeline(pipeline);
    // clang-format off
    const auto binds = [&](Device::Buffer first, Device::Buffer second) {
        Device::Bindings bindings;
        bindings.storageBuffers[0] = first;
        bindings.storageBuffers[3] = second;
        return test::ContractRule::of([&] { device.applyBindings(bindings); });
    };
    // clang-format on
    EXPECT_EQ(binds({}, records), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(binds(small, records), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(binds(header, records), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(binds(vertices, records), gpu::ContractError::Rule::Bindings);
    EXPECT_EQ(binds(records, small), std::nullopt);
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    device.endPass();
    device.commit();

    const std::array<Device::StorageBinding, 1> outside{{{.slot = static_cast<int>(Device::kMaxStorageBuffers), .size = 16}}};
    const std::array<Device::StorageBinding, 1> halfWords{{{.slot = 0, .stride = 2}}};
    const std::array<Device::StorageBinding, 1> empty{{{.slot = 0}}};
    const std::array<Device::StorageBinding, 2> shared{{{.slot = 1, .size = 16}, {.slot = 1, .stage = Device::Stage::Fragment, .size = 16, .binding = 1}}};
    for (const std::span<const Device::StorageBinding> refused : {std::span<const Device::StorageBinding>(outside), std::span<const Device::StorageBinding>(halfWords), std::span<const Device::StorageBinding>(empty), std::span<const Device::StorageBinding>(shared)}) {
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeProgram({.storageBuffers = refused, .label = "refused"})); }), gpu::ContractError::Rule::Program);
    }

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.maxVertexStorageBuffers = 1;
    NullDevice limited(Language::None, capabilities);
    const std::array<Device::StorageBinding, 2> twoInVertex{{{.slot = 0, .size = 16}, {.slot = 1, .size = 16, .binding = 1}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(limited.makeProgram({.storageBuffers = twoInVertex, .label = "two"})); }), gpu::ContractError::Rule::Program);
    EXPECT_NO_THROW(static_cast<void>(limited.makeProgram({.storageBuffers = std::span(twoInVertex).first(1), .label = "one"})));
}

// A debug group pushed inside a pass closes in that pass, one pushed between passes closes between them, and a frame commits with none open.
TEST_F(NullDeviceTest, BalancesDebugGroupsWithinTheirPasses) {
    NullDevice device;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.popDebugGroup()); }), gpu::ContractError::Rule::DebugGroup);
    device.pushDebugGroup("frame");
    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.popDebugGroup()); }), gpu::ContractError::Rule::DebugGroup);
    device.pushDebugGroup("sprites");
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.endPass()); }), gpu::ContractError::Rule::DebugGroup);
    device.popDebugGroup();
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.commit()); }), gpu::ContractError::Rule::DebugGroup);
    device.popDebugGroup();
    EXPECT_NO_THROW(device.commit());
}

// A native scope stands between passes with the images and buffers it uses, or inside a pass without any, and every call that records waits for its end, which names each use once, while a pass goes on after it without its pipeline.
TEST_F(NullDeviceTest, ChecksTheNativeScopesBetweenAndInsidePasses) {
    NullDevice device;
    const Device::Image target = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const Device::Buffer buffer = device.makeBuffer({.size = 64, .usage = {.vertex = true}, .update = Device::BufferUpdate::Dynamic, .label = "vertices"});
    const Device::NativeImage native = device.getNativeImage(target);
    EXPECT_EQ(native.handle, target.id);
    EXPECT_EQ(native.format, static_cast<std::uint32_t>(Device::PixelFormat::Rgba8));
    EXPECT_EQ(device.getNativeBuffer(buffer).handle, buffer.id);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.getNativeImage(Device::Image{target.id + 1000})); }), gpu::ContractError::Rule::MissingObject);

    const std::array<Device::NativeUse, 2> uses{{{.image = target}, {.buffer = buffer}}};
    const std::array<Device::NativeUse, 2> twice{{{.image = target}, {.image = target}}};
    const std::array<Device::NativeUse, 1> neither{{{}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginNativeScope(twice)); }), gpu::ContractError::Rule::NativeScope);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginNativeScope(neither)); }), gpu::ContractError::Rule::NativeScope);
    EXPECT_EQ(test::ContractRule::of([&] { device.endNativeScope({}); }), gpu::ContractError::Rule::NativeScope);

    static_cast<void>(device.beginNativeScope(uses));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginNativeScope({})); }), gpu::ContractError::Rule::NativeScope);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({}); }), gpu::ContractError::Rule::NativeScope);
    EXPECT_EQ(test::ContractRule::of([&] { device.pushDebugGroup("inside"); }), gpu::ContractError::Rule::NativeScope);
    EXPECT_EQ(test::ContractRule::of([&] { device.commit(); }), gpu::ContractError::Rule::NativeScope);
    EXPECT_EQ(test::ContractRule::of([&] { device.endNativeScope(std::span(uses).first(1)); }), gpu::ContractError::Rule::NativeScope);
    const std::array<Device::NativeUse, 2> swapped{{uses[1], uses[0]}};
    device.endNativeScope(swapped);

    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Program program = device.makeProgram({.label = "plain"});
    const Device::Pipeline pipeline = device.makePipeline({.program = program, .colors = targets, .label = "plain"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
    device.beginPass({.colors = colors});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginNativeScope(uses)); }), gpu::ContractError::Rule::NativeScope);
    device.applyPipeline(pipeline);
    static_cast<void>(device.beginNativeScope({}));
    EXPECT_EQ(test::ContractRule::of([&] { device.draw(0, 3, 1); }), gpu::ContractError::Rule::NativeScope);
    device.endNativeScope({});
    EXPECT_EQ(test::ContractRule::of([&] { device.draw(0, 3, 1); }), gpu::ContractError::Rule::PipelineState);
    device.applyPipeline(pipeline);
    EXPECT_NO_THROW(device.draw(0, 3, 1));
    device.endPass();
    device.commit();
    EXPECT_EQ(device.getLastFrame().nativeScopes, 2);
}

// A window that asks for more samples than the GPU has for its color and its depth draws with the most that it has up to them, and the log says it once however often the window comes back.
TEST_F(NullDeviceTest, DrawsAWindowWithTheMostSamplesThatTheGpuHasUpToTheOnesAsked) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.getFormat(Device::PixelFormat::Depth24Stencil8).sampleCounts = 1 | 4;
    NullDevice device(Language::None, capabilities);

    std::vector<std::string> lines;
    const std::uint64_t listener = core::Log::addListener([&lines](core::Log::Level, std::string_view line) { lines.emplace_back(line); });
    const Surface::Size size{.width = 8, .height = 8, .windowWidth = 8, .windowHeight = 8};
    for (const auto& [asked, drawn] : std::array<std::pair<int, int>, 6>{{{4, 4}, {1, 1}, {8, 4}, {8, 4}, {2, 1}, {6, 4}}}) {
        device.detachSurface();
        device.attachSurface({.size = size, .sampleCount = asked});
        EXPECT_EQ(device.getSurfaceSamples(), drawn) << "The window asked for " << asked << " samples.";
    }
    core::Log::removeListener(listener);

    ASSERT_EQ(lines.size(), 3U);
    EXPECT_TRUE(lines[0].ends_with("The window asks for 8 samples in each pixel, and the GPU draws it with 4, the most that it has up to that count.")) << lines[0];
}

// The surface goes and comes back in turn between frames, a minimized window resizes it to no pixels, and a window shows its drawable at its size or larger, as when the app caps its pixel density.
TEST_F(NullDeviceTest, TakesTheSurfaceInTurnBetweenFrames) {
    NullDevice device;
    const Surface::Size eight{.width = 8, .height = 8, .windowWidth = 8, .windowHeight = 8};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.attachSurface({.size = eight})); }), gpu::ContractError::Rule::Surface);
    device.detachSurface();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.detachSurface()); }), gpu::ContractError::Rule::Surface);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.attachSurface({.size = eight, .sampleCount = 0})); }), gpu::ContractError::Rule::Surface);
    device.attachSurface({.size = eight});
    EXPECT_EQ(device.getSurfaceSize(), eight);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.resizeSurface({})); }), gpu::ContractError::Rule::Surface);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.resizeSurface({.width = -1, .height = 4, .windowWidth = 4, .windowHeight = 4})); }), gpu::ContractError::Rule::Surface);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.resizeSurface({.width = 8, .height = 8, .windowWidth = 4, .windowHeight = 8})); }), gpu::ContractError::Rule::Surface);

    const Surface::Size scaled{.width = 4, .height = 4, .windowWidth = 8, .windowHeight = 8};
    device.resizeSurface(scaled);
    EXPECT_EQ(device.getSurfaceSize(), scaled);
    EXPECT_TRUE(device.getSurfaceSize().isScaled());
    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.resizeSurface(eight)); }), gpu::ContractError::Rule::PassOrder);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.detachSurface()); }), gpu::ContractError::Rule::PassOrder);
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.detachSurface()); }), gpu::ContractError::Rule::Surface);
    device.commit();
    EXPECT_NO_THROW(device.detachSurface());
}

// The platform waits for the display outside a pass, and only a frame that presented leaves a surface to wait for.
TEST_F(NullDeviceTest, WaitsForTheDisplayBetweenFramesAfterThoseThatPresented) {
    NullDevice device;
    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { device.waitForDisplay(); }), gpu::ContractError::Rule::PassOrder);
    device.endPass();
    device.commit();
    device.waitForDisplay();
    EXPECT_EQ(device.getDisplayWaits(), 1U);
    EXPECT_EQ(device.getPresentedWaits(), 1U);

    const Device::Image target = device.makeImage({.width = 2, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
    device.beginPass({.colors = colors});
    device.endPass();
    device.commit();
    device.waitForDisplay();
    EXPECT_EQ(device.getDisplayWaits(), 2U);
    EXPECT_EQ(device.getPresentedWaits(), 1U);
}

// The headless platform plays its frames itself, so the device paces no window, and the platform asks only between passes.
TEST_F(NullDeviceTest, PacesNoWindowAndTakesTheAskOnlyBetweenPasses) {
    NullDevice device;
    int calls = 0;
    EXPECT_FALSE(device.paceWindow(60, [&calls] { ++calls; }));
    EXPECT_FALSE(device.paceWindow(0, {}));
    device.beginPass({});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.paceWindow(60, {})); }), gpu::ContractError::Rule::PassOrder);
    device.endPass();
    device.commit();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.paceWindow(-1, {})); }), gpu::ContractError::Rule::Surface);
    EXPECT_EQ(calls, 0);
}

// A device may present a surface once a pass into another surface leaves it, so the passes of a frame into one surface follow one another, with offscreen passes between them.
TEST_F(NullDeviceTest, KeepsThePassesOfAFrameIntoOneSurfaceTogether) {
    NullDevice device;
    const int board = device.addSurface({.size = {.width = 8, .height = 8, .windowWidth = 8, .windowHeight = 8}});
    const Device::Image target = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const std::array<Device::ColorAttachment, 1> attachments{{{.image = target}}};
    device.beginPass({});
    device.endPass();
    device.beginPass({.colors = attachments});
    device.endPass();
    device.beginPass({.load = Device::Load::Keep});
    device.endPass();
    device.beginPass({.surface = board});
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.load = Device::Load::Keep})); }), gpu::ContractError::Rule::Surface);
    device.commit();

    device.beginPass({.surface = board});
    device.endPass();
    device.beginPass({});
    device.endPass();
    device.commit();
}

// A debug group between two swapchain passes ends the run of passes that a multisampled window keeps its samples in, as an offscreen pass does, while a group inside a pass does not.
TEST_F(NullDeviceTest, RefusesToKeepTheColorOfAMultisampledWindowAcrossADebugGroup) {
    NullDevice device;
    device.detachSurface();
    device.attachSurface({.size = {.width = 8, .height = 8, .windowWidth = 8, .windowHeight = 8}, .sampleCount = 4});

    device.beginPass({});
    device.pushDebugGroup("inside");
    device.popDebugGroup();
    device.endPass();
    EXPECT_NO_THROW(device.beginPass({.load = Device::Load::Keep}));
    device.endPass();
    device.pushDebugGroup("between");
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.load = Device::Load::Keep})); }), gpu::ContractError::Rule::Surface);
    device.popDebugGroup();
    EXPECT_NO_THROW(device.beginPass({.load = Device::Load::Clear}));
    device.endPass();
    device.commit();
}

// A multisampled window keeps its color only while its swapchain passes follow one another, so a pass that keeps it after an offscreen pass would draw over lost samples, while a window of one sample keeps its color across one.
TEST_F(NullDeviceTest, RefusesToKeepTheColorOfAMultisampledWindowAcrossAnOffscreenPass) {
    NullDevice device;
    const Device::Image target = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const std::array<Device::ColorAttachment, 1> attachments{{{.image = target}}};
    device.detachSurface();
    device.attachSurface({.size = {.width = 8, .height = 8, .windowWidth = 8, .windowHeight = 8}, .sampleCount = 4});

    device.beginPass({.colors = attachments});
    device.endPass();
    device.beginPass({});
    device.endPass();
    device.beginPass({.load = Device::Load::Keep});
    device.endPass();
    device.beginPass({.colors = attachments});
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.beginPass({.load = Device::Load::Keep})); }), gpu::ContractError::Rule::Surface);
    EXPECT_NO_THROW(device.beginPass({.load = Device::Load::Clear}));
    device.endPass();
    device.commit();

    device.detachSurface();
    device.attachSurface({.size = {.width = 8, .height = 8, .windowWidth = 8, .windowHeight = 8}});
    device.beginPass({});
    device.endPass();
    device.beginPass({.colors = attachments});
    device.endPass();
    EXPECT_NO_THROW(device.beginPass({.load = Device::Load::Keep}));
    device.endPass();
    device.commit();
}

// A read copies a region of a render target of one sample from its first row and column, within the target, between passes, and hands its pixels over once, four bytes or four floats a pixel.
TEST_F(NullDeviceTest, ReadsRegionsOfRenderTargetsOfOneSample) {
    NullDevice device;
    const Device::Image target = device.makeImage({.width = 4, .height = 2, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const Device::Image samples = device.makeImage({.width = 4, .height = 2, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "samples"});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(samples, 4, 2, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(target, 5, 2, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(target, 0, 2, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);
    const std::unique_ptr<Device::Readback> region = device.readImage(target, 2, 1, Device::ReadbackLayout::Rgba8);
    EXPECT_FALSE(region->poll().has_value());
    const std::optional<std::vector<std::uint8_t>> regionRead = region->poll();
    ASSERT_TRUE(regionRead.has_value());
    EXPECT_EQ(regionRead->size(), 2U * 1U * 4U);

    const std::unique_ptr<Device::Readback> copy = device.readImage(target, 4, 2, Device::ReadbackLayout::Rgba8);
    EXPECT_FALSE(copy->poll().has_value());
    const std::optional<std::vector<std::uint8_t>> read = copy->poll();
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(read->size(), 4U * 2U * 4U);
    EXPECT_FALSE(copy->poll().has_value());

    const std::unique_ptr<Device::Readback> floats = device.readImage(target, 4, 2, Device::ReadbackLayout::RgbaFloat);
    EXPECT_FALSE(floats->poll().has_value());
    const std::optional<std::vector<std::uint8_t>> light = floats->poll();
    ASSERT_TRUE(light.has_value());
    EXPECT_EQ(light->size(), 4U * 2U * 16U);
}

// A read of a volume render target copies a region of its first slice by the rule of every render target, and its slices never widen the region, as on every device.
TEST_F(NullDeviceTest, ReadsTheFirstSliceOfAVolumeRenderTarget) {
    NullDevice device;
    const Device::Image volume = device.makeImage({.type = Device::TextureType::Volume, .width = 4, .height = 2, .layers = 3, .kind = Device::ImageKind::RenderTarget, .label = "volume"});
    const Device::Image slices = device.makeView({.image = volume, .type = Device::TextureType::Volume, .layers = 3});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(volume, 5, 2, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(volume, 4, 3, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(slices, 4, 2, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);

    const std::unique_ptr<Device::Readback> copy = device.readImage(volume, 4, 2, Device::ReadbackLayout::Rgba8);
    EXPECT_FALSE(copy->poll().has_value());
    const std::optional<std::vector<std::uint8_t>> read = copy->poll();
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(read->size(), 4U * 2U * 4U);
}

// A cube array holds six square faces for each of its cubes within the most layers of an array, only on a device that has cube arrays, and no graphics API has depth volumes.
TEST_F(NullDeviceTest, ChecksCubeArraysAndTheTypesOfDepthImages) {
    NullDevice device;
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::CubeArray, .width = 4, .height = 4, .layers = 12, .kind = Device::ImageKind::RenderTarget, .label = "cubes"})));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::CubeArray, .width = 4, .height = 4, .layers = 8, .kind = Device::ImageKind::RenderTarget, .label = "cubes"})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::CubeArray, .width = 4, .height = 2, .layers = 6, .kind = Device::ImageKind::RenderTarget, .label = "cubes"})); }), gpu::ContractError::Rule::Image);
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::Cube, .width = 4, .height = 4, .layers = 6, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "shadows"})));
    EXPECT_NO_THROW(static_cast<void>(device.makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 4, .mipLevels = 2, .format = Device::PixelFormat::Depth16, .kind = Device::ImageKind::DepthStencil, .label = "cascades"})));
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Volume, .width = 4, .height = 4, .layers = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth volume"})); }), gpu::ContractError::Rule::Image);

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.cubeArrays = false;
    NullDevice limited(Language::None, capabilities);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(limited.makeImage({.type = Device::TextureType::CubeArray, .width = 4, .height = 4, .layers = 6, .kind = Device::ImageKind::RenderTarget, .label = "cubes"})); }), gpu::ContractError::Rule::Image);
}

// A view takes the type of its image, or an array of the faces of a cube or a cube array, and a range of mip levels and layers that the image holds, on a device that has views.
TEST_F(NullDeviceTest, MakesViewsOfTheRangesThatTheirImagesHold) {
    NullDevice device;
    const Device::Image flat = device.makeImage({.width = 8, .height = 8, .mipLevels = 4, .kind = Device::ImageKind::RenderTarget, .label = "flat"});
    const Device::Image layers = device.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 4, .kind = Device::ImageKind::RenderTarget, .label = "layers"});
    const Device::Image cube = device.makeImage({.type = Device::TextureType::Cube, .width = 8, .height = 8, .layers = 6, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "cube"});
    const Device::Image cubes = device.makeImage({.type = Device::TextureType::CubeArray, .width = 8, .height = 8, .layers = 18, .kind = Device::ImageKind::RenderTarget, .label = "cubes"});
    const Device::Image volume = device.makeImage({.type = Device::TextureType::Volume, .width = 8, .height = 8, .layers = 8, .mipLevels = 3, .kind = Device::ImageKind::RenderTarget, .label = "volume"});
    const Device::Image samples = device.makeImage({.width = 8, .height = 8, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "samples"});

    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = flat, .baseMipLevel = 1, .mipLevels = 3})));
    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = layers, .type = Device::TextureType::Array, .baseLayer = 1, .layers = 3})));
    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = cube, .type = Device::TextureType::Cube, .baseMipLevel = 1, .layers = 6})));
    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = cube, .type = Device::TextureType::Array, .baseLayer = 2, .layers = 3})));
    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = cubes, .type = Device::TextureType::CubeArray, .baseLayer = 6, .layers = 12})));
    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = cubes, .type = Device::TextureType::Array, .baseLayer = 7, .layers = 1})));
    const Device::Image slices = device.makeView({.image = volume, .type = Device::TextureType::Volume, .baseMipLevel = 1, .mipLevels = 2, .layers = 8});

    const std::array<Device::ViewDesc, 10> refused{{
        {.image = flat, .baseMipLevel = 2, .mipLevels = 3},
        {.image = flat, .type = Device::TextureType::Array},
        {.image = layers, .type = Device::TextureType::Flat},
        {.image = layers, .type = Device::TextureType::Array, .baseLayer = 3, .layers = 2},
        {.image = cube, .type = Device::TextureType::Flat},
        {.image = cube, .type = Device::TextureType::Cube, .layers = 5},
        {.image = cubes, .type = Device::TextureType::CubeArray, .baseLayer = 3, .layers = 6},
        {.image = cubes, .type = Device::TextureType::Cube, .layers = 6},
        {.image = samples},
        {.image = slices, .type = Device::TextureType::Volume, .layers = 8},
    }};
    for (const Device::ViewDesc& desc : refused) {
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeView(desc)); }), gpu::ContractError::Rule::View) << static_cast<int>(desc.type) << " from " << desc.baseLayer;
    }

    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.imageViews = false;
    NullDevice limited(Language::None, capabilities);
    const Device::Image image = limited.makeImage({.width = 8, .height = 8, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "flat"});
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(limited.makeView({.image = image})); }), gpu::ContractError::Rule::View);
}

// Destroying an image destroys its views, and a view leaves its image when it goes.
TEST_F(NullDeviceTest, DestroysTheViewsOfAnImageWithIt) {
    NullDevice device;
    const Device::Image image = device.makeImage({.width = 8, .height = 8, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "image"});
    const Device::Image first = device.makeView({.image = image});
    const Device::Image second = device.makeView({.image = image, .baseMipLevel = 1});
    device.destroy(first);
    EXPECT_NO_THROW(static_cast<void>(device.makeView({.image = image})));

    std::vector<Device::Pool> pools;
    device.readPools(pools);
    EXPECT_EQ(pools[0].used, 3);
    device.destroy(image);
    device.readPools(pools);
    EXPECT_EQ(pools[0].used, 0);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeView({.image = second})); }), gpu::ContractError::Rule::MissingObject);
}

// A dynamic image of any type takes writes into regions of its mip levels and layers, several for one layer of a mip level while no pixel takes two of them.
TEST_F(NullDeviceTest, WritesEveryMipLevelAndLayerOfDynamicImages) {
    NullDevice device;
    const Device::Image layers = device.makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 3, .mipLevels = 3, .kind = Device::ImageKind::Dynamic, .label = "layers"});
    const Device::Image volume = device.makeImage({.type = Device::TextureType::Volume, .width = 4, .height = 4, .layers = 4, .mipLevels = 2, .kind = Device::ImageKind::Dynamic, .label = "volume"});
    const std::span<const std::byte> texel = std::span(pixels).first(4);
    const std::array<Device::ImageWrite, 4> writes{{
        {.image = layers, .mipLevel = 2, .layer = 2, .region = {0, 0, 1, 1}, .pixels = texel},
        {.image = layers, .mipLevel = 2, .layer = 1, .region = {0, 0, 1, 1}, .pixels = texel},
        {.image = layers, .mipLevel = 0, .layer = 2, .region = {3, 3, 1, 1}, .pixels = texel},
        {.image = volume, .mipLevel = 1, .layer = 1, .region = {1, 1, 1, 1}, .pixels = texel},
    }};
    device.writeImages(writes);
    device.commit();
    EXPECT_EQ(device.getLastFrame().imageWrites, 4);

    const std::array<Device::ImageWrite, 4> outside{{
        {.image = layers, .mipLevel = 3, .region = {0, 0, 1, 1}, .pixels = texel},
        {.image = layers, .mipLevel = 0, .layer = 3, .region = {0, 0, 1, 1}, .pixels = texel},
        {.image = layers, .mipLevel = 1, .region = {2, 0, 1, 1}, .pixels = texel},
        {.image = volume, .mipLevel = 1, .layer = 2, .region = {0, 0, 1, 1}, .pixels = texel},
    }};
    for (const Device::ImageWrite& write : outside) {
        const std::array<Device::ImageWrite, 1> one{write};
        EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(one)); }), gpu::ContractError::Rule::ImageWrite) << write.mipLevel << ", " << write.layer;
        device.commit();
    }

    const std::array<Device::ImageWrite, 2> apart{{{.image = layers, .mipLevel = 1, .layer = 1, .region = {0, 0, 1, 1}, .pixels = texel}, {.image = layers, .mipLevel = 1, .layer = 1, .region = {1, 1, 1, 1}, .pixels = texel}}};
    EXPECT_NO_THROW(device.writeImages(apart));
    device.commit();

    const std::array<Device::ImageWrite, 2> shared{{{.image = layers, .mipLevel = 1, .layer = 1, .region = {0, 0, 2, 1}, .pixels = std::span(pixels).first(8)}, {.image = layers, .mipLevel = 1, .layer = 1, .region = {1, 0, 1, 1}, .pixels = texel}}};
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.writeImages(shared)); }), gpu::ContractError::Rule::ImageWrite);
}

// Dynamic images and render targets of more than one level and one sample generate their mip levels outside a pass, in a format that the device generates them in, after the writes of the frame.
TEST_F(NullDeviceTest, GeneratesTheMipLevelsOfDynamicImagesAndRenderTargets) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.getFormat(Device::PixelFormat::Rgba16Float).mipmaps = false;
    NullDevice device(Language::None, capabilities);
    const Device::Image dynamic = device.makeImage({.type = Device::TextureType::Cube, .width = 4, .height = 4, .layers = 6, .mipLevels = 3, .kind = Device::ImageKind::Dynamic, .label = "dynamic"});
    const Device::Image target = device.makeImage({.width = 4, .height = 4, .mipLevels = 3, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    device.generateMipmaps(dynamic);
    device.generateMipmaps(target);
    device.commit();
    EXPECT_EQ(device.getLastFrame().mipmapGenerations, 2);

    const std::vector<std::byte> levelPixels(4 * 4 * 4);
    const std::array<std::span<const std::byte>, 1> textureLevels{levelPixels};
    const Device::Image texture = device.makeImage({.width = 4, .height = 4, .levels = textureLevels, .label = "texture"});
    const Device::Image oneLevel = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "one level"});
    const Device::Image halves = device.makeImage({.width = 4, .height = 4, .mipLevels = 3, .format = Device::PixelFormat::Rgba16Float, .kind = Device::ImageKind::RenderTarget, .label = "halves"});
    const Device::Image depth = device.makeImage({.width = 4, .height = 4, .mipLevels = 3, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    const Device::Image view = device.makeView({.image = target});
    const std::array<Device::Image, 5> refused{texture, oneLevel, halves, depth, view};
    for (const Device::Image image : refused) {
        EXPECT_EQ(test::ContractRule::of([&] { device.generateMipmaps(image); }), gpu::ContractError::Rule::Mipmaps);
    }

    const std::array<Device::ColorAttachment, 1> colors{{{.image = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "other"})}}};
    device.beginPass({.colors = colors});
    EXPECT_EQ(test::ContractRule::of([&] { device.generateMipmaps(target); }), gpu::ContractError::Rule::Mipmaps);
    device.endPass();
    device.commit();

    const std::span<const std::byte> texel = std::span(pixels).first(4);
    const std::array<Device::ImageWrite, 1> writes{{{.image = dynamic, .region = {0, 0, 1, 1}, .pixels = texel}}};
    device.generateMipmaps(target);
    EXPECT_EQ(test::ContractRule::of([&] { device.writeImages(writes); }), gpu::ContractError::Rule::ImageWrite);
    device.commit();
    device.writeImages(writes);
    EXPECT_NO_THROW(device.generateMipmaps(dynamic));
    device.commit();
}

// Depth and stencil attach at a mip level and a layer of their image, such as one face of a cube of shadows, and a multisampled color resolves into a mip level and a layer of a render target that is no volume and has the size of the pass there.
TEST_F(NullDeviceTest, AttachesDepthAndResolvesAtAMipLevelAndALayer) {
    NullDevice device;
    const Device::Image shadows = device.makeImage({.type = Device::TextureType::Cube, .width = 8, .height = 8, .layers = 6, .mipLevels = 2, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "shadows"});
    const Device::Image small = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "small"});
    const std::array<Device::ColorAttachment, 1> smallColors{{{.image = small}}};
    EXPECT_NO_THROW(device.beginPass({.colors = smallColors, .depthStencil = Device::DepthStencilAttachment{.image = shadows, .mipLevel = 1, .layer = 5}}));
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = smallColors, .depthStencil = Device::DepthStencilAttachment{.image = shadows, .layer = 5}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = shadows, .layer = 6}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = shadows, .mipLevel = 2}}); }), gpu::ContractError::Rule::PassAttachments);

    const Device::Image samples = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "samples"});
    const Device::Image layers = device.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 3, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .label = "layers"});
    const Device::Image volume = device.makeImage({.type = Device::TextureType::Volume, .width = 4, .height = 4, .layers = 2, .kind = Device::ImageKind::RenderTarget, .label = "volume"});
    const std::array<Device::ColorAttachment, 1> resolved{{{.image = samples, .resolve = layers, .resolveMipLevel = 1, .resolveLayer = 2}}};
    EXPECT_NO_THROW(device.beginPass({.colors = resolved}));
    device.endPass();

    const std::array<Device::ColorAttachment, 4> refused{{
        {.image = samples, .resolve = layers, .resolveLayer = 2},
        {.image = samples, .resolve = layers, .resolveMipLevel = 1, .resolveLayer = 3},
        {.image = samples, .resolve = layers, .resolveMipLevel = 2},
        {.image = samples, .resolve = volume},
    }};
    for (const Device::ColorAttachment& color : refused) {
        const std::array<Device::ColorAttachment, 1> colors{color};
        EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = colors}); }), gpu::ContractError::Rule::PassAttachments) << color.resolveMipLevel << ", " << color.resolveLayer;
    }

    device.commit();
}

// A device whose driver lands depth drawn into a later layer in another one draws depth only into the first layer of an array or a cube, and every color layer still.
TEST_F(NullDeviceTest, DrawsDepthIntoLaterLayersOnlyWithTheCapability) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.depthLayers = false;
    NullDevice device(Language::None, capabilities);
    const Device::Image cascades = device.makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 3, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "cascades"});
    const Device::Image faces = device.makeImage({.type = Device::TextureType::Cube, .width = 4, .height = 4, .layers = 6, .format = Device::PixelFormat::Depth16, .kind = Device::ImageKind::DepthStencil, .label = "faces"});
    const Device::Image colors = device.makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 3, .kind = Device::ImageKind::RenderTarget, .label = "colors"});
    EXPECT_NO_THROW(device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = cascades}}));
    device.endPass();
    const std::array<Device::ColorAttachment, 1> later{{{.image = colors, .layer = 2}}};
    EXPECT_NO_THROW(device.beginPass({.colors = later}));
    device.endPass();
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = cascades, .layer = 2}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = faces, .layer = 1}}); }), gpu::ContractError::Rule::PassAttachments);
    device.commit();
}

// A draw samples the mip levels and layers of an image that its pass neither draws nor resolves into, through a view of them, while the image itself and a view of a mip level and a layer that the pass reaches stay out of its bindings.
TEST_F(NullDeviceTest, SamplesTheMipLevelsAndLayersThatThePassDoesNotReach) {
    NullDevice device;
    const std::array<Device::TextureBinding, 1> flatSlot{{{.slot = 0}}};
    const std::array<Device::TextureBinding, 1> arraySlot{{{.slot = 0, .type = Device::TextureType::Array}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const std::array<Device::ColorTarget, 2> pairedTargets{};
    const Device::Pipeline flat = device.makePipeline({.program = device.makeProgram({.textures = flatSlot, .samplers = samplers, .label = "flat"}), .colors = targets, .label = "flat"});
    const Device::Pipeline layered = device.makePipeline({.program = device.makeProgram({.textures = arraySlot, .samplers = samplers, .label = "layers"}), .colors = pairedTargets, .label = "layers"});
    const Device::Image chain = device.makeImage({.width = 8, .height = 8, .mipLevels = 3, .kind = Device::ImageKind::RenderTarget, .label = "chain"});
    const Device::Image layers = device.makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 3, .kind = Device::ImageKind::RenderTarget, .label = "layers"});
    const Device::Image above = device.makeView({.image = chain, .baseMipLevel = 0, .mipLevels = 1});
    const Device::Image reached = device.makeView({.image = chain, .baseMipLevel = 0, .mipLevels = 2});
    const Device::Image otherLayers = device.makeView({.image = layers, .type = Device::TextureType::Array, .baseLayer = 1, .layers = 2});
    const Device::Image drawnLayer = device.makeView({.image = layers, .type = Device::TextureType::Array, .baseLayer = 0, .layers = 2});
    Device::Bindings bindings;
    bindings.samplers[0] = device.makeSampler({});

    const std::array<Device::ColorAttachment, 1> second{{{.image = chain, .mipLevel = 1}}};
    device.beginPass({.colors = second});
    device.applyPipeline(flat);
    bindings.textures[0] = above;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    bindings.textures[0] = reached;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[0] = chain;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    device.endPass();

    const Device::Image small = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "small"});
    const std::array<Device::ColorAttachment, 2> firstLayer{{{.image = layers}, {.image = small}}};
    device.beginPass({.colors = firstLayer});
    device.applyPipeline(layered);
    bindings.textures[0] = otherLayers;
    EXPECT_NO_THROW(device.applyBindings(bindings));
    bindings.textures[0] = drawnLayer;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    bindings.textures[0] = layers;
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    device.endPass();
    device.commit();
}

// A transient image is a flat attachment of one mip level whose pass clears it or leaves it undefined and discards it, and which no draw samples, no view shows, no resolve reaches and no readback reads.
TEST_F(NullDeviceTest, KeepsNothingOfTransientImagesPastTheirPass) {
    NullDevice device;
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::Dynamic, .transient = true})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.width = 4, .height = 4, .mipLevels = 2, .kind = Device::ImageKind::RenderTarget, .transient = true})); }), gpu::ContractError::Rule::Image);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeImage({.type = Device::TextureType::Array, .width = 4, .height = 4, .layers = 2, .kind = Device::ImageKind::RenderTarget, .transient = true})); }), gpu::ContractError::Rule::Image);

    const Device::Image samples = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .transient = true, .label = "samples"});
    const Device::Image depth = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::Depth24Stencil8, .kind = Device::ImageKind::DepthStencil, .transient = true, .label = "depth"});
    const Device::Image color = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "color"});
    const Device::Image scratch = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .transient = true, .label = "scratch"});

    const std::array<Device::ColorAttachment, 1> resolved{{{.image = samples, .load = Device::Load::Clear, .store = Device::Store::Discard, .resolve = color}}};
    EXPECT_NO_THROW(device.beginPass({.colors = resolved, .depthStencil = Device::DepthStencilAttachment{.image = depth, .depthLoad = Device::Load::DontCare}}));
    device.endPass();

    const std::array<Device::ColorAttachment, 1> kept{{{.image = samples, .load = Device::Load::Keep, .store = Device::Store::Discard, .resolve = color}}};
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = kept}); }), gpu::ContractError::Rule::PassAttachments);
    const std::array<Device::ColorAttachment, 1> stored{{{.image = samples, .store = Device::Store::Store, .resolve = color}}};
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = stored}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = resolved, .depthStencil = Device::DepthStencilAttachment{.image = depth, .depthStore = Device::Store::Store}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = resolved, .depthStencil = Device::DepthStencilAttachment{.image = depth, .stencilLoad = Device::Load::Keep}}); }), gpu::ContractError::Rule::PassAttachments);

    const Device::Image multisampled = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .kind = Device::ImageKind::RenderTarget, .label = "multisampled"});
    const std::array<Device::ColorAttachment, 1> intoTransient{{{.image = multisampled, .resolve = scratch}}};
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.colors = intoTransient}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.makeView({.image = scratch})); }), gpu::ContractError::Rule::View);
    device.commit();
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(device.readImage(scratch, 4, 4, Device::ReadbackLayout::Rgba8)); }), gpu::ContractError::Rule::Readback);

    const std::array<Device::TextureBinding, 1> slots{{{.slot = 0}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.textures = slots, .samplers = samplers, .label = "sampled"}), .colors = targets, .label = "sampled"});
    Device::Bindings bindings;
    bindings.textures[0] = scratch;
    bindings.samplers[0] = device.makeSampler({});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = color}}};
    device.beginPass({.colors = colors});
    device.applyPipeline(pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    device.endPass();
    device.commit();
}

// A multisampled depth of a format without stencil resolves into a depth stencil image of one sample of its format and size, by a mode the device has, which the pass does not sample.
TEST_F(NullDeviceTest, ResolvesDepthByTheModesOfTheDevice) {
    Device::Capabilities capabilities = NullDevice::getDefaultCapabilities();
    capabilities.depthResolves = 1U << static_cast<unsigned>(Device::DepthResolve::SampleZero);
    NullDevice device(Language::None, capabilities);
    const Device::Image samples = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "samples"});
    const Device::Image depth = device.makeImage({.type = Device::TextureType::Array, .width = 8, .height = 8, .layers = 2, .mipLevels = 2, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    EXPECT_NO_THROW(device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = depth, .resolveMipLevel = 1, .resolveLayer = 1}}));
    device.endPass();

    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = depth, .resolveMipLevel = 1, .resolveMode = Device::DepthResolve::Max}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = depth}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = depth, .resolveMipLevel = 1, .resolveLayer = 2}}); }), gpu::ContractError::Rule::PassAttachments);

    const Device::Image single = device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "single"});
    const Device::Image other = device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Depth16, .kind = Device::ImageKind::DepthStencil, .label = "other"});
    const Device::Image color = device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::R32Float, .kind = Device::ImageKind::RenderTarget, .label = "color"});
    const Device::Image stencilSamples = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::Depth32FloatStencil8, .kind = Device::ImageKind::DepthStencil, .label = "stencil samples"});
    const Device::Image stencil = device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Depth32FloatStencil8, .kind = Device::ImageKind::DepthStencil, .label = "stencil"});
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = single, .resolve = single}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = other}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = color}}); }), gpu::ContractError::Rule::PassAttachments);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = stencilSamples, .resolve = stencil}}); }), gpu::ContractError::Rule::PassAttachments);

    const std::array<Device::TextureBinding, 1> slots{{{.slot = 0, .sampleType = Device::SampleType::Depth}}};
    const std::array<Device::SamplerBinding, 1> samplers{{{.slot = 0, .type = Device::SamplerType::NonFiltering}}};
    const std::array<Device::ColorTarget, 1> targets{{{.format = Device::PixelFormat::R32Float}}};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.textures = slots, .samplers = samplers, .label = "depth"}), .colors = targets, .depthStencil = {.format = Device::PixelFormat::Depth32Float}, .sampleCount = 4, .label = "depth"});
    const Device::Image colorSamples = device.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::R32Float, .kind = Device::ImageKind::RenderTarget, .label = "color samples"});
    const Device::Image resolved = device.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Depth32Float, .kind = Device::ImageKind::DepthStencil, .label = "resolved"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = colorSamples, .resolve = color}}};
    Device::Bindings bindings;
    bindings.textures[0] = resolved;
    bindings.samplers[0] = device.makeSampler({.minification = Device::Filter::Nearest, .magnification = Device::Filter::Nearest});
    device.beginPass({.colors = colors, .depthStencil = Device::DepthStencilAttachment{.image = samples, .resolve = resolved}});
    device.applyPipeline(pipeline);
    EXPECT_EQ(test::ContractRule::of([&] { device.applyBindings(bindings); }), gpu::ContractError::Rule::Bindings);
    device.endPass();
    device.commit();

    Device::Capabilities lacking = NullDevice::getDefaultCapabilities();
    lacking.depthResolves = 0;
    NullDevice without(Language::None, lacking);
    const Device::Image lackingSamples = without.makeImage({.width = 4, .height = 4, .sampleCount = 4, .format = Device::PixelFormat::Depth16, .kind = Device::ImageKind::DepthStencil, .label = "samples"});
    const Device::Image lackingDepth = without.makeImage({.width = 4, .height = 4, .format = Device::PixelFormat::Depth16, .kind = Device::ImageKind::DepthStencil, .label = "depth"});
    EXPECT_EQ(test::ContractRule::of([&] { without.beginPass({.depthStencil = Device::DepthStencilAttachment{.image = lackingSamples, .resolve = lackingDepth}}); }), gpu::ContractError::Rule::PassAttachments);
    without.commit();
}

// A frame runs each query of the set of a pass at most once, one after another inside that pass, and a query keeps the answer of the last frame that ran it.
TEST_F(NullDeviceTest, RunsEachOcclusionQueryOnceInAPassIntoAnImage) {
    NullDevice device;
    const Device::Image target = device.makeImage({.width = 4, .height = 4, .kind = Device::ImageKind::RenderTarget, .label = "target"});
    const std::array<Device::ColorAttachment, 1> colors{{{.image = target}}};
    const std::array<Device::ColorTarget, 1> targets{};
    const Device::Pipeline pipeline = device.makePipeline({.program = device.makeProgram({.label = "empty"}), .colors = targets, .label = "empty"});
    const Device::QuerySet queries = device.makeQuerySet({.count = 2, .label = "queries"});
    EXPECT_EQ(test::ContractRule::of([&] { device.beginPass({.queries = queries}); }), gpu::ContractError::Rule::Query);

    device.beginPass({.colors = colors, .queries = queries});
    device.applyPipeline(pipeline);
    device.beginOcclusionQuery(0);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginOcclusionQuery(1); }), gpu::ContractError::Rule::Query);
    EXPECT_EQ(test::ContractRule::of([&] { device.endPass(); }), gpu::ContractError::Rule::Query);
    device.draw(0, 3, 1);
    device.endOcclusionQuery();
    EXPECT_EQ(test::ContractRule::of([&] { device.endOcclusionQuery(); }), gpu::ContractError::Rule::Query);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginOcclusionQuery(0); }), gpu::ContractError::Rule::Query);
    EXPECT_EQ(test::ContractRule::of([&] { device.beginOcclusionQuery(2); }), gpu::ContractError::Rule::Query);
    device.endPass();
    EXPECT_FALSE(device.getOcclusionResult(queries, 0).has_value());
    device.commit();
    EXPECT_EQ(device.getOcclusionResult(queries, 0), true);
    EXPECT_FALSE(device.getOcclusionResult(queries, 1).has_value());

    device.commit();
    EXPECT_EQ(device.getOcclusionResult(queries, 0), true);
    device.beginPass({.colors = colors});
    EXPECT_EQ(test::ContractRule::of([&] { device.beginOcclusionQuery(0); }), gpu::ContractError::Rule::Query);
    device.endPass();
    device.commit();

    Device::Capabilities lacking = NullDevice::getDefaultCapabilities();
    lacking.occlusionQueries = false;
    NullDevice without(Language::None, lacking);
    EXPECT_EQ(test::ContractRule::of([&] { static_cast<void>(without.makeQuerySet({.count = 1})); }), gpu::ContractError::Rule::Query);
}

} // namespace haylen::gpu
