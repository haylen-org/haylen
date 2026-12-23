#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "graphics/CaptureRequest.hpp"
#include "graphics/ImageClears.hpp"
#include "graphics/Readbacks.hpp"
#include "graphics/ResourceGraveyard.hpp"
#include "graphics/SamplerCache.hpp"
#include "graphics/StreamFrames.hpp"
#include "graphics/Streaming.hpp"
#include "graphics/TextureReads.hpp"
#include "graphics/TextureUploads.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class ShaderPackage;
class TextureResource;
struct ShaderResource;

// The private state of a graphics device: the GPU device, the queues of the preparations of its programs and of the compilations of its pipelines, the graveyard of its objects, its samplers, the uploads of dynamic textures, the levels of streamed ones, the conversions of the frames of streams, the reads with the textures they draw first, the images that start at zero, the capture, the textures that renderers keep for the frame, the white textures and the memory it holds for later, with the steps that make the images of textures and render targets.
struct DeviceState {
    DeviceState(std::unique_ptr<gpu::Device> device, core::JobSystem& jobs) : gpu(std::move(device)), preparations(jobs, core::JobSystem::Pool::Task), pipelineCompiles(jobs, core::JobSystem::Pool::Task), pipelineWrites(jobs, core::JobSystem::Pool::Io), samplers(*gpu), streaming(jobs) {}

    std::unique_ptr<gpu::Device> gpu;

    // The drivers of some GPU devices keep memory for every thread that calls them, which the end of the thread never gives back, so programs prepare one at a time on the workers of the task pool, which live as long as the engine, and never on the I/O pool, whose idle workers end and whose bursts start a worker for each waiting job.
    core::SerialQueue preparations;

    // The pipelines that compile in the background take a queue of their own, since the frame thread waits for decodes on the queue of preparations and would otherwise wait behind slow pipelines.
    core::SerialQueue pipelineCompiles;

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
    TextureUploads uploads;
    StreamFrames streams;
    Streaming streaming;
    Readbacks readbacks;
    TextureReads textureReads;
    ImageClears imageClears;
    CaptureRequest capture;
    Texture white;

    // The white textures of the other kinds, by `gpu::Device::TextureType`, made when a material first samples one.
    std::array<Texture, core::EnumNames<gpu::Device::TextureType>::kNames.size()> whites;
    std::uint32_t nextTextureId = 1;

    // Every texture of the device that lives, and how many of them the list holds before it lets go of the ones that went.
    std::vector<std::weak_ptr<TextureResource>> textures;
    std::size_t textureRoom = kTextureRoom;
    static constexpr std::size_t kTextureRoom = 256;

    // Gives a new texture its id and lists it with the others.
    void addTexture(const std::shared_ptr<TextureResource>& resource);

    // The features of drawing that the app leaves out, by their names in `haylen.json`.
    std::vector<std::string> leftOut;
    gpu::Device::PixelFormat offscreenFormat = gpu::Device::PixelFormat::Rgba8;

    // The textures that renderers keep alive until the frame that draws them ends, each once, by the frame of the device.
    std::vector<std::shared_ptr<TextureResource>> retained;
    std::uint64_t frame = 1;

    // The memory that the GPU device held for later at the last frame, and the seconds of frames since it last grew, while a trim waits for it to stop growing.
    std::size_t spare = 0;
    std::optional<double> sinceSpareGrew;

    // How many pipelines the GPU device had compiled at the last frame and at the last write of them, and the seconds of frames since the last one compiled and since the first one that no write holds.
    std::uint64_t pipelinesCompiled = 0;
    std::uint64_t pipelinesWritten = 0;
    double sinceLastPipeline = 0.0;
    double sinceUnwrittenPipeline = 0.0;

    // Creates the image of a texture, with its mipmaps when asked for, and counts the bytes and the mip levels they hold.
    [[nodiscard]] gpu::Device::Image createTextureImage(const Image& image, bool mipmaps, std::size_t& bytes, int& mipLevels);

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

    // Makes the image of a staged texture of the shape, with every mip level when the GPU generates them.
    [[nodiscard]] gpu::Device::Image createStagedImage(const Device::TextureData& data, bool mipmaps, int& mipLevels);

    // Wraps an object of the GPU device in its owner, which hands it to the graveyard when it goes.
    template <typename Handle> [[nodiscard]] GpuObject<Handle> own(Handle handle) const noexcept {
        return GpuObject<Handle>(graveyard, handle);
    }

    // Creates a texture that passes draw into, with the sampling of the options, which the caller settled and which give it every mip level or one.
    [[nodiscard]] Texture createTargetTexture(gpu::Device::ImageDesc shape, Texture::Options options);
};

} // namespace haylen::graphics
