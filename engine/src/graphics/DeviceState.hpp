#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gpu/DeviceOwner.hpp"
#include "graphics/CaptureRequest.hpp"
#include "graphics/DeviceObjects.hpp"
#include "graphics/ImageClears.hpp"
#include "graphics/PipelineQueues.hpp"
#include "graphics/QueuedWork.hpp"
#include "graphics/Readbacks.hpp"
#include "graphics/ResourceGraveyard.hpp"
#include "graphics/SamplerCache.hpp"
#include "graphics/StreamFrames.hpp"
#include "graphics/Streaming.hpp"
#include "graphics/TextureCompressor.hpp"
#include "graphics/TextureReads.hpp"
#include "graphics/TextureUploads.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class ShaderPackage;
class TextureResource;
struct BufferResource;
struct RenderTargetResource;
struct ShaderResource;

// The private state of a graphics device: the GPU device, the queues of the preparations of its programs and of the compilations of its pipelines, the graveyard of its objects, its samplers, the uploads of dynamic textures, the levels of streamed ones, the conversions of the frames of streams, the reads with the textures they draw first, the images that start at zero, the capture, the textures that renderers keep for the frame, the white textures and the memory it holds for later, with the steps that make the images of textures and render targets.
struct DeviceState {
    DeviceState(std::unique_ptr<gpu::Device> device, core::JobSystem& workers) : jobs(workers), gpu(std::move(device)), preparations(workers, core::JobSystem::Pool::Task), pipelineCompiles(workers), pipelineWrites(workers, core::JobSystem::Pool::Io), samplers(*gpu), objects(workers), streaming(workers) {}

    core::JobSystem& jobs;
    gpu::DeviceOwner gpu;

    // How many GPU devices took the place of another one, counting those that stood in for a lost one, the largest slot that a handle of any of them named, the graphics API, the name and the capabilities of the last one that was lost, and whether the passes are measured, which the next device takes over.
    std::uint32_t losses = 0;
    std::size_t lastSlot = 0;
    gpu::Api lostApi = gpu::Api::None;
    std::string lostAdapter;
    gpu::Device::Capabilities lostCapabilities;
    bool passTiming = false;

    // The drivers of some GPU devices keep memory for every thread that calls them, which the end of the thread never gives back, so programs prepare one at a time on the workers of the task pool, which live as long as the engine, and never on the I/O pool, whose idle workers end and whose bursts start a worker for each waiting job.
    core::SerialQueue preparations;

    // The pipelines that compile in the background take queues of their own, since the frame thread waits for decodes on the queue of preparations and would otherwise wait behind slow pipelines.
    PipelineQueues pipelineCompiles;

    // The writes of the compiled pipelines into their file, which wait for the disk.
    core::SerialQueue pipelineWrites;

    // A program whose code decodes on the queue of preparations, for the version of the contents of its shader that asked for it, which the frame thread hands to the GPU device to prepare once it decoded.
    struct Preparation {
        std::weak_ptr<ShaderResource> shader;
        std::string program;
        core::TaskHandle decode;
        std::uint32_t version = 0;
    };

    std::vector<Preparation> preparing;

    // The packages that decoded code since the device last let go of it, and the seconds of frames since a program last asked for code.
    std::vector<std::weak_ptr<const ShaderPackage>> decodedPackages;
    double sinceLastDecode = 0.0;
    std::shared_ptr<ResourceGraveyard> graveyard = std::make_shared<ResourceGraveyard>();
    SamplerCache samplers;
    Texture::Filter defaultFilter = Texture::Filter::Linear;

    // What brings the objects back on the device that replaces a lost one: their descriptions, the shaders that made programs, the textures, views, render targets and buffers that live, the content that its owners write again, and who follows the device.
    DeviceObjects objects;
    core::LiveObjects<ShaderResource> shaders;
    core::LiveObjects<TextureResource> textures;
    core::LiveObjects<RenderTargetResource> renderTargets;
    core::LiveObjects<BufferResource> buffers;
    core::LiveObjects<TextureResource> views;
    core::LiveObjects<Device::Content> contents;

    // The textures that came back empty and that the GPU writes, by their images, until a pass or a dispatch writes them.
    std::unordered_map<std::uint64_t, std::weak_ptr<TextureResource>> unwritten;
    core::Signal<gpu::Device&> released;
    core::Signal<gpu::Device&> restored;
    core::Signal<> refill;
    TextureUploads uploads;
    StreamFrames streams;
    Streaming streaming;
    Readbacks readbacks;
    TextureReads textureReads;
    TextureCompressor compressor;
    ImageClears imageClears;
    QueuedWork work;
    CaptureRequest capture;

    // The uses of the native scope of a plugin that is open.
    std::vector<gpu::Device::NativeUse> nativeUses;
    bool nativeScopeOpen = false;
    Texture white;

    // The white textures of the other kinds, by `gpu::Device::TextureType`, made when a material first samples one.
    std::array<Texture, core::EnumNames<gpu::Device::TextureType>::kNames.size()> whites;
    std::uint32_t nextTextureId = 1;

    // The compute programs that compile in the background because a frame asked whether they are ready.
    std::vector<ComputeProgram> compiling;

    // Gives a new texture its id and lists it with the others.
    void addTexture(const std::shared_ptr<TextureResource>& resource);

    // The features of drawing that the app leaves out, by their names in `haylen.json`.
    std::vector<std::string> leftOut;
    gpu::Device::PixelFormat offscreenFormat = gpu::Device::PixelFormat::Rgba8;

    // The textures that renderers keep alive until the frame that draws them ends, each once, by the frame of the device.
    std::vector<std::shared_ptr<TextureResource>> retained;
    std::uint64_t frame = 1;

    // The memory for later that the GPU device keeps, the seconds of the frames in a row that held more and how many of them a trim waits for, and the seconds since the last trim that they led to with those that it waited for.
    std::size_t keptSpare = 0;
    std::optional<double> sinceSpare;
    double trimDelay = Device::kTrimDelay;
    double sinceTrim = Device::kTrimDelay;
    double lastTrimDelay = Device::kTrimDelay;

    // How many pipelines the GPU device had compiled at the last frame and at the last write of them, and the seconds of frames since the last one compiled and since the first one that no write holds.
    std::uint64_t pipelinesCompiled = 0;
    std::uint64_t pipelinesWritten = 0;
    double sinceLastPipeline = 0.0;
    double sinceUnwrittenPipeline = 0.0;

    // The seconds of frames since the last round that aged the pipelines of the shaders.
    double sincePipelineRound = 0.0;

    // How many pipelines of the shaders stay while no draw asks for them.
    std::size_t pipelineLimit = static_cast<std::size_t>(Device::kUsualMemory / Device::kPipelineShare / Device::kPipelineBytes);

    // Counts a round for the pipelines of the shaders, and lets go of the ones that waited longest for a draw while more of them than the limit exist. Pipelines that drew in the last round stay beyond the limit.
    void boundPipelines();

    // Creates the image of a texture, with its mipmaps when asked for, and counts the bytes and the mip levels they hold.
    [[nodiscard]] GpuObject<gpu::Device::Image> createTextureImage(const Image& image, const Texture::Options& options, std::size_t& bytes, int& mipLevels);

    // The layers of the image of texture data as the GPU device counts them: the slices of a volume, and the layers or faces of the other types.
    [[nodiscard]] static int getLayers(const Device::TextureData& data) noexcept;

    // Gives the texture its pixel format, with whether the device filters it.
    void setFormat(TextureResource& resource, gpu::Device::PixelFormat format) const;

    // Settles the color space of the options for a texture whose pixels reach the GPU in the format as they are, from the format when the options leave it unset. Throws `std::invalid_argument` for `DisplayP3`, which only the half floats of a `TextureImage` bring, and for `Linear` in a format of sRGB.
    static void settleColorSpace(Texture::Options& options, gpu::Device::PixelFormat format);

    // Returns the bytes an image of the size and pixel format holds, for the debug statistics.
    [[nodiscard]] static std::size_t getImageBytes(int width, int height, gpu::Device::PixelFormat format);

    // Creates a render target of the attachments with the sampling of the options, which the device checked.
    [[nodiscard]] RenderTarget createRenderTarget(int width, int height, Texture::Options options, const RenderTarget::Options& attachments);
    [[nodiscard]] RenderTarget importRenderTarget(const RenderTarget::External& images);

    // Creates a texture whose image takes the pixels of the first level of each layer with the next upload, which keeps them for later uploads when the texture is dynamic. With `mipmaps` the image holds every mip level, which the GPU generates after each upload.
    [[nodiscard]] Texture createStagedTexture(const Device::TextureData& data, Texture::Options options, bool dynamic);

    // Creates a texture whose image takes the blocks that a compression encodes on the GPU, of the shape of a dynamic image in a compressed format, and holds no value until then.
    [[nodiscard]] Texture createBlockTexture(const gpu::Device::ImageDesc& shape, Texture::Options options);

    // Makes the image of a staged texture of the shape, with every mip level when the GPU generates them.
    [[nodiscard]] GpuObject<gpu::Device::Image> createStagedImage(const Device::TextureData& data, bool mipmaps, int& mipLevels);

    // Make an object on the GPU device with what brings it back once another device replaced a lost one, a copy of its content too when `keepContent` asks for it.
    [[nodiscard]] GpuObject<gpu::Device::Image> makeImage(const gpu::Device::ImageDesc& desc, bool keepContent = true);
    [[nodiscard]] GpuObject<gpu::Device::Image> makeView(const gpu::Device::ViewDesc& desc);
    [[nodiscard]] GpuObject<gpu::Device::Buffer> makeBuffer(const gpu::Device::BufferDesc& desc, bool keepContent = true);
    template <typename Handle, typename Desc> [[nodiscard]] GpuObject<Handle> keep(Handle handle, const Desc& desc) {
        GpuObject<Handle> made = own(handle);
        objects.keep(handle, desc);
        return made;
    }

    // Sends the pixels of the textures that bring theirs through an upload again, zeros for a dynamic one, whose pixels nobody keeps, and notes the textures that came back empty.
    void restoreTextures();

    // Counts a write of a pass or a dispatch into an image, and takes the mark of an empty texture off once its image is written.
    void noteWritten(gpu::Device::Image image);

    // Wraps an object of the GPU device in its owner, which hands it to the graveyard when it goes.
    template <typename Handle> [[nodiscard]] GpuObject<Handle> own(Handle handle) const noexcept {
        return GpuObject<Handle>(graveyard, handle);
    }

    // Creates a texture that passes draw into, with the sampling of the options, which the caller checked and which give it every mip level or one.
    [[nodiscard]] Texture createTargetTexture(gpu::Device::ImageDesc shape, Texture::Options options);
};

} // namespace haylen::graphics
