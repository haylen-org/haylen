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

#include "gpu/AccessState.hpp"
#include "gpu/Accesses.hpp"
#include "gpu/BufferRules.hpp"
#include "gpu/FrameCapture.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/FrameRules.hpp"
#include "gpu/HandleTable.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/PassTimes.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/WindowSamples.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The device of the headless platform, which draws nothing and checks every call against the contract of `Device` through the rules that every device follows, `FrameRules` among them, and against the rules that only it checks: programs come in the language it runs, a frame writes each part of a stream buffer once before a pass binds the buffer, and the surface comes and goes in turn. It keeps the state of each buffer and each mip level of a storage image the way Vulkan and Direct3D 12 keep it, and records the barriers that the state asks for: a dispatch waits for what it reads or writes after a write, a compute pass makes its writes visible to every read that the usages of what it wrote allow as it ends, so the draws after it need no barrier inside their passes, and a copy waits for the commands before it and makes its write visible to the ones after it. A broken call throws `std::logic_error`, so the tests of the engine fail on it. The pipelines that compile in the background compile at once unless a test holds them. It keeps what the last committed frame did for tests to read. It holds the memory of the buffers and images it destroyed for later, the way a device keeps its empty memory blocks, until a trim gives it back, which happens only outside a pass.
class NullDevice final : public Device {
  public:
    static constexpr int kMaxImageSize = 16 * 1024;
    static constexpr int kShadingRateTile = 16;

    // The bits of every kind of `FrameKind` and every format of `FrameFormat`, which the null device imports.
    static constexpr std::uint8_t kFrameImports = 0x3F;
    static constexpr std::uint8_t kFrameFormats = 0x0F;
    static constexpr int kMaxArrayLayers = 2048;
    static constexpr int kMaxVolumeSize = 2048;

    // Every format that the device draws into takes 1, 2, 4 and 8 samples.
    static constexpr std::uint8_t kSampleCounts = 1 | 2 | 4 | 8;
    static constexpr int kMaxAnisotropy = 16;
    static constexpr float kMaxLodBias = 16.0F;

    // The most bytes of a uniform block, the limit of Direct3D 11 that is the strictest of the graphics APIs.
    static constexpr std::size_t kMaxUniformBlockSize = 64 * 1024;

    // The largest buffer, the 1 GiB that the pixels of the largest image take.
    static constexpr std::size_t kMaxBufferSize = std::size_t{1} << 30;

    // The largest storage buffer, the 128 MiB that Vulkan, WebGPU and OpenGL guarantee, which the strictest of the graphics APIs gives.
    static constexpr std::size_t kMaxStorageBufferSize = std::size_t{128} << 20;

    // The workgroups that OpenGL ES 3.1 guarantees, the strictest of the graphics APIs with compute: 128 invocations in a workgroup of at most 128 along x and y and 64 along z, and 65535 workgroups along each axis of a dispatch.
    static constexpr std::array<int, 3> kMaxWorkgroupSize{128, 128, 64};
    static constexpr int kMaxWorkgroupInvocations = 128;
    static constexpr int kMaxWorkgroupCount = 65535;

    // How many objects of each kind exist at once, past which the device has no room.
    static constexpr int kImagePoolSize = 4096;
    static constexpr int kBufferPoolSize = 4096;
    static constexpr int kSamplerPoolSize = 256;

    // The share of a refresh within which a moment counts as that refresh, more than the clock of the display loses to rounding.
    static constexpr double kSameRefresh = 1e-6;
    static constexpr int kProgramPoolSize = 512;
    static constexpr int kPipelinePoolSize = 2048;
    static constexpr int kBundlePoolSize = 1024;
    static constexpr int kQuerySetPoolSize = 64;

    // A pass of a frame: whether it drew into a swapchain and the surface of that swapchain, its clear color, how many color images it drew into, the views it drew and the format of the first one, the write masks of the first color of the pipelines it applied, the stencil references it applied in their order, its draws with the instances they drew, the indirect draws among them, the bundles it ran, whose draws count among its draws, and the debug groups open as it began, from the outermost, joined with slashes, whether an image of shading rates came with it and how many of its draws took those rates.
    struct PassRecord {
        bool swapchain = false;
        int surface = 0;
        Load load = Load::Clear;
        math::Color clear = math::Color::transparent();
        std::size_t colors = 0;
        int views = 1;
        std::optional<PixelFormat> format;
        std::vector<ColorMask> masks;
        std::vector<std::uint8_t> stencilReferences;
        int draws = 0;
        int instances = 0;
        int indirectDraws = 0;
        int bundles = 0;
        bool shadingRates = false;
        int coarseDraws = 0;
        std::string label;
        std::string groups;
    };

    // The bindings a program was made with, the bytes of its SPIR-V modules, the specialization constants it sets to true and what the rules keep of its slots.
    struct ProgramRecord {
        std::vector<BlockBinding> blocks;
        std::vector<StorageBinding> storageBuffers;
        std::vector<StorageImageBinding> storageImages;
        std::vector<TextureBinding> textures;
        std::vector<SamplerBinding> samplers;
        std::size_t vertexBytes = 0;
        std::size_t fragmentBytes = 0;
        std::size_t computeBytes = 0;
        std::uint64_t constants = 0;
        ProgramSlots::Description slots{};
    };

    // A barrier of the frame, with the accesses it waits for, the accesses it makes the writes visible to and the label of the buffer or image it reaches.
    struct BarrierRecord {
        Accesses before{};
        Accesses after{};
        std::string resource;
    };

    // What a frame did besides its passes and barriers, which moves whole from the frame that records to the last one.
    struct FrameCounts {
        int computePasses = 0;
        int nativeScopes = 0;
        int dispatches = 0;
        int imageWrites = 0;
        std::size_t imageWriteBytes = 0;
        int bufferWrites = 0;
        int bufferCopies = 0;
        int blockCopies = 0;
        int mipmapGenerations = 0;

        // Whether the frame asked to present in one transaction with the changes of the window.
        bool withWindow = false;
    };

    struct FrameRecord : FrameCounts {
        std::vector<PassRecord> passes;
        std::vector<BarrierRecord> barriers;
    };

    static constexpr std::string_view kMissingCaptureTool = "The headless platform draws nothing, so no capture tool records its frames. Capture on a platform whose graphics API has one, such as Metal on macOS or Vulkan and Direct3D under RenderDoc.";

    // A device that runs a shader language asks every program for code in it, which tests use to see what a package lacks, the capabilities say what the engine may use, and the API is the one it reports, such as the API of a port that runs the engine on it before its own device draws. A device with a capture tool records when captures begin and end, and returns the path a capture would have with the extension `.capture`, without writing it.
    explicit NullDevice(Language runs = Language::None, const Capabilities& capabilities = getDefaultCapabilities(), Api reported = Api::None, CaptureTool tool = CaptureTool::None);

    // The capabilities of a device that renders every format with up to 8 samples, blends into all but the 32-bit floats, resolves multisampled render targets, reads the samples of multisampled color images, has storage and indirect buffers and runs compute programs, but blends every color of a pipeline alike, as OpenGL ES does, and imports frames of every kind of buffer in every format, since it never reads them.
    [[nodiscard]] static Capabilities getDefaultCapabilities() noexcept;

    [[nodiscard]] Language getLanguage() const noexcept override;
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const Capabilities& getCapabilities() const noexcept override;
    [[nodiscard]] NativeHandles getNativeHandles() const noexcept override;

    // The id of an image or a buffer stands in for its native object and the format of an image for its native format, and every object rests in the state 0. A native scope hands no commands, since the device records none.
    [[nodiscard]] NativeImage getNativeImage(Image image) const override;
    [[nodiscard]] NativeBuffer getNativeBuffer(Buffer buffer) const override;
    [[nodiscard]] NativeScope beginNativeScope(std::span<const NativeUse> uses) override;
    void endNativeScope(std::span<const NativeUse> left) override;
    [[nodiscard]] std::string getAdapterName() const override;
    [[nodiscard]] std::optional<GpuFrameTime> getGpuFrameTime() const noexcept override;

    // The device measures no passes until a test gives them a time with `measurePasses`, since nothing draws them.
    void setPassTiming(bool enabled) override;
    [[nodiscard]] std::span<const PassTime> getPassTimes() const noexcept override;

    // The age of the input that a test sets or that the display of `showFrames` measures, since the headless platform shows no frame by itself.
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
    [[nodiscard]] bool finish() override;

    [[nodiscard]] Buffer makeBuffer(const BufferDesc& desc) override;
    [[nodiscard]] Image makeImage(const ImageDesc& desc) override;
    [[nodiscard]] Sampler makeSampler(const SamplerDesc& desc) override;
    [[nodiscard]] Program makeProgram(const ProgramDesc& desc) override;
    [[nodiscard]] Pipeline makePipeline(const PipelineDesc& desc) override;
    [[nodiscard]] Pipeline makeComputePipeline(const ComputePipelineDesc& desc) override;
    [[nodiscard]] Image makeView(const ViewDesc& desc) override;
    [[nodiscard]] Image importImage(const ExternalImage& desc) override;
    [[nodiscard]] Image importFrame(ExternalFrame&& desc) override;
    [[nodiscard]] Preparation prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) override;
    [[nodiscard]] PipelineState getPipelineState(Pipeline pipeline) const override;
    [[nodiscard]] PipelineCounts getPipelineCounts() const noexcept override;
    void keepPipelines(core::SerialQueue& queue) override;
    [[nodiscard]] QuerySet makeQuerySet(const QuerySetDesc& desc) override;
    [[nodiscard]] std::optional<bool> getOcclusionResult(QuerySet queries, int index) const override;

    void continueHandles(std::uint32_t losses, std::size_t slots) noexcept override;
    [[nodiscard]] std::size_t getLastSlot() const noexcept override;
    void destroy(Buffer buffer) noexcept override;
    void destroy(Image image) noexcept override;
    void destroy(Sampler sampler) noexcept override;
    void destroy(Program program) noexcept override;
    void destroy(Pipeline pipeline) noexcept override;
    void destroy(Bundle bundle) noexcept override;
    void destroy(QuerySet queries) noexcept override;

    void writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) override;
    void copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) override;
    void copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) override;
    void writeImages(std::span<const ImageWrite> writes) override;
    void generateMipmaps(Image image) override;

    void beginPass(const PassDesc& desc) override;

    [[nodiscard]] int getPassTurns() const noexcept override {
        return 0;
    }

    void applyViewport(const math::Rect2D& pixels) override;
    void applyScissor(const math::Rect2D& pixels) override;
    void applyPipeline(Pipeline pipeline) override;
    void applyBindings(const Bindings& bindings) override;
    void applyUniforms(int slot, std::span<const std::byte> data) override;
    void applyStencilReference(std::uint8_t value) override;
    void applyBlendColor(math::Color value) override;
    void draw(int first, int count, int instances) override;
    void drawIndirect(const IndirectDraws& indirect) override;
    void endPass() override;
    void beginOcclusionQuery(int index) override;
    void endOcclusionQuery() override;
    void beginBundle(const BundleDesc& desc) override;
    [[nodiscard]] Bundle endBundle() override;
    void runBundle(Bundle bundle) override;

    void beginComputePass(std::string_view label) override;
    void applyComputePipeline(Pipeline pipeline) override;
    void applyComputeBindings(const ComputeBindings& bindings) override;
    void dispatch(int x, int y, int z) override;
    void dispatchIndirect(Buffer buffer, std::size_t offset) override;
    void endComputePass() override;

    void pushDebugGroup(std::string_view name) override;
    void popDebugGroup() override;

    void commit() override;
    void presentWithWindow() override;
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

    // How many times the player asked whether the GPU can take a frame.
    [[nodiscard]] std::uint64_t getFrameQuestions() const noexcept {
        return frameQuestions;
    }

    // How many commits presented a swapchain, which a presenter that inserts frames of its own makes more than the frames of the engine.
    [[nodiscard]] std::uint64_t getPresents() const noexcept {
        return presents;
    }

    // How many times the engine trimmed the device.
    [[nodiscard]] int getTrimCount() const noexcept {
        return trims;
    }

    // How many images exist now, so a test sees that a part of the engine keeps none it does not need.
    [[nodiscard]] std::size_t getImageCount() const noexcept {
        return static_cast<std::size_t>(images.size());
    }

    // How many images the device made since it started, so a test sees an image that leaves and comes again.
    [[nodiscard]] std::uint64_t getMadeImageCount() const noexcept {
        return madeImages;
    }

    // How many of the images that exist belong to another owner, such as the runtime of an XR session, which `importImage` hands the device.
    [[nodiscard]] std::size_t getExternalImageCount() const noexcept {
        return externalImages;
    }

    // How many of those images are frames of buffers of the platform, which `importFrame` hands the device and whose releases have not run.
    [[nodiscard]] std::size_t getFrameImageCount() const noexcept {
        return frameImages;
    }

    void resizeSurface(const Surface::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const Surface& surface) override;
    [[nodiscard]] int addSurface(const Surface& surface) override;
    void resizeSurface(int surface, const Surface::Size& size) override;
    void removeSurface(int surface) override;

    // The size of the drawable of the window and of the window that shows it, as the platform gave it last.
    [[nodiscard]] const Surface::Size& getSurfaceSize() const noexcept {
        return surfaceSize;
    }

    // The samples that the window draws with, the most that the capabilities have up to the ones it asks for.
    [[nodiscard]] int getSurfaceSamples() const noexcept {
        return surfaceSamples;
    }

    // Whether the window waits for the refresh of its display.
    [[nodiscard]] bool isVsync() const noexcept {
        return surfaceVsync;
    }

    // The surfaces beyond the window that the device draws into now, with the size of each.
    [[nodiscard]] const std::unordered_map<int, Surface>& getAddedSurfaces() const noexcept {
        return addedSurfaces;
    }

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, PixelLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    [[nodiscard]] DynamicRange getDynamicRange() const override;
    [[nodiscard]] Gamut getGamut() const override;

    // Takes the range of `DeviceOptions::extendedRange` the colors of `DeviceOptions::displayP3` and the depth of `DeviceOptions::windowDepth` that the factory of the device read, which any null device makes.
    void setExtendedRange(bool value) noexcept;
    void setDisplayP3(bool value) noexcept;
    void setWindowDepth(bool value) noexcept;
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

    // A draw of the frame that the device committed last, with its counts of vertices and instances, the scissor it drew inside and the bytes of the uniform blocks that `applyUniforms` fed it by their slots, which the device keeps only while a test records draws.
    struct DrawRecord {
        int vertices = 0;
        int instances = 0;
        math::Rect2D scissor{};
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

    // What the frame that is open did so far, which a test reads between the draws of a pass.
    [[nodiscard]] const FrameRecord& getCurrentFrame() const noexcept {
        return currentFrame;
    }

    // How many frames the device committed, which a frame that draws nothing leaves as it was.
    [[nodiscard]] std::uint64_t getCommittedFrames() const noexcept {
        return frame - 1;
    }

    [[nodiscard]] int getPreparedPrograms() const noexcept {
        return preparedPrograms;
    }

    [[nodiscard]] const ProgramRecord& getProgramRecord(Program program) const {
        return programs.get(program.id);
    }

    [[nodiscard]] const SamplerDesc& getSamplerDesc(Sampler sampler) const {
        return samplers.get(sampler.id).desc;
    }

    // Loses the device, as a reset of the GPU or a driver that fails does, so `isLost` answers `true` from then on.
    void lose() noexcept {
        lost = true;
    }

    // Loses the device once the frame that records is committed, where most devices find that the GPU went.
    void loseAtCommit() noexcept {
        losesAtCommit = true;
    }

    // Lets the GPU finish no more frames without a word, as a driver that failed does, so the next wait for one ends at the limit and loses the device. The null device waits without spending the time.
    void fallSilent() noexcept {
        silent = true;
    }

    // Holds the frames or lets them go on, as a device of a page holds them while the GPU still runs as many frames as it keeps in flight, so `canTakeFrame` answers `false` while they are held.
    void holdFrames(bool value) noexcept {
        framesHeld = value;
    }

    // Holds the pipelines that are made to compile in the background and the stages that are prepared from now on in their compilation, or lets every one finish, so `getPipelineState` answers `Compiling` for the pipelines that are held. A pipeline that compiled stays ready, as on every other device.
    void holdPipelines(bool value) {
        hold(value ? Held::All : Held::None);
    }

    // Holds the pipelines of compute programs alone, as `holdPipelines` holds all of them, so a test sees what draws without them.
    void holdComputePipelines(bool value) {
        hold(value ? Held::Compute : Held::None);
    }

    // Refuses every pipeline that finishes from now on, as a driver that does not compile its code does: one that compiles in the background answers `Failed`, and making one at once throws `std::runtime_error`.
    void refusePipelines(bool value) noexcept {
        pipelinesRefused = value;
    }

    // Finds no memory for any pipeline from now on, as `refusePipelines` refuses them, but throws `core::ContractError` with the result of a failed allocation.
    void exhaustPipelines(bool value) noexcept {
        pipelinesExhausted = value;
    }

    // Refuses every buffer from now on with `std::runtime_error`, as a device whose memory ran out does.
    void refuseBuffers(bool value) noexcept {
        buffersRefused = value;
    }

    // Gives the device the capability `passTiming` and every pass that it measures from now on the seconds.
    void measurePasses(double seconds) noexcept {
        features.passTiming = true;
        passSeconds.fill(seconds);
    }

    // Gives the device the capability `gpuTiming` and every frame that it commits from now on the seconds.
    void measureFrames(double seconds) noexcept {
        features.gpuTiming = true;
        frameSeconds = seconds;
    }

    // Shows the frames that the device commits from now on at the refreshes of a display with a clock of its own, which stands until `spendTime` or a wait moves it. A frame shows at the first refresh after its commit that shows no other one, and the wait for the display returns once the last frame shows, as the devices that see their frames reach the display do, and `getInputAge` answers how long the input that the platform read after that wait took to the display.
    void showFrames(double refresh) noexcept {
        refreshSeconds = refresh;
    }

    // Moves the clock of the display, as the work of a frame does.
    void spendTime(double seconds) noexcept {
        displaySeconds += seconds;
    }

    [[nodiscard]] double getDisplayTime() const noexcept {
        return displaySeconds;
    }

    // When the display showed the frame that was committed last.
    [[nodiscard]] double getShownTime() const noexcept {
        return shownSeconds;
    }

    // Hides the draws of the occlusion queries that end from now on or shows them, as something that covers them would, while a query that shows its draws answers whether it ran any.
    void hideQueries(bool value) noexcept {
        queriesHidden = value;
    }

    // How often the engine asked the device to keep its pipelines for the next run.
    [[nodiscard]] int getPipelineWrites() const noexcept {
        return pipelineWrites;
    }

  private:
    // The capture tool that a test names, which counts the frames between a start and a finish and returns the path with the extension `.capture` without writing it.
    class Recorder final : public FrameCapture::Tool {
      public:
        Recorder(CaptureTool reported, const std::uint64_t& committed, std::vector<std::uint64_t>& recorded) noexcept : kind(reported), frame(committed), captured(recorded) {}

        [[nodiscard]] CaptureTool getKind() const noexcept override {
            return kind;
        }

        void start(const std::filesystem::path& path) override;
        [[nodiscard]] std::filesystem::path finish() override;

      private:
        CaptureTool kind;
        const std::uint64_t& frame;
        std::vector<std::uint64_t>& captured;
        std::filesystem::path document;
        std::uint64_t firstFrame = 0;
    };

    // A part of a stream buffer that the frame of the stamp wrote, and the state of the accesses of a buffer that is not a stream.
    struct BufferState {
        BufferRules::Description description{};
        BufferRules::StreamWrites stream{};
        AccessState access{};
    };

    struct PipelineRecord {
        PipelineRules::Description description{};
        ColorMask firstMask = ColorMask::All;
        PipelineState progress = PipelineState::Ready;
    };

    struct SamplerState {
        SamplerDesc desc{};
        SamplerRules::Description description{};
    };

    // An image with the ids of its views, which go with it, and the state of the accesses of each mip level of a storage image.
    struct ImageState {
        ImageRules::Description description{};
        std::vector<std::uint64_t> views;
        FrameHold hold{};
        std::vector<AccessState> levels;
    };

    // A set of occlusion queries, and which of them found a draw to show in the frame that records.
    struct QuerySetState {
        QueryResults results;
        std::vector<bool> visible;
    };

    // A mip level of a storage image that a dispatch of the compute pass that is open wrote.
    struct StoredLevel {
        std::uint64_t image = 0;
        int mipLevel = 0;
    };

    // A copy that finishes the second time it is mapped, as if the GPU took a frame, with bytes of zero.
    class Staging final : public MappedReadback::Staging {
      public:
        Staging(std::size_t size, std::size_t pitch) : bytes(size), rowPitch(pitch) {}

        [[nodiscard]] Status map(MappedReadback::Mapping& mapping) override;
        void unmap() noexcept override {}

      private:
        std::vector<std::byte> bytes;
        std::size_t rowPitch = 0;
        bool started = false;
    };

    // The pipelines that stay in their compilation in the background.
    enum class Held : std::uint8_t {
        None,
        Compute,
        All,
    };

    static void requireRoom(int used, int size, std::string_view message);
    void hold(Held value);
    [[nodiscard]] PipelineState startPipeline(bool background, bool compute, std::string_view label) const;
    [[nodiscard]] BufferState& getBuffer(Buffer buffer);
    [[nodiscard]] const BufferState& getBuffer(Buffer buffer) const;
    [[nodiscard]] const BufferRules::Description* bindBuffer(Buffer buffer) noexcept;
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    [[nodiscard]] const ImageRules::Description& getImage(Image image) const;
    void recordPass(const PassDesc& desc);
    void countDraw(PassRecord& record);
    void prepareDispatch();
    [[nodiscard]] static std::size_t getImageBytes(const ImageRules::Description& image) noexcept;

    // Asks the state of a buffer or of the mip levels of a storage image that an image or a view reaches, -1 for every level of it, for the barrier of a use, and records it.
    void useBuffer(Buffer buffer, Accesses access);
    void useImage(Image image, int mipLevel, Accesses access);
    void recordBarrier(const AccessState::Barrier& barrier, const std::string& resource);
    template <typename Record> static void keepRecords(std::span<const Record> recorded, std::vector<Record>& kept, std::vector<Record>& spare);

    HandleTable<BufferState> buffers{"buffer"};
    HandleTable<ImageState> images{"image"};
    HandleTable<SamplerState> samplers{"sampler"};
    HandleTable<ProgramRecord> programs{"program"};
    HandleTable<PipelineRecord> pipelines{"pipeline"};
    HandleTable<QuerySetState> querySets{"query set"};
    RecordedBundles bundles;
    Language language = Language::None;
    Api api = Api::None;
    Capabilities features;
    int preparedPrograms = 0;

    // The frame that records, counted from 1, and the order of its calls.
    std::uint64_t frame = 1;
    FrameRules rules;

    bool lost = false;
    bool losesAtCommit = false;
    bool silent = false;
    bool framesHeld = false;
    Held pipelinesHeld = Held::None;
    bool pipelinesRefused = false;
    bool pipelinesExhausted = false;
    bool buffersRefused = false;
    std::shared_ptr<bool> stagesHeld = std::make_shared<bool>(false);
    PipelineCounts pipelineCounts;

    // The draws of the pass before the query that is open, whether queries find their draws hidden, and the passes of the frame that records, which its commit finishes.
    int drawsBeforeQuery = 0;
    bool queriesHidden = false;
    PassTimes passTimes{1};
    std::array<double, PassTimes::kMaxPasses> passSeconds{};
    double frameSeconds = 0.0;
    std::optional<GpuFrameTime> frameTime{};
    int pipelineWrites = 0;
    std::optional<double> inputAge;

    // The display of `showFrames`: the time between its refreshes, its clock, when the last frame shows and when the platform read the input of the next one.
    std::optional<double> refreshSeconds;
    double displaySeconds = 0.0;
    double shownSeconds = 0.0;
    double inputSeconds = 0.0;

    // Whether a frame presented since the last wait for the display, and the waits so far.
    bool presentedSinceWait = false;
    std::uint64_t displayWaits = 0;
    std::uint64_t presentedWaits = 0;
    std::uint64_t presents = 0;

    // A question of the player changes nothing of the device but this count.
    mutable std::uint64_t frameQuestions = 0;

    // The bytes of the first level of the images and of the buffers that the device destroyed since the last trim, and the trims so far.
    std::size_t spare = 0;
    int trims = 0;

    std::uint64_t madeImages = 0;

    // The images of other owners that exist now.
    std::size_t externalImages = 0;
    std::size_t frameImages = 0;

    // The frames of each capture, and the captures of the tool that a test names.
    std::vector<std::uint64_t> capturedFrames;
    FrameCapture capture;

    // The surface the swapchain passes draw into, which a headless window has from the start, and the surfaces beyond it by their numbers.
    bool surfaceAttached = true;
    Surface::Size surfaceSize;
    bool surfaceVsync = true;
    // The samples of the window, which the surfaces beyond it draw with too.
    WindowSamples windowSamples;
    int surfaceSamples = 1;
    bool extendedRange = false;
    bool displayP3 = false;
    std::unordered_map<int, Surface> addedSurfaces;
    int nextSurface = 1;

    // The frame that records holds its passes and barriers up to the counts it recorded, and reuses the ones past them.
    FrameRecord currentFrame;
    std::size_t recordedPasses = 0;
    std::size_t recordedBarriers = 0;
    FrameRecord lastFrame;
    std::vector<PassRecord> sparePasses;
    std::vector<BarrierRecord> spareBarriers;

    // The pipelines that the pass and the compute pass applied last, the bindings of the last dispatch, and the buffers and the mip levels of storage images that the dispatches of the compute pass that is open wrote.
    std::uint64_t appliedPipeline = 0;
    std::uint64_t computePipeline = 0;
    ComputeBindings computeBindings{};
    std::vector<std::uint64_t> computeBuffers;
    std::vector<StoredLevel> computeLevels;

    // The names of the debug groups that are open, joined with slashes, and where each group starts in them.
    std::string groupPath;
    std::vector<std::size_t> groupStarts;

    // The pixels and the regions of the last call of `writeImages`, in storage that the next call reuses.
    bool recordingWrites = false;
    std::vector<std::byte> writtenPixels;
    std::vector<WrittenRegion> writtenRegions;
    std::vector<WrittenBuffer> bufferWrites;
    std::vector<WrittenBuffer> lastBufferWrites;

    // The scissor and the uniform blocks that the pass applied last, and the draws of the frame that records and of the frame before it, while a test records draws.
    bool recordingDraws = false;
    math::Rect2D appliedScissor{};
    std::vector<std::pair<int, std::vector<std::byte>>> appliedUniforms;
    std::vector<DrawRecord> draws;
    std::vector<DrawRecord> lastDraws;
};

} // namespace haylen::gpu
