#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gpu/BufferRules.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The device of the headless platform, which draws nothing and checks every call against the contract of `Device`: objects exist when they are used, images fit their type, mip levels, layers, sample count and format, views take ranges their images hold, passes open and close in turn with attachments that match each other and the pipelines drawn with them, multisampled attachments resolve into images of one sample, transient images keep nothing past their pass, draws happen inside a pass with a pipeline, its bindings and every uniform block of its program, debug groups balance, and the surface comes and goes in turn. A broken call throws `std::logic_error`, so the tests of the engine fail on it. It keeps what the last committed frame did for tests to read. It holds the memory of the buffers and images it destroyed for later, the way a device keeps its empty memory blocks, until a trim gives it back, which happens only outside a pass.
class NullDevice final : public Device {
  public:
    static constexpr int kMaxImageSize = 16 * 1024;
    static constexpr int kMaxArrayLayers = 2048;
    static constexpr int kMaxVolumeSize = 2048;

    // Every format that the device draws into takes 1, 2, 4 and 8 samples.
    static constexpr std::uint8_t kSampleCounts = 1 | 2 | 4 | 8;
    static constexpr int kMaxAnisotropy = 16;
    static constexpr float kMaxLodBias = 16.0F;

    // The most bytes of a uniform block, the limit of Direct3D 11 that is the strictest of the graphics APIs.
    static constexpr std::size_t kMaxUniformBlockSize = 64 * 1024;

    // The largest storage buffer, the 128 MiB that Vulkan, WebGPU and OpenGL guarantee, which the strictest of the graphics APIs gives.
    static constexpr std::size_t kMaxStorageBufferSize = std::size_t{128} << 20;

    // How many objects of each kind exist at once, past which the device has no room.
    static constexpr int kImagePoolSize = 4096;
    static constexpr int kBufferPoolSize = 4096;
    static constexpr int kSamplerPoolSize = 256;
    static constexpr int kProgramPoolSize = 512;
    static constexpr int kPipelinePoolSize = 2048;

    // A pass of a frame: whether it drew into a swapchain and the surface of that swapchain, its clear color, how many color images it drew into, the write masks of the first color of the pipelines it applied, and its draws with the instances they drew.
    struct PassRecord {
        bool swapchain = false;
        int surface = 0;
        Load load = Load::Clear;
        math::Color clear = math::Color::transparent();
        std::size_t colors = 0;
        std::vector<ColorMask> masks;
        int draws = 0;
        int instances = 0;
    };

    // The bindings a program was made with and the bytes of its SPIR-V modules.
    struct ProgramRecord {
        std::vector<BlockBinding> blocks;
        std::vector<StorageBinding> storageBuffers;
        std::vector<TextureBinding> textures;
        std::vector<SamplerBinding> samplers;
        std::size_t vertexBytes = 0;
        std::size_t fragmentBytes = 0;
    };

    struct FrameRecord {
        std::vector<PassRecord> passes;
        int imageWrites = 0;
        std::size_t imageWriteBytes = 0;
        int bufferWrites = 0;
        int bufferCopies = 0;
        int mipmapGenerations = 0;
    };

    static constexpr std::string_view kMissingCaptureTool = "The headless platform draws nothing, so no capture tool records its frames. Capture on a platform whose graphics API has one, such as Metal on macOS or Vulkan and Direct3D under RenderDoc.";

    // A device that runs a shader language asks every program for code in it, which tests use to see what a package lacks, the capabilities say what the engine may use, and the API is the one it reports, such as the API of a port that runs the engine on it before its own device draws. A device with a capture tool records when captures begin and end, and returns the path a capture would have with the extension `.capture`, without writing it.
    explicit NullDevice(Language runs = Language::None, const Capabilities& capabilities = getDefaultCapabilities(), Api reported = Api::None, CaptureTool capture = CaptureTool::None) noexcept : language(runs), api(reported), features(capabilities), captureTool(capture) {}

    // The capabilities of a device that renders every format with up to 8 samples, blends into all but the 32-bit floats, resolves multisampled render targets, reads the samples of multisampled color images and has storage and indirect buffers, but blends every color of a pipeline alike, as OpenGL ES does.
    [[nodiscard]] static Capabilities getDefaultCapabilities() noexcept;

    [[nodiscard]] Language getLanguage() const noexcept override;
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const Capabilities& getCapabilities() const noexcept override;
    [[nodiscard]] std::string getAdapterName() const override;
    [[nodiscard]] std::optional<double> getGpuFrameSeconds() const noexcept override;

    // The age of the input that a test sets, since the headless platform shows no frame.
    [[nodiscard]] std::optional<double> getInputAge() const noexcept override {
        return inputAge;
    }

    void setInputAge(std::optional<double> seconds) noexcept {
        inputAge = seconds;
    }
    void readPools(std::vector<Pool>& pools) const override;
    [[nodiscard]] std::size_t getSpareBytes() const noexcept override {
        return spare;
    }
    [[nodiscard]] bool isLost() const noexcept override;

    [[nodiscard]] Buffer makeBuffer(const BufferDesc& desc) override;
    [[nodiscard]] Image makeImage(const ImageDesc& desc) override;
    [[nodiscard]] Sampler makeSampler(const SamplerDesc& desc) override;
    [[nodiscard]] Program makeProgram(const ProgramDesc& desc) override;
    [[nodiscard]] Pipeline makePipeline(const PipelineDesc& desc) override;
    [[nodiscard]] Image makeView(const ViewDesc& desc) override;
    void prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) override;

    void destroy(Buffer buffer) noexcept override;
    void destroy(Image image) noexcept override;
    void destroy(Sampler sampler) noexcept override;
    void destroy(Program program) noexcept override;
    void destroy(Pipeline pipeline) noexcept override;

    void writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) override;
    void copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) override;
    void writeImages(std::span<const ImageWrite> writes) override;
    void generateMipmaps(Image image) override;

    void beginPass(const PassDesc& desc) override;

    [[nodiscard]] int getPassTurns() const noexcept override {
        return 0;
    }

    void applyViewport(const math::Rect& pixels) override;
    void applyScissor(const math::Rect& pixels) override;
    void applyPipeline(Pipeline pipeline) override;
    void applyBindings(const Bindings& bindings) override;
    void applyUniforms(int slot, std::span<const std::byte> data) override;
    void applyStencilReference(std::uint8_t value) override;
    void applyBlendColor(math::Color value) override;
    void draw(int first, int count, int instances) override;
    void endPass() override;

    void pushDebugGroup(std::string_view name) override;
    void popDebugGroup() override;

    void commit() override;
    void waitForDisplay() override;
    [[nodiscard]] bool canTakeFrame() const noexcept override;

    // The headless platform plays its frames itself, so the device paces nothing.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;
    void trim() override;

    // How many times the platform waited for the display, and how many of those waits followed frames that presented.
    [[nodiscard]] std::uint64_t getDisplayWaits() const noexcept {
        return displayWaits;
    }

    [[nodiscard]] std::uint64_t getPresentedWaits() const noexcept {
        return presentedWaits;
    }

    // How many times the engine trimmed the device.
    [[nodiscard]] int getTrimCount() const noexcept {
        return trims;
    }

    // How many images exist now, so a test sees that a part of the engine keeps none it does not need.
    [[nodiscard]] std::size_t getImageCount() const noexcept {
        return images.size();
    }

    void resizeSurface(const Surface::Size& size) override;
    void detachSurface() override;
    void attachSurface(const Surface& surface) override;
    [[nodiscard]] int addSurface(const Surface& surface) override;
    void resizeSurface(int surface, const Surface::Size& size) override;
    void removeSurface(int surface) override;

    // The size of the drawable of the window and of the window that shows it, as the platform gave it last.
    [[nodiscard]] const Surface::Size& getSurfaceSize() const noexcept {
        return surfaceSize;
    }

    // The surfaces beyond the window that the device draws into now, with the size of each.
    [[nodiscard]] const std::unordered_map<int, Surface>& getAddedSurfaces() const noexcept {
        return addedSurfaces;
    }

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, ReadbackLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    void beginCapture(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path endCapture() override;

    // The frames that each capture recorded, which the device counts by the commits between its beginning and its end.
    [[nodiscard]] const std::vector<std::uint64_t>& getCapturedFrames() const noexcept {
        return capturedFrames;
    }

    // A region that the last call of `writeImages` wrote, with its pixels, which stay until the next call. The device keeps them only while a test records writes, so the copies never count among the allocations of the engine that other tests measure.
    struct WrittenRegion {
        Image image{};
        int layer = 0;
        Region region{};
        std::span<const std::byte> pixels{};
    };

    // A write of `writeBuffer` in the frame that the device committed last, with its bytes, which the device keeps only while a test records writes.
    struct WrittenBuffer {
        Buffer buffer{};
        std::size_t offset = 0;
        std::vector<std::byte> bytes;
    };

    void setRecordingWrites(bool value) noexcept {
        recordingWrites = value;
    }

    // A draw of the frame that the device committed last, with the scissor it drew inside and the bytes of the uniform blocks that `applyUniforms` fed it by their slots, which the device keeps only while a test records draws.
    struct DrawRecord {
        math::Rect scissor{};
        std::vector<std::pair<int, std::vector<std::byte>>> uniforms;
    };

    void setRecordingDraws(bool value) noexcept {
        recordingDraws = value;
    }

    [[nodiscard]] const std::vector<DrawRecord>& getLastDraws() const noexcept {
        return lastDraws;
    }

    [[nodiscard]] const std::vector<WrittenRegion>& getLastWrites() const noexcept {
        return writtenRegions;
    }

    [[nodiscard]] const std::vector<WrittenBuffer>& getLastBufferWrites() const noexcept {
        return lastBufferWrites;
    }

    // What the frame committed last did, and how many programs were prepared ahead of being made.
    [[nodiscard]] const FrameRecord& getLastFrame() const noexcept {
        return lastFrame;
    }

    // How many frames the device committed, which a frame that draws nothing leaves as it was.
    [[nodiscard]] std::uint64_t getCommittedFrames() const noexcept {
        return frame - 1;
    }

    [[nodiscard]] int getPreparedPrograms() const noexcept {
        return preparedPrograms;
    }

    [[nodiscard]] const ProgramRecord& getProgramRecord(Program program) const {
        return programs.at(program.id);
    }

    [[nodiscard]] const SamplerDesc& getSamplerDesc(Sampler sampler) const {
        return samplers.at(sampler.id);
    }

    // Loses the device, as a reset of the GPU or a driver that fails does, so `isLost` answers `true` from then on.
    void lose() noexcept {
        lost = true;
    }

    // Holds the frames or lets them go on, as a device of a page holds them while the GPU still runs as many frames as it keeps in flight, so `canTakeFrame` answers `false` while they are held.
    void holdFrames(bool value) noexcept {
        framesHeld = value;
    }

  private:
    // A part of a stream buffer that the frame of the stamp wrote.
    struct WrittenRange {
        std::size_t offset = 0;
        std::size_t size = 0;
    };

    struct BufferState {
        BufferRules::Description description{};
        std::uint64_t boundFrame = 0;
        std::uint64_t writtenFrame = 0;
        std::vector<WrittenRange> written{};
    };

    // The attachments that a pipeline draws into, which the pass it is applied in must have.
    struct Targets {
        bool swapchain = false;
        std::array<PixelFormat, kMaxColorTargets> colors{};
        std::size_t colorCount = 0;
        std::optional<PixelFormat> depthStencil;
        int sampleCount = 1;

        friend bool operator==(const Targets&, const Targets&) = default;
    };

    struct PipelineState {
        Program program;
        std::vector<VertexBufferLayout> buffers;
        IndexType indexType = IndexType::None;
        ColorMask firstMask = ColorMask::All;
        Targets targets{};
    };

    // A mip level and a layer of an image that a pass draws or resolves into.
    struct Subresource {
        Image image{};
        int mipLevel = 0;
        int layer = 0;
    };

    // The pass that is open, with the mip levels and layers it draws into: those of its color attachments, of the images they resolve into and of its depth stencil image.
    struct OpenPass {
        Targets targets{};
        std::array<Subresource, (kMaxColorTargets * 2) + 2> drawn{};
        std::size_t drawnCount = 0;
        std::size_t debugGroups = 0;
    };

    // A copy that finishes the second time it is polled, as if the GPU took a frame, with transparent pixels.
    class NullReadback final : public Readback {
      public:
        explicit NullReadback(std::size_t bytes) : size(bytes) {}
        [[nodiscard]] std::optional<std::vector<std::uint8_t>> poll() override;

      private:
        std::size_t size = 0;
        bool started = false;
        bool delivered = false;
    };

    static void requireRoom(std::size_t used, int size, std::string_view message);
    void checkColorTargets(const PipelineDesc& desc) const;
    static void checkDepthStencilState(const PipelineDesc& desc);
    void checkVertexLayout(const PipelineDesc& desc) const;
    [[nodiscard]] Targets describeOffscreenPass(const PassDesc& desc, OpenPass& pass) const;
    void checkTexture(const TextureBinding& binding, Image image) const;
    void checkSampler(const SamplerBinding& binding, Sampler sampler) const;
    void checkIndexRange(int first, int count) const;
    void checkInstanceRange(int instances) const;
    [[nodiscard]] std::uint32_t bindUniformBuffers(const ProgramRecord& program, const Bindings& bindings);
    void writeStream(BufferState& state, std::size_t offset, std::size_t size);
    [[nodiscard]] BufferState& getBuffer(Buffer buffer);
    [[nodiscard]] const BufferState& getBuffer(Buffer buffer) const;
    [[nodiscard]] const ImageRules::Description& getImage(Image image) const;
    [[nodiscard]] const PipelineState& getAppliedPipeline() const;
    void requirePass() const;
    void requireNoPass(ContractError::Rule broken = ContractError::Rule::PassOrder) const;
    void recordPass(bool swapchain, int surface, Load load, math::Color clear, std::size_t colors);
    void requireFollowingPasses(int surface) const;
    void requireKeptSamples(int surface) const;
    void checkSurface(const Surface& surface) const;
    static void checkSize(const Surface::Size& size);

    std::unordered_map<std::uint64_t, BufferState> buffers;
    std::unordered_map<std::uint64_t, ImageRules::Description> images;
    std::unordered_map<std::uint64_t, SamplerDesc> samplers;
    std::unordered_map<std::uint64_t, ProgramRecord> programs;
    std::unordered_map<std::uint64_t, PipelineState> pipelines;
    Language language = Language::None;
    Api api = Api::None;
    Capabilities features;
    int preparedPrograms = 0;
    std::uint64_t nextId = 1;

    // The frame that records, counted from 1, and the pass, pipeline, bindings and uniform blocks it applied last, with the blocks that `applyUniforms` fed and those that uniform buffers of the bindings feed.
    std::uint64_t frame = 1;
    std::optional<OpenPass> pass;
    Pipeline applied;
    bool bindingsApplied = false;
    Bindings bound;
    std::uint32_t appliedBlocks = 0;
    std::uint32_t bufferBlocks = 0;
    std::vector<bool> debugGroups;

    // Whether a debug group was pushed or popped, or a copy into a buffer recorded, between passes since the last pass began.
    bool interruptedSincePass = false;

    bool lost = false;
    bool framesHeld = false;
    std::optional<double> inputAge;

    // Whether a frame presented since the last wait for the display, and the waits so far.
    bool presentedSinceWait = false;
    std::uint64_t displayWaits = 0;
    std::uint64_t presentedWaits = 0;

    // The bytes of the first level of the images and of the buffers that the device destroyed since the last trim, and the trims so far.
    std::size_t spare = 0;
    int trims = 0;

    // The capture tool the device reports, the path of the capture that records and the frame it began at.
    CaptureTool captureTool = CaptureTool::None;
    std::optional<std::filesystem::path> capturePath;
    std::uint64_t captureFrame = 0;
    std::vector<std::uint64_t> capturedFrames;

    // The surface the swapchain passes draw into, which a headless window has from the start, and the surfaces beyond it by their numbers.
    bool surfaceAttached = true;
    Surface::Size surfaceSize;
    // The samples of the window, which the surfaces beyond it draw with too.
    int surfaceSamples = 1;
    std::unordered_map<int, Surface> addedSurfaces;
    int nextSurface = 1;

    // The frame that records holds its passes up to the count it recorded, and reuses the ones past it.
    FrameRecord currentFrame;
    std::size_t recordedPasses = 0;
    bool imagesWritten = false;
    bool mipmapsGenerated = false;
    FrameRecord lastFrame;

    // The pixels and the regions of the last call of `writeImages`, in storage that the next call reuses.
    bool recordingWrites = false;
    std::vector<std::byte> writtenPixels;
    std::vector<WrittenRegion> writtenRegions;
    std::vector<WrittenBuffer> bufferWrites;
    std::vector<WrittenBuffer> lastBufferWrites;

    // The scissor and the uniform blocks that the pass applied last, and the draws of the frame that records and of the frame before it, while a test records draws.
    bool recordingDraws = false;
    math::Rect appliedScissor{};
    std::vector<std::pair<int, std::vector<std::byte>>> appliedUniforms;
    std::vector<DrawRecord> draws;
    std::vector<DrawRecord> lastDraws;
};

} // namespace haylen::gpu
