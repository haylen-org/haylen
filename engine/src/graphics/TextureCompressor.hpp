#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureCompression.hpp"

namespace haylen::core {

class FailureList;

} // namespace haylen::core

namespace haylen::graphics {

class TextureReads;
struct DeviceState;

// Compresses the pixels of textures on the GPU. The frame that asks copies every layer of the source into flat images as the frame leaves it, compute programs encode a bounded number of blocks in each frame into one buffer, from the frame in which their encoder compiled in the background, and the blocks reach the compressed texture together once the last one is encoded, so a large texture holds no frame up and a texture that takes new blocks changes at once.
class TextureCompressor final {
  public:
    // The format that the source compresses into on a device with the capabilities, or why it compresses into none. Throws `std::invalid_argument` for a source or a target that no device compresses this way.
    [[nodiscard]] static TextureCompression::Support getSupport(const Texture& source, const TextureCompression& options, const gpu::Device::Capabilities& capabilities);

    // The mip levels that the compressed texture of the source keeps.
    [[nodiscard]] static int getMipLevels(const Texture& source, const TextureCompression& options) noexcept;

    // Queues the source for the frame, whose blocks go into the mip levels of the target, a texture of `DeviceState::createBlockTexture` of its shape.
    void compress(Device& device, const Texture& source, const Texture& target, bool alpha, Device::CompressCallback done, core::Lifetime owner);

    // Copies the sources that wait and encodes the blocks of the frame, once the passes that render into textures ran.
    void draw(Device& device, DeviceState& state, TextureReads& reads);

    // Hands over the textures whose blocks the submitted frame copied, and the reasons of the compressions that failed in it.
    void finish();

    // Hands the reason to every callback that waits.
    void failAll(const std::string& reason, core::FailureList& failures);

    void cancel() noexcept;

    // Lets go of the programs and the buffers, before the device that owns them goes.
    void clear() noexcept;

    [[nodiscard]] std::size_t getPendingCount() const noexcept {
        return jobs.size() + finished.size();
    }

  private:
    // A format that a program encodes, which its form of sRGB shares, and whether its blocks hold the alpha.
    struct Encoder {
        gpu::Device::PixelFormat format;
        std::string_view program;
        bool alpha;
    };

    // The blocks of one layer of one mip level, with where its rows start in the buffer of the blocks, in bytes.
    struct Region {
        int layer = 0;
        int level = 0;
        int width = 0;
        int height = 0;
        std::size_t offset = 0;
    };

    struct Job {
        Texture source;
        Texture target;
        const Encoder* encoder = nullptr;
        Device::CompressCallback done;
        core::Lifetime owner;
        std::vector<Region> regions{};

        // Why the compression failed, which one that works has none of.
        std::optional<core::Failure> failure{};

        // Whether the pixels hold colors multiplied by their alpha, whether they are linear light that the blocks hold encoded with the curve of sRGB, and whether the blocks hold their alpha.
        bool premultiplied = false;
        bool curved = false;
        bool alpha = false;

        // The flat images of the layers with their mip levels, which the encoder reads, the buffer that takes the blocks, the program of the encoder and its pipeline, which stays without a value until the program compiled.
        std::vector<GpuObject<gpu::Device::Image>> layers{};
        GpuObject<gpu::Device::Buffer> blocks{};
        std::optional<ComputeProgram> program{};
        gpu::Device::Pipeline pipeline{};

        // The first region and row of blocks that no dispatch encoded.
        std::size_t region = 0;
        int row = 0;
    };

    // The uniform block `compression_params` of the programs, with the bytes that bring the next one to the alignment of the ranges of a uniform buffer.
    struct Params {
        std::array<std::int32_t, 4> level{};
        std::array<std::int32_t, 4> blocks{};
        std::array<std::int32_t, 4> modes{};
        std::array<std::int32_t, (gpu::Device::kUniformBufferAlignment / sizeof(std::int32_t)) - 12> spare{};
    };

    // A dispatch over whole rows of blocks of one region of a job.
    struct Run {
        const Job* job = nullptr;
        int layer = 0;
        int groupsX = 0;
        int groupsY = 0;
    };

    // The slots of the image, its sampler, the uniform block and the buffer of the blocks in every program.
    static constexpr std::size_t kImageSlot = 0;
    static constexpr std::size_t kSamplerSlot = 0;
    static constexpr std::size_t kParamsSlot = 0;
    static constexpr std::size_t kTargetSlot = 0;

    // Every program encodes a workgroup of this many blocks along each side.
    static constexpr int kGroup = 8;
    static constexpr int kBlockSide = 4;

    // The most blocks that a frame encodes, those of 512 by 512 pixels, which a modest GPU does in a few milliseconds, and the most dispatches that they take.
    static constexpr int kFrameBlocks = 16384;
    static constexpr std::size_t kFrameRuns = 64;

    static constexpr std::array<Encoder, 11> kEncoders{{
        {gpu::Device::PixelFormat::Bc1, "compression_bc_color", false},
        {gpu::Device::PixelFormat::Bc3, "compression_bc_color", true},
        {gpu::Device::PixelFormat::Bc4, "compression_bc_channel", false},
        {gpu::Device::PixelFormat::Bc5, "compression_bc_channel", false},
        {gpu::Device::PixelFormat::Bc6hUfloat, "compression_bc_light", false},
        {gpu::Device::PixelFormat::Bc7, "compression_bc_smooth", true},
        {gpu::Device::PixelFormat::Etc2Rgb8, "compression_etc_color", false},
        {gpu::Device::PixelFormat::Etc2Rgba8, "compression_etc_color", true},
        {gpu::Device::PixelFormat::EacR11, "compression_etc_channel", false},
        {gpu::Device::PixelFormat::EacRg11, "compression_etc_channel", false},
        {gpu::Device::PixelFormat::Astc4x4, "compression_astc", true},
    }};

    // The formats of each kind of texture, the best one first, which a device takes the first of that it copies blocks into.
    static constexpr std::array<gpu::Device::PixelFormat, 1> kLightFormats{gpu::Device::PixelFormat::Bc6hUfloat};
    static constexpr std::array<gpu::Device::PixelFormat, 2> kChannelFormats{gpu::Device::PixelFormat::Bc4, gpu::Device::PixelFormat::EacR11};
    static constexpr std::array<gpu::Device::PixelFormat, 2> kPairFormats{gpu::Device::PixelFormat::Bc5, gpu::Device::PixelFormat::EacRg11};
    static constexpr std::array<gpu::Device::PixelFormat, 4> kAlphaFormats{gpu::Device::PixelFormat::Bc7, gpu::Device::PixelFormat::Astc4x4, gpu::Device::PixelFormat::Etc2Rgba8, gpu::Device::PixelFormat::Bc3};
    static constexpr std::array<gpu::Device::PixelFormat, 4> kColorFormats{gpu::Device::PixelFormat::Bc7, gpu::Device::PixelFormat::Astc4x4, gpu::Device::PixelFormat::Etc2Rgb8, gpu::Device::PixelFormat::Bc1};

    [[nodiscard]] static const Encoder* findEncoder(gpu::Device::PixelFormat format) noexcept;
    [[nodiscard]] static std::span<const gpu::Device::PixelFormat> getFormats(gpu::Device::PixelFormat source, bool alpha) noexcept;

    // The format of the images that the pixels of the source go through, which keeps every value that they hold in linear light.
    [[nodiscard]] static gpu::Device::PixelFormat getCopyFormat(gpu::Device::PixelFormat source) noexcept;
    [[nodiscard]] static int countBlocks(int pixels) noexcept;

    // Whether the options ask for mipmaps, or nothing when they leave them to the source.
    [[nodiscard]] static std::optional<bool> asksMipmaps(const TextureCompression& options) noexcept;

    static void checkSource(const Texture& source, const TextureCompression& options);
    static void checkTarget(const Texture& source, const TextureCompression& options);

    // The regions of a texture of the shape in the format, and the bytes of the buffer that holds the blocks of all of them.
    [[nodiscard]] static std::vector<Region> layOut(const Texture& source, gpu::Device::PixelFormat format, int mipLevels, std::size_t& bytes);

    // Copies the pixels of the source of a job into its flat images and makes the buffer of its blocks and the program that encodes them.
    void begin(Device& device, TextureReads& reads, Job& job);

    // Begins a job in the first frame that draws it and gives it the pipeline of its encoder once the program compiled. Every frame asks the program for the pipeline again, so one that a long job uses never counts as idle.
    void advance(Device& device, TextureReads& reads, Job& job);

    // Plans the dispatches of the frame over the jobs whose encoders compiled, in their order.
    void plan();
    void encode(Device& device);
    void copy(DeviceState& state, Job& job);

    // Moves the jobs that ended from the list of those that wait to the finished ones, in their order.
    void settle(bool (*isSettled)(const Job&));

    std::vector<Job> jobs;
    std::vector<Job> finished;
    std::vector<Run> runs;
    std::vector<Params> params;
    GpuObject<gpu::Device::Buffer> paramsBuffer;
    std::optional<Shader> shader;
};

} // namespace haylen::graphics
