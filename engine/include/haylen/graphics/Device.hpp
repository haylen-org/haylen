#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ContentCopy.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureCompression.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/UnsupportedError.hpp"

namespace haylen::core {
class JobSystem;
class SerialQueue;
class TaskHandle;
} // namespace haylen::core

namespace haylen::gpu {
class Device;
}

namespace haylen::graphics {

class ComputeProgram;
class FrameComposer;
class StreamedResource;
struct DeviceState;
struct ShaderResource;
struct TextureDisplay;

// Creates textures and render targets on the GPU device of the platform, which it owns. Every method must be called on the frame thread, and one that makes, changes or reads an object of the GPU throws `std::logic_error` on another thread before it does anything.
class Device final {
  public:
    // Receives the pixels of a render target or of a layer of a texture, or the reason they could not be read.
    using ReadCallback = std::function<void(core::Result<Image> image)>;

    // One layer of one mip level of a texture: a layer of an array, a face of a cube, a face of a cube of a cube array or a slice of a volume, in the order of `TextureData`.
    struct TextureLayer {
        int mipLevel = 0;
        int layer = 0;
    };

    // The light of a render target or of a layer of a texture as its format holds it, four floats a pixel, red, green, blue and alpha, with the top row first.
    struct TargetLight {
        int width = 0;
        int height = 0;
        std::vector<float> values{};
    };

    // Receives the light of a render target or of a layer of a texture, or the reason it could not be read.
    using LightReadCallback = std::function<void(core::Result<TargetLight> light)>;

    // Receives the bytes of a range of a buffer, or the reason they could not be read.
    using BufferReadCallback = std::function<void(core::Result<std::vector<std::uint8_t>> bytes)>;

    // Receives the path of the file that the capture tool of the GPU device wrote, or the reason the capture failed.
    using CaptureCallback = std::function<void(core::Result<std::filesystem::path> path)>;

    // How many objects of one kind the GPU context holds, out of the room it preallocated for them.
    using Pool = gpu::Device::Pool;

    // A rectangle of the pixels of a texture in whole pixels, from its top row and its left column.
    using Region = gpu::Device::Region;

    // The pixels of a texture of a type in a pixel format of the GPU device, such as the blocks of a compressed format that an app ships for its target, with one span for each mip level from the largest, each holding the rows of blocks of every layer or slice of its level tightly packed, the first layer first. The layers count the layers of an array, the six faces of a cube and six faces for each cube of a cube array, in the order +X, -X, +Y, -Y, +Z and -Z, and the depth counts the slices of a volume.
    struct TextureData {
        gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
        int width = 0;
        int height = 0;
        int layers = 1;
        int depth = 1;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;
        std::span<const std::span<const std::byte>> levels{};
    };

    // A range of the mip levels and layers of a texture that a view shows as a texture of the type, from its first mip level and layer: a flat view of a flat texture, an array view of an array or of faces of a cube or a cube array, a cube view of a cube, a cube array view of whole cubes and a volume view of every slice of a volume.
    struct TextureView {
        gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
        int mipLevel = 0;
        int mipLevels = 1;
        int layer = 0;
        int layers = 1;
    };

    // The memory that the levels of the streamed textures and meshes take, with the pages that `holdPages` counts, next to what the last frame that drew asked for within the budget and without it, with how much of that memory is pages, how many textures and meshes stream, how many of them load levels and how many of those that the frame drew get smaller levels than it asked for, since the budget holds no more.
    struct StreamingStats {
        std::size_t budget = 0;
        std::size_t bytes = 0;
        std::size_t wantedBytes = 0;
        std::size_t pageBytes = 0;
        std::size_t textures = 0;
        std::size_t meshes = 0;
        std::size_t loading = 0;
        std::size_t reduced = 0;
    };

    // The memory that the levels of the streamed textures and meshes take at most until an app sets its own budget.
    static constexpr std::size_t kStreamingBudget = std::size_t{256} * 1024 * 1024;

    // The pixels of a draw that asks for every level of a texture.
    static constexpr float kEveryLevel = std::numeric_limits<float>::infinity();

    // The device prepares the programs of its shaders one at a time on the task pool of the job system.
    Device(std::unique_ptr<gpu::Device> device, core::JobSystem& jobs);
    ~Device();

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    // The filter of every texture and sampler whose options name none, which `graphics.textureFilter` of `haylen.json` sets before the app loads anything, such as `Nearest` for an app of pixel art. The textures made before a change keep theirs.
    [[nodiscard]] Texture::Filter getDefaultFilter() const noexcept;
    void setDefaultFilter(Texture::Filter value);

    // Returns the options with the filter that a texture in the format takes: the one that they name, the one of the app, or `Nearest` in a format of floats of 32 bits, which hold data, and in any other one that the device samples only without filtering. Code that prepares an image on a worker thread settles its options here first.
    [[nodiscard]] Texture::Options settleFilter(Texture::Options options, gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8) const noexcept;

    // Creates a texture of the pixels of an image, with the mipmaps that the options keep. An image of the color space `displayP3` takes the colors that `TextureImage` gives it, converted here on the frame thread, which an image decoded on a worker thread avoids by preparing a `TextureImage` there.
    [[nodiscard]] Texture createTexture(const Image& image, Texture::Options options = {});

    // Creates a texture of an image prepared for it, the bytes of an image or the half floats of an image of Display P3, which hold colors of sRGB. An image of `TextureImage::stream` makes a streamed texture, which starts with its small levels and loads the ones that `requestLevels` asks for. A KTX2 file of one level draws with that level alone where the GPU generates no mipmaps of its format, as it never does for compressed blocks.
    [[nodiscard]] Texture createTexture(const TextureImage& image, Texture::Options options = {});

    // Creates a texture of its type from its levels in their format, which keeps mipmaps when it brings more than one level and `mipmaps` is not `false`. A texture that brings its first level alone with `mipmaps` set to `true` keeps the smaller levels that the GPU generates from it, in a format whose mipmaps the device generates. Throws `std::invalid_argument` for a format that is no format of textures, a type or a size that the device lacks, sides that hold no whole blocks, levels of another count or size, or a format that the device does not sample, does not filter as the options ask or generates no mipmaps of, with a sentence that names what is wrong and the graphics API.
    [[nodiscard]] Texture createTexture(const TextureData& data, Texture::Options options = {});

    // Creates a render target of the size with the attachments that the render target options name, whose textures sample as the texture options say. With `mipmaps` set to `true` a target of one color keeps the smaller levels that the GPU generates after each canvas or capture that draws into it, so a picture that shrinks or tilts, such as a screen on a wall of a 3D world, stays smooth. Throws `std::invalid_argument` for a size the device lacks, no color or more than four, mipmaps of more than one color or of a format whose mipmaps the device does not generate, a color format that the device does not draw into or filter, a format that is no depth format for the depth, a sample count that a format does not take, or a kept depth that the device does not sample or resolve, with a sentence that names what is wrong and the graphics API.
    [[nodiscard]] RenderTarget createRenderTarget(int width, int height, Texture::Options options = {}, const RenderTarget::Options& attachments = {});

    // Creates an image of any type that passes of a renderer draw their colors or their depth into and that draws sample, such as the shadow maps of 3D, as a texture with the name that the debug tools show it by, which samples by the filter, the one that a compute program needs `Nearest` for where it reads a format that the device does not filter. Throws `std::invalid_argument` for a shape of several samples or mip levels, one that keeps nothing, or a kind that no pass draws into. It comes back empty after the GPU device was lost, so its renderer draws it again once `follow` tells it.
    [[nodiscard]] Texture createAttachment(const gpu::Device::ImageDesc& shape, std::string_view label, Texture::Filter filter = Texture::Filter::Linear);

    // Fills the smaller levels of a render target that keeps mipmaps from what its first color holds, outside a pass, which a renderer calls once a pass of its own into the target ended, as the canvases of 2D and the captures of the frame do by themselves. A target without mipmaps takes nothing.
    void generateMipmaps(const RenderTarget& target);

    // Creates a render target over the images of an owner outside the engine, which passes draw into without owning them, so destroying the target leaves the images of their owner as they were. Draws neither sample nor read them. Throws `UnsupportedError` for images that the device does not draw into, as `gpu::Device::Capabilities::externalImages` and `foveatedImages` tell, a size it lacks and a format that it draws no attachment of, and `std::invalid_argument` for an image without a handle, a layer that it lacks, a cube without six square faces and a depth of another size than the color, with a sentence that names what is wrong.
    [[nodiscard]] RenderTarget importRenderTarget(const RenderTarget::External& images);

    // Creates a buffer of the size, which starts with zeros, or one that starts with the data and takes its size, for what the options name. Throws `std::invalid_argument` for a buffer without a size or a usage, for usages that the device lacks or that no buffer combines, such as a uniform buffer that is also a vertex buffer, for an immutable buffer without data or that copies reach, and for a stream buffer that copies reach, with a sentence that names the buffer.
    [[nodiscard]] Buffer createBuffer(std::size_t size, const Buffer::Options& options);
    [[nodiscard]] Buffer createBuffer(std::span<const std::byte> data, const Buffer::Options& options);

    // Writes bytes into a buffer at an offset that is a multiple of 4, before the passes of the frame that read them. A dynamic buffer keeps them and takes writes of whole words, and a stream buffer holds in a frame only what that frame wrote, each part once. Throws `std::invalid_argument` for an immutable buffer, a range outside the buffer or a range that is not whole words.
    void writeBuffer(const Buffer& buffer, std::size_t offset, std::span<const std::byte> data);

    // Copies bytes from a buffer that is a copy source into another one that is a copy destination, at offsets and of a size that are multiples of 4, before the passes of the frame that read them. Throws `std::invalid_argument` for buffers without those usages, a buffer and itself, or ranges outside the buffers or not of whole words.
    void copyBuffer(const Buffer& source, std::size_t sourceOffset, const Buffer& destination, std::size_t destinationOffset, std::size_t size);

    // Reads a range of a buffer that is a copy source as the frame that asks for it leaves the buffer, at an offset and of a size that are multiples of 4. The copy starts once that frame is submitted, and the callback receives the bytes on the frame thread in a later frame. Throws `std::invalid_argument` for a buffer that is no copy source or a range outside it or not of whole words.
    void readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, BufferReadCallback done, core::Lifetime owner = {});

    // Creates a texture of one color, checking the size against the device before any pixel exists.
    [[nodiscard]] Texture createTexture(int width, int height, math::Color fill, Texture::Options options = {});

    // Returns the shared 1 by 1 white texture that untextured draws use.
    [[nodiscard]] const Texture& getWhiteTexture() const noexcept;

    // Returns the white texture of one pixel of the kind, with the six faces of a cube and of one cube of a cube array, which the texture slots of that kind of a material sample when the material leaves them unset. It is made the first time it is asked for.
    [[nodiscard]] const Texture& getWhiteTexture(gpu::Device::TextureType type);

    // Tells the path of the package that the texture loaded from, which saved node trees keep, and names the texture by it.
    void setTexturePath(const Texture& texture, std::string_view path);

    // Names the texture for the debug tools and the messages of failures.
    void setTextureLabel(const Texture& texture, std::string_view label);

    // Replaces the pixels and size of an existing texture. Every handle to it sees the new contents from the next draw, and a dynamic texture stays dynamic.
    void replaceTexture(const Texture& texture, const Image& image);

    // Replaces the image of a texture with one prepared for it, such as an asset that reloads, which streams from then on when the image does. Throws `std::invalid_argument` as `replaceTexture` does, and for half floats in place of a dynamic texture.
    void replaceTexture(const Texture& texture, const TextureImage& image);

    // Asks for the levels of a streamed texture that a draw of the frame samples, by how many pixels of the screen the whole width of the texture covers, coordinates from 0 to 1, so a texture that repeats counts one repeat. The largest answer of a frame counts, and a texture that no draw asks for keeps its levels until others need their memory. `retain` asks for every level, and a texture that does not stream takes nothing. Several threads may ask at once.
    void requestLevels(const Texture& texture, float pixels = kEveryLevel) noexcept;

    // Loads the larger levels of a resource, such as a mesh of a model with its levels of detail, as its draws ask for them, within the budget that it shares with the streamed textures, until the resource answers that nothing holds it. The resource shows its smallest start.
    void addStreamedResource(std::shared_ptr<StreamedResource> resource);

    // Sets the most memory that the levels of the streamed textures and meshes take, those that replace others included, in bytes. The small levels of every texture, whose sides have at most 64 pixels, and the lowest level of every mesh always stay.
    void setStreamingBudget(std::size_t bytes);
    [[nodiscard]] StreamingStats getStreaming() const noexcept;

    // The most memory that everything streamed takes now, which is the budget, or less for a while after `releaseLevels`.
    [[nodiscard]] std::size_t getStreamingLimit() const noexcept;

    // Counts bytes of pages that a renderer streams and lets go of by itself, such as those of the point clouds of 3D, into the memory that is streamed, so the levels of the textures and meshes keep to the rest of the budget. The renderer asks `getStreamingLimit` in each frame how much there is to share.
    void holdPages(std::size_t bytes) noexcept;
    void releasePages(std::size_t bytes) noexcept;

    // Whether levels are on their way or arrived since the last frame, which a frame then shows.
    [[nodiscard]] bool isStreaming() const noexcept;

    // Whether a streamed resource waits for its smallest levels, which its file brings back after the GPU device was lost, so it cannot draw yet.
    [[nodiscard]] bool isRestoringLevels() const noexcept;

    // Shows the levels that arrived and, after a frame that drew, starts to load what it asked for. The engine calls it once per frame, after the frame was submitted.
    void streamLevels(bool drew);

    // Gives back at once the memory of the larger levels of the streamed textures and meshes that the last frame did not draw, or of all of them, and keeps them to half of the memory they held for a while, as a low memory warning of the system asks.
    void releaseLevels(bool every);

    // Shows a frame of a buffer of the platform, such as a frame of a camera that a plugin pushes, in a flat dynamic texture in place of its image, until an image of pixels replaces it. The GPU device imports the frame without a copy of its pixels on the CPU, and the GPU converts it into an image of the texture in the frame that it arrives, of the size of the frame, in RGBA of 8 bits or in half floats for 10-bit video, which the texture keeps for the next frames of that size and which every renderer samples as any other image. The buffer goes back to its producer once the GPU read it. Throws `std::invalid_argument` for a texture that is no flat dynamic texture, a frame larger than the textures of the device, of a kind of buffer that the graphics API of the device does not import or of a format outside `getFrameFormats`, whose message names the kind or the format and the API, and runs the release of the frame before it throws.
    void replaceTexture(const Texture& texture, gpu::Device::ExternalFrame&& frame);

    // The sentence that refuses a frame of a kind of buffer that a graphics API does not import or of a format that it does not draw, which names the kind or the format and the API.
    [[nodiscard]] static std::string getFrameRefusal(gpu::Api api, gpu::FrameKind kind);
    [[nodiscard]] static std::string getFrameRefusal(gpu::Api api, gpu::FrameFormat format);

    // The formats of the frames that a device with the capabilities shows, as the bits of `gpu::Device::Capabilities::frameFormats`: those that it imports and whose images it draws the conversion into, which leaves out 10-bit video on a device that draws no half floats.
    [[nodiscard]] static std::uint8_t getFrameFormats(const gpu::Device::Capabilities& capabilities) noexcept;

    // Creates a texture whose pixels change in place with `updateTexture`, such as an image an app paints each frame. Its pixels reach the GPU with the next upload.
    [[nodiscard]] Texture createDynamicTexture(const Image& image, Texture::Options options = {});
    [[nodiscard]] Texture createDynamicTexture(int width, int height, math::Color fill, Texture::Options options = {});

    // Creates a texture of the type and the size of the data, which brings no levels, with every pixel of every layer of one color in the formats `Rgba8` and `Rgba8Srgb` and with zeros in every other one, which takes no color, checking the shape against the device before any pixel exists. A texture keeps mipmaps as a texture of an image does, and a dynamic one when `mipmaps` is `true`, which the GPU generates.
    [[nodiscard]] Texture createTexture(const TextureData& shape, math::Color fill, Texture::Options options = {});
    [[nodiscard]] Texture createDynamicTexture(const TextureData& shape, math::Color fill, Texture::Options options = {});

    // Creates a dynamic texture of any type from the pixels of its first level in an uncompressed format, whose layers change in place with `updateTexture`. With `mipmaps` set to `true` the GPU generates its smaller levels after each upload. Throws `std::invalid_argument` as `createTexture` does, and for data of more than one level.
    [[nodiscard]] Texture createDynamicTexture(const TextureData& data, Texture::Options options = {});

    // Creates a storage texture of the type, the size and the format of the shape, which brings no levels, flat, an array or a volume, with every mip level down to one pixel when `mipmaps` is `true`, which dispatches of compute programs write one mip level at a time through their storage images and draws and dispatches sample like any texture. Its pixels hold no value until a dispatch writes them. Throws `std::invalid_argument` on a device without compute programs, for a type that is no flat texture, array or volume, a size that the device lacks, levels, or a format that the device does not write from compute programs or does not filter as the options ask, with a sentence that names what is wrong and the graphics API.
    [[nodiscard]] Texture createStorageTexture(const TextureData& shape, Texture::Options options = {});

    // Creates a view of a range of the mip levels and layers of a texture, which samples as a texture of the type of the view, with the sampling of its texture, and keeps its texture alive. Once the texture takes another image, such as a file that changed in development or a video of another size, the view shows the part of its range that the new image holds, and an image that holds none of it is refused. Throws `std::invalid_argument` on a device without views, for a type that the texture has no view of, a range that the texture does not hold, or a texture that is a view, that streams its levels or that holds the state of a simulation.
    [[nodiscard]] Texture createView(const Texture& texture, const TextureView& view);

    // Creates a dynamic texture of one channel of half floats, such as the signed distance field of a glyph atlas, which every GPU filters without the steps of a byte. Its `updateTexture` takes the bytes of the halves.
    [[nodiscard]] Texture createDynamicDistanceTexture(int width, int height, std::span<const std::uint16_t> distances, Texture::Options options = {});

    // Replaces every pixel of a dynamic texture, keeping its size.
    void updateTexture(const Texture& texture, std::span<const std::uint8_t> pixels);

    // Takes every pixel of a dynamic texture, of which only the region changed since its last update, such as the place of a glyph that an atlas added. The device keeps the pixels of the region, and a texture that changes several times before the next upload sends once the smallest region that holds every change, from the pixels of its last update, so the GPU receives only the pixels that changed.
    void updateTexture(const Texture& texture, std::span<const std::uint8_t> pixels, Region changed);

    // Takes every pixel of one layer of a dynamic texture, a layer of an array, a face of a cube or a slice of a volume, of which only the region changed, the way the other forms take the pixels of a flat texture.
    void updateTexture(const Texture& texture, int layer, std::span<const std::uint8_t> pixels, Region changed);

    // Replaces the pixels of a region of one layer of a dynamic texture from the pixels of the region alone, such as a glyph or a tile that a plugin holds without the image around it. The rows of the region start `rowBytes` apart, 0 for rows without a gap between them. Regions that change before the next upload go to the GPU each on its own. Throws as `updateTexture` does, and `std::invalid_argument` for rows shorter than the region and for pixels that end before its last row does.
    void updateTextureRegion(const Texture& texture, int layer, std::span<const std::uint8_t> pixels, Region region, std::size_t rowBytes = 0);

    // The bytes of the pixels of a region of the first mip level of the texture, whose rows follow each other without a gap.
    [[nodiscard]] static std::size_t getRegionBytes(const Texture& texture, Region region) noexcept;

    // Adds the regions of the dynamic textures that changed since the last upload to the writes of the frame and returns how many bytes they take. The frame composer calls it once per frame, before the passes, and hands the GPU device every write of the frame in one call, since the device takes the images of a frame at once. The pixels of the writes stay until `finishUploads`.
    std::size_t gatherUploads(std::vector<gpu::Device::ImageWrite>& writes);

    // Generates the mip levels of the textures whose GPU makes them and converts the new frames of streams, once the GPU device took the writes of the frame.
    void finishUploads();

    // The name of the graphics API the device draws through, from `core::EnumNames<gpu::Api>`: `metal`, `direct3D12`, `direct3D11`, `vulkan`, `openGl`, `openGlEs`, `webGl2`, `webGpu`, `port` for the device of a port, or `none` where nothing draws, such as the headless platform of tests.
    [[nodiscard]] std::string_view getApiName() const;

    // The time that the GPU took for the last frame that it finished, with the number of the frame, by which a reader hears each time once. It lags the frame that runs by a frame or two, or nothing where the GPU device does not measure it, as its capability `gpuTiming` tells.
    [[nodiscard]] std::optional<gpu::Device::GpuFrameTime> getGpuFrameTime() const noexcept;

    // Measures how long the GPU takes for each pass of the frames that begin from now on, or stops measuring. A GPU device without the capability `passTiming` measures nothing. The debug plugin turns it on for whoever asks for the times, since the queries cost the GPU a little.
    void setPassTiming(bool enabled);

    // The time that the GPU took for each pass of the last frame that it finished, in their order, or nothing while no pass is measured. The labels stay until the next frame begins.
    [[nodiscard]] std::span<const gpu::Device::PassTime> getPassTimes() const noexcept;

    // The seconds from the moment the platform read the input of the last frame that the window showed until the display showed it, or nothing where the graphics API does not report when its frames reach the display. Metal, Direct3D 12, Direct3D 11 and Vulkan with `VK_GOOGLE_display_timing` report it.
    [[nodiscard]] std::optional<double> getInputAge() const noexcept;

    // The name of the GPU the device runs on, as its graphics API reports it: the name of the Metal device, the description of the DXGI adapter behind Direct3D 11 and 12, the name of the physical device of Vulkan, the `GL_RENDERER` string of OpenGL, OpenGL ES and WebGL2, and the adapter info of WebGPU. It is empty where the API reports none, such as on the headless platform of tests.
    [[nodiscard]] std::string getAdapterName() const;
    [[nodiscard]] int getMaxTextureSize() const noexcept;

    // Fills `pools` with how many images, buffers, samplers, programs and pipelines exist, out of the room the GPU device holds for them, in the storage it holds.
    void readPools(std::vector<Pool>& pools) const;

    // The seconds of frames that the GPU device holds memory for later that no frame takes before the device gives it back.
    static constexpr double kTrimDelay = 2.0;
    static constexpr double kLongestTrimDelay = 64.0;

    // Ends the frame of the device: it lets go of the textures that the frame kept and destroys the GPU resources whose last handle was released, at a point where no pending draw can use them.
    void collectGarbage();

    // Follows the memory that the GPU device holds for later through the seconds of a frame, and trims the device once no frame took some of that memory for `kTrimDelay`, so what a burst of loads and releases left behind goes back to the system, also while other frames go on uploading, such as those of a video. Memory that comes back right after a trim is what the frames take in turns, so the next trim waits twice as long as that one did, up to `kLongestTrimDelay`, and steady frames trim nothing.
    void followSpareMemory(double seconds);

    // The seconds of frames without a new program before the shaders let go of the code that they decoded.
    static constexpr double kCodeKeepDelay = 2.0;

    // Follows the programs that the shaders make through the seconds of a frame, and lets go of the code that their packages keep decoded once `kCodeKeepDelay` passed without a new one, so the programs of a burst share that code and an app that made its programs holds none of it.
    void followShaderCode(double seconds);

    // The seconds of frames without a new pipeline before the device writes the ones that it compiled, and the most seconds that a pipeline waits for the write while others keep compiling.
    static constexpr double kPipelineWriteDelay = 3.0;
    static constexpr double kPipelineWriteLimit = 30.0;

    // Follows the rounds of `releaseIdlePipelines`, at the end of which the pipelines of the shaders beyond `getPipelineLimit` that no draw asked for in a whole round leave, the longest idle first, and the pipelines that the GPU device compiles through the seconds of a frame, and writes them into the cache folder of the app once `kPipelineWriteDelay` passed without a new one or `kPipelineWriteLimit` passed since the first, so the next start takes them from there while a frame that compiled nothing writes nothing.
    void followPipelines(double seconds);

    // The seconds of frames of a round, in which each pipeline of a shader notes whether a draw asked for it.
    static constexpr double kPipelineRound = 60.0;

    // The share of the memory of the device that the pipelines of the shaders may take, and the bytes that the driver takes for one, as a tile GPU of a tablet shows.
    static constexpr std::uint64_t kPipelineShare = 16;
    static constexpr std::uint64_t kPipelineBytes = std::uint64_t{640} * 1024U;

    // The memory of a device that tells none, as a browser does.
    static constexpr std::uint64_t kUsualMemory = std::uint64_t{2} * 1024U * 1024U * 1024U;

    // How many pipelines of the shaders stay while no draw asks for them, by the memory of the device. The pipelines that draw stay beyond it.
    [[nodiscard]] std::size_t getPipelineLimit() const noexcept;

    // Gives back the pipelines of the shaders that no draw asked for in a whole round, so for one to two minutes of frames, as a low memory warning of the system asks. A draw that needs one again makes it from its program, which stays, as fast as the driver finds what it compiled before.
    void releaseIdlePipelines();

    // Writes the pipelines that compiled since the last write at once on the I/O pool, as the app does when it goes to the background, and `finishPipelines` also waits for the write, as the engine does when it stops.
    void keepPipelines();
    void finishPipelines();

    // Gives back at once the memory that the GPU device holds for later, after the resources whose last handle was released, as a low memory warning of the system or the app asks.
    void trim();

    // The bytes of memory that the GPU device holds for later beyond what its objects take.
    [[nodiscard]] std::size_t getSpareBytes() const noexcept;

    // Reads the pixels of a render target as the frame that asks for them renders it, with straight colors and the top row first. The copy starts once that frame is submitted and the GPU finishes it without the frame thread waiting, where the graphics API allows, and the callback receives the image on the frame thread in a later frame, after the task pool turned the copy into straight colors. A read whose owner ended by then never calls back, and neither does a capture.
    void readTarget(const RenderTarget& target, ReadCallback done, core::Lifetime owner = {});

    // Reads the light of a render target the way `readTarget` reads its pixels, with every channel as the format of the target holds it, above 1, below 0, infinite or not a number, premultiplied by its alpha as the target holds it, such as the light of a 3D view in a target of half floats before any tone mapping. A target of 8 bits gives its bytes over 255. A read whose owner ended by then never calls back.
    void readTargetLight(const RenderTarget& target, LightReadCallback done, core::Lifetime owner = {});

    // Reads the pixels of one layer of a texture of any kind and any color format, a compressed one too, with straight colors and the top row first, the way `readTarget` reads those of a render target. The GPU draws the layer into a target of 8 bits a channel at the end of the frame that asks, after the passes that render into textures, so a texture that the frame draws or updates reads as the frame leaves it. Each channel clamps to a byte, the colors of a format of sRGB keep its curve, and a channel that the format lacks reads as zero, and alpha as one. Throws `std::invalid_argument` for a texture that is not valid or that holds depth, and for a level or a layer that the texture does not have.
    void readTexture(const Texture& texture, TextureLayer place, ReadCallback done, core::Lifetime owner = {});

    // Reads the light of one layer of a texture the way `readTexture` reads its pixels, with every channel exactly as the format of the texture holds it, above 1, below 0 or infinite, such as the half floats of an environment or the data that a renderer keeps in a texture. A format of 8 bits a channel gives its bytes over 255.
    void readTextureLight(const Texture& texture, TextureLayer place, LightReadCallback done, core::Lifetime owner = {});

    // Receives the compressed texture, or the reason it could not be made.
    using CompressCallback = std::function<void(core::Result<Texture> texture)>;

    // Tells whether the device compresses the texture with the options, and the format that the compressed texture takes or the sentence that says why the device cannot, such as one that runs no compute programs, where the app samples the texture as it is. Throws `std::invalid_argument` for a texture and options that no device compresses: a texture that is not valid, that holds depth or that is compressed already, a volume, one that streams its levels, sides that are no multiples of 4, a format that no program encodes, mipmaps that the texture lacks, and a target of another shape or that no compression made.
    [[nodiscard]] TextureCompression::Support getCompressionSupport(const Texture& texture, const TextureCompression& options = {}) const;

    // Compresses the colors or values of a texture of any kind but a volume into the blocks of a compressed format on the GPU, such as a painting of the person or the capture of a probe, and hands over the texture that holds them once a frame copied its last block, on the frame thread. The texture is read as the frame that asks leaves it, so it may change or go after that, and a bounded number of blocks compresses in each frame, those of 512 by 512 pixels. A lost device takes the blocks with it, so the texture comes back empty and `graphicsRestored` names it, and the app compresses into it again as the `target` of the options. A compression whose owner ended by then never calls back. Throws `std::invalid_argument` as `getCompressionSupport` does, and `std::runtime_error` with the reason on a device that does not compress the texture this way.
    void compressTexture(const Texture& texture, const TextureCompression& options, CompressCallback done, core::Lifetime owner = {});

    // Encodes the blocks of the frame. The composer calls it once per frame, after the passes of the frame that render into textures.
    void drawCompressions();

    // Returns how many compressions have not reached their callback yet.
    [[nodiscard]] std::size_t getPendingCompressionCount() const noexcept;

    // Draws one layer of one mip level of a texture of any kind and any format, a depth too, over the whole of a render target of one color of the format `Rgba8`, whatever its size, at the start of the frame that the app draws now, with the channels and the range of values of the display. The nearest pixel of the level shows, and colors in linear light take the curve of sRGB while they show as colors. Throws `std::invalid_argument` for a texture or a target that is not valid, for the frames of a stream of the system, for a range whose low value is not below its high one, and for a level or a layer that the texture does not have or did not load.
    void displayTexture(FrameComposer& composer, const Texture& texture, const TextureDisplay& display, const RenderTarget& picture);

    // Throws the `std::invalid_argument` that `displayTexture` throws for a texture that it cannot show with the display.
    static void validateDisplay(const Texture& texture, const TextureDisplay& display);

    // Fills the list with every texture of the device that lives, those of render targets, views and renderers included, in the order they were made and in the storage that the list holds.
    void readTextures(std::vector<Texture>& textures) const;

    // Clears the images that start at zero and that no frame cleared yet, such as the states of a new simulation. The composer calls it once per frame, before its first pass.
    void drawImageClears(FrameComposer& composer);

    // Draws the layers of the textures that the frame asked to read into the targets that `processReads` copies. The composer calls it once per frame, after the passes of the frame that render into textures.
    void drawTextureReads();

    // Copies the small ranges of buffers that the frame asked to read into one buffer, which `processReads` reads once for all of them. The composer calls it once per frame, right before the commit.
    void gatherReads();

    // Starts the copies the frame asked for, and hands over the finished ones and the textures whose compression finished. The engine calls it once per frame, after the frame was submitted.
    void processReads(core::JobSystem& jobs);

    // Drops every read and every compression that has not reached its callback, which never runs, such as when the app stops.
    void cancelReads() noexcept;

    // Returns how many reads have not reached their callback yet.
    [[nodiscard]] std::size_t getPendingReadCount() const noexcept;

    // The tool of the graphics API that captures the frames of the GPU device, such as the frame capture of Metal or RenderDoc, or none with what is missing and how to get it.
    [[nodiscard]] gpu::Device::CaptureSupport getCaptureSupport() const;

    // Records every command of the GPU device into a capture of its capture tool from now until the number of frames was submitted, at the path without its extension, which the tool adds, and hands the path of the file to the callback on the frame thread once the last of them was submitted. Throws `std::invalid_argument` for fewer than one frame, `std::logic_error` while another capture records, and `std::runtime_error` when the device has no capture tool, with what is missing, or the tool refuses to start.
    void captureFrames(int frames, const std::filesystem::path& path, CaptureCallback done, core::Lifetime owner = {});
    [[nodiscard]] bool isCapturing() const noexcept;

    // Counts the frame of a capture that records and ends the capture after its last frame. The engine calls it once per frame, after the frame was submitted.
    void processCapture();

    // Ends the capture that records and drops its callback, which never runs, such as when the app stops.
    void cancelCapture() noexcept;

    [[nodiscard]] gpu::Device& getGpu() noexcept;

    // Begin and end the native scope of a plugin on the GPU device. The frame composer calls `closeNativeScope` as a frame fails, which ends a scope that the failure left open with each of its uses in the state that the scope asked for, so the frame still ends and the next one records.
    [[nodiscard]] gpu::Device::NativeScope beginNativeScope(std::span<const gpu::Device::NativeUse> uses);
    void endNativeScope(std::span<const gpu::Device::NativeUse> left);
    void closeNativeScope();

    // Leaves a feature of drawing out for as long as the device lives, by the name that `haylen.json` gives it, such as `contours`, which the plugin that draws the feature does as it starts for an app that never draws it, so what the app makes on the device from then on keeps no data for it. The frame thread calls both.
    void leaveOut(std::string_view feature);
    [[nodiscard]] bool leavesOut(std::string_view feature) const noexcept;

    // The queue on which the GPU device prepares programs ahead, one at a time on the workers of the task pool, which live as long as the engine, so the threads that call the driver to prepare stay as few as those workers however many programs the shaders hold.
    [[nodiscard]] core::SerialQueue& getPreparations() noexcept;

    // The queue that `gpu::Device::PipelineDesc::compileQueue` names for the next pipeline of a renderer that draws without it until it compiled. The device spreads the pipelines over a few queues on the workers of the task pool, each of which runs one compilation at a time, so a renderer asks for the queue of each pipeline.
    [[nodiscard]] core::SerialQueue& getPipelineQueue() noexcept;

    // Hands every program whose code decoded since the last call to the GPU device to prepare, on the frame thread once a frame.
    void processPreparations();

    // Takes the compute programs that `ComputeProgram::isReady` started to compile one step further, on the frame thread once a frame, and tells whether one of them compiled as the call began, so an app that redraws on change draws the frame that finds it ready. A program that does not compile says why when it is asked for again.
    bool advanceCompiles();

    // Returns the sampler that every texture with the options shares, checked against the device as the options of a texture are, making it on first use. The renderers bind it with the images they sample and ask for it in every frame that does, since a sampler that no texture holds goes once no draw asked for it for a while.
    [[nodiscard]] gpu::Device::Sampler getSampler(const Texture::Options& options);

    // Returns the samples of anisotropic filtering that the texture takes on the device, those that its options ask for or those that the device chose for its filters.
    [[nodiscard]] int getAnisotropy(const Texture& texture) const noexcept;

    // The pixel format of the offscreen images that the renderers draw into before they reach the screen.
    [[nodiscard]] gpu::Device::PixelFormat getOffscreenFormat() const noexcept;

    // Keeps the texture alive until the frame ends with `collectGarbage`, once however many draws ask, so a renderer that records a draw of it in a frame keeps it until it submitted the frame, even after its last handle goes.
    void retain(const Texture& texture);

    // Make an object on the GPU device in its owner, with a copy of its description, so the object comes back under the same handle once another GPU device replaced a lost one, as `restore` does. An image or an immutable buffer comes back with its content too, from a compressed copy, unless `keepContent` is `false`, for content that its owner brings again by itself, and every other object comes back empty.
    [[nodiscard]] GpuObject<gpu::Device::Image> makeImage(const gpu::Device::ImageDesc& desc, bool keepContent = true);
    [[nodiscard]] GpuObject<gpu::Device::Image> makeView(const gpu::Device::ViewDesc& desc);
    [[nodiscard]] GpuObject<gpu::Device::Buffer> makeBuffer(const gpu::Device::BufferDesc& desc, bool keepContent = true);
    [[nodiscard]] GpuObject<gpu::Device::Sampler> makeSampler(const gpu::Device::SamplerDesc& desc);
    [[nodiscard]] GpuObject<gpu::Device::Pipeline> makePipeline(const gpu::Device::PipelineDesc& desc);
    [[nodiscard]] GpuObject<gpu::Device::Pipeline> makeComputePipeline(const gpu::Device::ComputePipelineDesc& desc);
    [[nodiscard]] GpuObject<gpu::Device::QuerySet> makeQuerySet(const gpu::Device::QuerySetDesc& desc);

    // Hears the moments of a GPU device that was lost, such as a renderer that draws again what only the GPU held or the device of an app that runs inside this one. `released` runs before the lost device goes and before the reads that wait on it fail, with the device that stands in for it, so an owner that asks for its reads again drops those. `restored` runs once the new device has every object of this one again, and makes only objects that take the handles they had. `refill` runs once every follower restored, brings the content of its owner back and makes new objects as at any other time.
    struct Follower {
        std::function<void(gpu::Device&)> released{};
        std::function<void(gpu::Device&)> restored{};
        std::function<void()> refill{};
    };
    void follow(Follower follower, const core::Lifetime& owner);

    // Content of the GPU that an object outside the graphics context keeps a copy of, such as the vertices of a mesh that changes, which writes it again through the textures and buffers of the device once another GPU device replaced a lost one.
    class Content {
      public:
        Content() = default;
        virtual ~Content() = default;
        Content(const Content&) = delete;
        Content& operator=(const Content&) = delete;
        virtual void write(Device& device) = 0;
    };

    // Follows the content for as long as something else holds it, and keeps a copy of bytes for one, which a job of the task pool compresses.
    void follow(const std::shared_ptr<Content>& content);
    [[nodiscard]] ContentCopy copyContent(std::span<const std::span<const std::byte>> parts) const;

    // Destroys a GPU device that was lost, after the reads that waited for it failed with the reason and the work of its queues ended, and keeps a lost device in its place, such as `gpu::NullDevice` that was lost. The engine plays no frame until `restore` brings the next device, and it may stop. Everything is let go of whatever a callback does, and the caller reports the failures of the callbacks and of the queues, which it returns.
    [[nodiscard]] std::vector<std::exception_ptr> releaseGpu(std::unique_ptr<gpu::Device> standIn);

    // Whether a GPU device can take the place of the lost one with every object as it was, which the same graphics API on the same GPU does while its capabilities are the same, since the renderers choose their formats, their programs and their sizes by them once.
    [[nodiscard]] bool canRestore(const gpu::Device& replacement) const;

    // Takes the GPU device that replaces the lost one and makes every object of the engine again on it under the handle it had, so nothing that holds a texture, a buffer, a shader or a pipeline changes. What the GPU alone held comes back empty: the pixels of render targets, storage textures and dynamic textures and the bytes of buffers that change.
    void restore(std::unique_ptr<gpu::Device> replacement);

    // The two halves of the steps above for a device whose GPU device forwards to that of another app, which that app replaces.
    [[nodiscard]] std::vector<std::exception_ptr> releaseObjects(gpu::Device& standIn);
    void restoreObjects();

    // Writes every content that the device follows and runs the `refill` of every follower once everything restored, and returns their failures, which the caller reports.
    [[nodiscard]] std::vector<std::exception_ptr> refill();

    // Give a live texture or buffer the image or the bytes of one that was made again from the same file, which every handle of the live one then holds.
    void restoreTexture(const Texture& live, const Texture& made);
    static void restoreBuffer(const Buffer& live, const Buffer& made);

    // Notes that a pass writes its attachments or that a dispatch writes the texture, so a texture that came back empty from another GPU device counts as filled. The passes of the composer and the dispatches note theirs, and whoever draws on the GPU device by itself notes its own.
    void noteWritten(const gpu::Device::PassDesc& pass);
    void noteWritten(const Texture& texture);

    // The number of the last write that the device noted into the texture, or into the texture that a view shows. It grows with every write of the device, so a renderer that keeps what it drew with a render target or a storage texture knows when the GPU changed it, as `TextureResource::getRevision` tells of the changes from the CPU. It is 0 for a texture that the GPU never wrote.
    [[nodiscard]] std::uint64_t getLastWrite(const Texture& texture) const noexcept;

    // The app hears it once a GPU device replaced a lost one and everything that the engine brings back is there: its shaders, its files and the textures and buffers that keep a copy of their content. The lists name what came back empty since only the GPU held it, which the app fills or draws again: the dynamic and storage textures and those without a copy, the render targets, and the dynamic buffers and those without a copy, each unless something wrote into it since or its option `announcesLoss` is off. A texture of a render target that lives is named by its target alone.
    struct GraphicsRestored {
        std::vector<Texture> textures;
        std::vector<RenderTarget> renderTargets;
        std::vector<Buffer> buffers;

        static void describe(core::TypeBuilder<GraphicsRestored>& type) {
            type.name("GraphicsRestored").category(core::TypeDescriptor::Category::Event);
        }
    };
    [[nodiscard]] GraphicsRestored describeRestored() const;

    // The app hears it once another GPU, another graphics API or the same GPU with other capabilities took the place of a lost device, for which the objects of the app were not made. The app starts again right after its listeners ran, so they save the place of the person, and `api` is the graphics API that it starts on.
    struct GraphicsChanged {
        gpu::Api api = gpu::Api::None;

        static void describe(core::TypeBuilder<GraphicsChanged>& type) {
            type.name("GraphicsChanged").category(core::TypeDescriptor::Category::Event).field<&GraphicsChanged::api>("api");
        }
    };

    // Wraps an object that a renderer made or imported on the GPU device by itself in its owner, which hands it to the graveyard of the device when it goes, so the device destroys it once no frame in flight uses it.
    template <typename Handle> [[nodiscard]] GpuObject<Handle> own(Handle handle) const noexcept;

  private:
    // A shader makes its programs on the GPU device with the graveyard of the device.
    friend class Shader;

    // A simulation makes the images of its states and copies textures into them.
    friend class TextureSimulation;

    // The render graph checks the size of the images of a frame as the device checks that of a texture.
    friend class RenderGraph;

    // A compute program that compiles in the background asks the device to go on with it.
    friend class ComputeProgram;

    // The composer and the algorithms count the passes and dispatches that wait for a frame of the GPU next to the writes of buffers.
    friend class FrameComposer;
    friend class GpuAlgorithms;

    // The plugin tells the memory of the device, which the system knows only once the platform runs.
    friend class GraphicsPlugin;

    // Compiles as many pipelines side by side in the background as the workers and the memory of the device in bytes carry, and keeps as many idle ones as that memory carries.
    void setPipelineMemory(std::uint64_t memory);

    // Keeps a compute program until its compile in the background ended, once however many frames ask for it.
    void followCompile(const ComputeProgram& program);

    // Notes that the shader decodes code of its package, which `followShaderCode` lets go of later.
    void keepShaderCode(const ShaderResource& shader);

    // Keeps a program whose code decodes on the queue of preparations, which `processPreparations` hands to the GPU device once it decoded.
    void prepareDecoded(const std::shared_ptr<ShaderResource>& shader, std::string program, core::TaskHandle decode);

    // What the frame thread owns here, as the sentence of a refused call starts.
    static constexpr std::string_view kOwnedObjects = "The textures, render targets and buffers of the GPU are made, changed and read";

    // Throws `std::logic_error` when another thread than the one of the frames makes, changes or reads an object of the GPU.
    static void checkThread();

    // Throws unless the texture is dynamic, takes pixels and has the layer, and the region holds pixels inside it.
    static void checkUpdate(const Texture& texture, int layer, Region region);

    static void validateSize(int width, int height, int limit);
    static void validateReadTarget(const RenderTarget& target);
    static void validateReadTexture(const Texture& texture, TextureLayer place);

    // Checks that the texture holds the layer, for the use that the sentence of a refused call names, such as "a read".
    static void validateLayer(const Texture& texture, TextureLayer place, std::string_view use);
    void validateBuffer(std::size_t size, bool data, const Buffer::Options& options) const;
    void validateBufferSize(std::size_t size) const;
    void validateFill(const TextureData& shape, math::Color fill) const;
    [[nodiscard]] static bool isFilledWithColors(gpu::Device::PixelFormat format) noexcept;
    static void validateRange(const Buffer& buffer, std::size_t offset, std::size_t size, std::string_view action, bool wholeWords);
    static void validateDistances(int width, int height, std::span<const std::uint16_t> distances, int limit);
    void validateData(const TextureData& data, Texture::Options options) const;
    void validateShape(const TextureData& data) const;
    void validateStorage(const TextureData& shape, Texture::Options options) const;
    void validateSampling(gpu::Device::PixelFormat format, Texture::Options options) const;
    [[nodiscard]] static std::vector<std::uint8_t> fillLayers(const TextureData& shape, math::Color fill);
    void validateView(const Texture& texture, const TextureView& view) const;
    void validateAttachments(const RenderTarget::Options& attachments) const;
    void validateExternal(const gpu::Device::ExternalImage& image) const;
    static void validateReplaced(const TextureResource& texture);
    void validateTargetMipmaps(const RenderTarget::Options& attachments) const;
    void validateSamples(gpu::Device::PixelFormat format, int samples) const;
    [[nodiscard]] static std::string_view getDepthResolveName(gpu::Device::DepthResolve mode) noexcept;

    // What the callbacks of the reads hear once the GPU device was lost before they finished.
    static constexpr std::string_view kLostRead = "The graphics device was lost before the read finished. Read again once the app drew on the new one.";

    // What the callback of a compression hears once the GPU device was lost before it finished.
    static constexpr std::string_view kLostCompression = "The graphics device was lost before the compression finished. Compress again once the app drew on the new one.";

    // What the callback of a capture hears once the GPU device that it recorded was lost.
    static constexpr std::string_view kLostCapture = "The graphics device was lost while the capture recorded its frames. Capture again once the app drew on the new one.";

    [[nodiscard]] Texture makeTexture(const TextureImage& image, Texture::Options options);

    // Moves the image of a texture that was just made into one that lives, with its shape, its copy and what it still waits to upload.
    void takeImage(const std::shared_ptr<TextureResource>& texture, TextureResource& made);

    // Makes the views of a texture again over the image that took the place of its own. A view of levels or layers that the new image lacks keeps showing nothing.
    void requireViews(const TextureResource& resource, int mipLevels, int layers) const;
    void renewViews(const TextureResource& resource);
    [[nodiscard]] static gpu::Device::ViewDesc getShownRange(const gpu::Device::ViewDesc& asked, const TextureResource& texture) noexcept;

    // Runs the release of a frame that the device refuses, which the frame then no longer holds.
    static void releaseFrame(gpu::Device::ExternalFrame& frame);

    // The words for each kind of buffer of `gpu::FrameKind`, in its order, which the refusals of frames name.
    static constexpr std::array<std::string_view, 6> kFrameKindPhrases{"the pixel buffers of Apple platforms", "the IOSurfaces of Apple platforms", "the hardware buffers of Android", "the video frames of a web page", "the shared textures of Direct3D", "the DMA-BUFs of Linux"};

    // The words for each format of `gpu::FrameFormat`, in its order, which the refusals of frames name.
    static constexpr std::array<std::string_view, 4> kFrameFormatPhrases{"frames of RGBA pixels", "frames of BGRA pixels", "frames of 8-bit video in two planes", "frames of 10-bit video in two planes"};

    std::unique_ptr<DeviceState> state;
};

} // namespace haylen::graphics
