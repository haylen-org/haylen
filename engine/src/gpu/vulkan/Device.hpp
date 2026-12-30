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
#include <vector>

#include <volk.h>

#include <vk_mem_alloc.h>

#include "gpu/AccessState.hpp"
#include "gpu/Accesses.hpp"
#include "gpu/BufferRules.hpp"
#include "gpu/DeviceRequestList.hpp"
#include "gpu/FrameCapture.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/FrameRules.hpp"
#include "gpu/HandleTable.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PassTimeline.hpp"
#include "gpu/PassTimes.hpp"
#include "gpu/PipelineCompiles.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/WindowSamples.hpp"
#include "gpu/renderdoc/Capturer.hpp"
#include "gpu/vulkan/DescriptorCache.hpp"
#include "gpu/vulkan/HardwareBuffers.hpp"
#include "gpu/vulkan/LayoutCache.hpp"
#include "gpu/vulkan/PipelineBuild.hpp"
#include "gpu/vulkan/PipelineCache.hpp"
#include "gpu/vulkan/ReadbackQueue.hpp"
#include "gpu/vulkan/RenderPassCache.hpp"
#include "gpu/vulkan/Retired.hpp"
#include "gpu/vulkan/StoredPipeline.hpp"
#include "gpu/vulkan/Swapchain.hpp"
#include "gpu/vulkan/UploadMemory.hpp"
#include "gpu/vulkan/WindowFrames.hpp"
#include "gpu/vulkan/YcbcrConversions.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"

namespace haylen::gpu::vulkan {

class Context;
class Instance;
class PreparedModules;

// The device of Vulkan 1.1 on Windows, Linux and Android. It records each frame into a command buffer of uploads and one of passes, with dynamic rendering where the GPU has it and render passes otherwise, and keeps a fixed number of frames in flight behind fences, releasing what `destroy` lets go of once those frames finished. Uniform blocks take dynamic offsets into a ring that stays mapped or into the uniform buffers of the bindings, stream buffers rotate through a copy for each frame in flight, the writes into dynamic buffers and the copies between buffers are copies among the passes of the frame, the mip levels of images generate through chains of linear blits among those passes, views of ranges of mip levels and layers are image views that bindings take like images, multisampled depth resolves through the resolves of depth of Vulkan 1.2 or their extension, transient images take memory that the GPU allocates only as its tiles need it where it has such memory, images of other owners with foveation shade their passes by their maps of density, and the descriptor sets of textures and samplers are made once for each choice of them. Its viewport flips the vertical axis, so clip space and the rows of render targets match Metal and Direct3D.
class Device final : public gpu::Device {
  public:
    static constexpr std::size_t kFramesInFlight = 2;

    struct Settings {
        // Turns on the validation layers when they are installed, whose messages become errors of the engine log.
        bool validation = false;

        // The adapter that the device prefers, where the rasterizer that runs on the CPU is lavapipe.
        DeviceOptions::Adapter adapter = DeviceOptions::Adapter::HighPerformance;

        // Asks for swapchains of half floats in the extended sRGB color space, where the loader and the surface offer them.
        bool extendedRange = false;

        // Asks for swapchains of eight bits a channel in the color space of Display P3 for a device of standard range, where the loader and the surface offer them.
        bool displayP3 = false;
        bool windowDepth = true;

        // What the owners that draw with the device ask of it, such as the XR runtime of the system.
        std::vector<std::shared_ptr<const DeviceRequest>> requests;

        // Where the pipelines of the driver stay between the runs of the app.
        std::optional<PipelineFile::Location> pipelineCache{};

        // Draws with dynamic rendering where the GPU has it. Turned off, the device records render passes on every GPU, which tests use to run that path where dynamic rendering exists.
        bool dynamicRendering = true;

        // Draws into the windows of the platform whose extensions the driver has. Turned off, the instance has none of them, as on a driver without them, which tests use.
        bool windowExtensions = true;
    };

    [[nodiscard]] static std::unique_ptr<gpu::Device> create(const std::optional<Surface>& surface, const DeviceOptions& options);

    // Draws into the surface, or offscreen when there is none. Throws `std::runtime_error` when Vulkan cannot start on this machine.
    Device(const std::optional<Surface>& surface, const Settings& settings);
    ~Device() override;

    [[nodiscard]] Language getLanguage() const noexcept override;
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const Capabilities& getCapabilities() const noexcept override;
    [[nodiscard]] NativeHandles getNativeHandles() const noexcept override;
    [[nodiscard]] NativeImage getNativeImage(Image image) const override;
    [[nodiscard]] NativeBuffer getNativeBuffer(Buffer buffer) const override;
    [[nodiscard]] NativeScope beginNativeScope(std::span<const NativeUse> uses) override;
    void endNativeScope(std::span<const NativeUse> left) override;
    [[nodiscard]] std::string getAdapterName() const override;
    [[nodiscard]] std::optional<GpuFrameTime> getGpuFrameTime() const noexcept override;
    void setPassTiming(bool enabled) override;
    [[nodiscard]] std::span<const PassTime> getPassTimes() const noexcept override;
    [[nodiscard]] std::optional<double> getInputAge() const noexcept override;
    void readPools(std::vector<Pool>& pools) const override;
    [[nodiscard]] std::size_t getSpareBytes() const noexcept override;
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
        return pass.turns;
    }

    void applyViewport(const math::Rect2D& window) override;
    void applyScissor(const math::Rect2D& window) override;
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

    // Vulkan has no clock of the display that calls the app, so the platform plays the frames itself and the wait for the display paces them.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;

    // Frees the memory blocks that no object uses and the chunks of the upload arenas that the last frames left empty, through the Vulkan Memory Allocator.
    void trim() override;

    void resizeSurface(const Surface::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const Surface& surface) override;
    [[nodiscard]] int addSurface(const Surface& surface) override;
    void resizeSurface(int number, const Surface::Size& size) override;
    void removeSurface(int number) override;

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, PixelLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    [[nodiscard]] DynamicRange getDynamicRange() const override;
    [[nodiscard]] Gamut getGamut() const override;
    void beginCapture(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path endCapture() override;

    // Whether the device draws its passes with dynamic rendering rather than render passes.
    [[nodiscard]] bool isRenderingDynamically() const noexcept {
        return dynamicRendering;
    }

    // The present mode that the swapchain of a surface presents with, or nothing while the surface has no swapchain.
    [[nodiscard]] std::optional<VkPresentModeKHR> getPresentMode(int surface) const;

  private:
    // The tests make the device report the loss of its GPU, which no GPU of a test machine loses on demand.
    friend class VulkanDeviceTest;

    static constexpr VkDeviceSize kStagingChunkSize = VkDeviceSize{8} * 1024 * 1024;
    static constexpr VkDeviceSize kUniformChunkSize = VkDeviceSize{1} * 1024 * 1024;
    static constexpr VkDeviceSize kStreamBufferAlignment = 256;

    // The stages and accesses of every command that reads or writes a buffer, which the uploads of the data of new buffers make their writes visible to.
    static constexpr VkPipelineStageFlags kBufferStages = VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
    static constexpr VkAccessFlags kBufferAccesses = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT | VK_ACCESS_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_UNIFORM_READ_BIT | VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
    static constexpr std::uint32_t kNoSet = 0xFFFFFFFFU;

    // The sample counts of the contract, whose bits are the counts as the bits of Vulkan are.
    static constexpr VkSampleCountFlags kContractSampleCounts = VK_SAMPLE_COUNT_1_BIT | VK_SAMPLE_COUNT_2_BIT | VK_SAMPLE_COUNT_4_BIT | VK_SAMPLE_COUNT_8_BIT;

    struct Frame {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer uploads = VK_NULL_HANDLE;
        // The parts of the frame, each a submission of its own, and the one that records.
        std::vector<VkCommandBuffer> parts;
        std::size_t part = 0;
        VkCommandBuffer graphics = VK_NULL_HANDLE;
        VkFence fence = VK_NULL_HANDLE;
        VkQueryPool timestamps = VK_NULL_HANDLE;
        std::uint64_t serial = 0;
        bool submitted = false;
        // Whether a trim waits for the frame to finish, so the chunks of its rings that its last use left empty go once it begins again.
        bool trim = false;
    };

    // The timestamps at the start and the end of a frame, which come before those of its passes among its queries.
    static constexpr std::uint32_t kFrameQueries = 2;

    // A set of occlusion queries, whose pool holds the queries of each frame in flight one after the other, and the last frame that reset its part of them.
    struct QuerySetRecord {
        QueryResults results;
        VkQueryPool pool = VK_NULL_HANDLE;
        std::uint64_t resetSerial = 0;

        [[nodiscard]] std::uint32_t getQuery(std::size_t slot, std::uint32_t index) const noexcept {
            return static_cast<std::uint32_t>(slot) * static_cast<std::uint32_t>(results.getCount()) + index;
        }
    };

    struct OpenQuery {
        VkQueryPool pool = VK_NULL_HANDLE;
        std::uint32_t index = 0;
    };

    // A buffer, which a stream one holds once for each frame in flight at the stride, and whose current copy changes with the first write of a frame. A buffer that is no stream keeps the state of its accesses, from which its barriers come.
    struct BufferRecord {
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        std::byte* mapped = nullptr;
        VkDeviceSize stride = 0;
        std::uint32_t copies = 1;
        std::uint32_t current = 0;
        std::uint64_t writtenSerial = 0;
        BufferRules::Description description{};
        AccessState access{};
    };

    struct AttachmentView {
        int mipLevel = 0;
        int layer = 0;
        int views = 1;
        VkImageView view = VK_NULL_HANDLE;
    };

    // An image or a view of one. Every mip level and layer of an image rests in one layout between the passes, copies and mip generations that move some of them out of it and back, so a pass that draws into some mip levels and layers samples the others in that layout. An image lists the ids of its views, which go with it, while a view holds no image and owns only the view that draws sample, and an image of another owner, such as the runtime of an XR session, keeps the image of its owner.
    struct ImageRecord {
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkImageView sampleView = VK_NULL_HANDLE;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        VkImageLayout restLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT;
        ImageRules::Description description{};
        std::vector<AttachmentView> attachmentViews{};
        std::vector<std::uint64_t> views{};
        // The view of each mip level of a storage image, which a storage image slot writes in the general layout that the image rests in, and the state of the accesses of each mip level, from which the barriers of dispatches come.
        std::vector<VkImageView> storageViews{};
        std::vector<AccessState> levels{};

        // The layer of an image of another owner that the record draws into as its first layer, such as one face of a cube.
        int layer = 0;

        // The map of density of an image of another owner with foveation, which shades every pass that draws into the image, with its views of the layers that those passes draw.
        VkImage densityMap = VK_NULL_HANDLE;
        std::vector<AttachmentView> densityViews{};

        // The memory of a frame of a buffer of the platform, which holds the buffer, and the release of the frame, which runs once the GPU read it last.
        VkDeviceMemory frameMemory = VK_NULL_HANDLE;
        FrameHold frameHold{};

        // The conversion of the colors of a frame of video in planes of YCbCr, whose sampler the frame slots that sample the frame take as their immutable sampler, or none.
        YcbcrConversions::Conversion conversion{};
    };

    // A mip level of a storage image that a dispatch of the compute pass that is open wrote.
    struct StoredLevel {
        std::uint64_t image = 0;
        int mipLevel = 0;
    };

    // Staged pixels that a copy moves into a part of an image.
    struct ImageCopy {
        VkBuffer source = VK_NULL_HANDLE;
        VkImage destination = VK_NULL_HANDLE;
        VkBufferImageCopy region{};
    };

    struct SamplerRecord {
        VkSampler sampler = VK_NULL_HANDLE;
        SamplerRules::Description description{};
    };

    // A slot of a program at its binding number. A texture of a stream frame is a combined image sampler, which samples through the sampler of the frames of the device.
    struct SlotBinding {
        int slot = 0;
        std::uint32_t binding = 0;
        bool combined = false;
    };

    // A program, whose record stays while pipelines that draw into the swapchain may make themselves again with its modules after its handle was destroyed.
    struct ProgramRecord {
        VkShaderModule vertex = VK_NULL_HANDLE;
        VkShaderModule fragment = VK_NULL_HANDLE;
        VkShaderModule compute = VK_NULL_HANDLE;
        std::string vertexEntry;
        std::string fragmentEntry;
        std::string computeEntry;
        std::string label;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkDescriptorSetLayout uniformLayout = VK_NULL_HANDLE;
        std::uint32_t uniformSet = kNoSet;
        VkDescriptorSetLayout resourceLayout = VK_NULL_HANDLE;
        std::uint32_t resourceSet = kNoSet;
        std::vector<DescriptorCache::UniformBlock> uniformBlocks;
        std::array<int, kMaxBlocks> blockIndices{};
        std::vector<StorageBinding> storageBuffers;
        std::vector<SlotBinding> textures;
        std::vector<SlotBinding> samplers;
        std::vector<SlotBinding> storageImages;
        // The specialization constants that the program sets to true, one 32-bit boolean each, which every pipeline of the program specializes its stages with.
        std::vector<VkSpecializationMapEntry> constants;
        std::vector<VkBool32> constantValues;
        ProgramSlots::Description slots{};
        int pipelines = 0;
        bool destroyed = false;

        // The bindings of the resource set and the layouts of every set of a program that samples stream frames, from which the layouts that name the samplers of the conversions of its frames come.
        std::vector<LayoutCache::Binding> resourceBindings;
        std::vector<VkDescriptorSetLayout> setLayouts;
    };

    // A pipeline whose layout names the immutable samplers of the conversions of the frames of video at the frame slots of its program, for passes that a map of density shades or not, made the first time a draw binds such frames.
    struct ConvertedPipeline {
        std::array<VkSampler, kMaxTextures> samplers{};
        bool foveated = false;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkDescriptorSetLayout resourceLayout = VK_NULL_HANDLE;
        VkPipeline pipeline = VK_NULL_HANDLE;
    };

    // A pipeline, with the twin of it that passes shaded by a map of density draw with, made the first time such a pass applies the pipeline, and its pipelines for the conversions of the frames of video that its program samples.
    struct PipelineRecord {
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkPipeline foveated = VK_NULL_HANDLE;
        std::uint64_t program = 0;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        PipelineRules::Description description{};
        std::uint32_t generation = 0;
        PipelineState progress = PipelineState::Ready;
        std::shared_ptr<const StoredPipeline> stored{};
        std::vector<ConvertedPipeline> converted{};
    };

    // A pipeline that compiles on the queue of its description, with the program whose modules the compilation reads, which stay while it runs even when both handles were destroyed.
    struct CompiledPipeline {
        std::uint64_t pipeline = 0;
        std::uint64_t program = 0;
        std::string label;
    };

    using Compiles = PipelineCompiles<CompiledPipeline, VkPipeline>;

    // The swapchain of a surface, the window or one that `addSurface` made, with its settings and what the frame that records holds of it: the image it acquired and whether a pass drew into that image. The window keeps its place while it has no swapchain.
    struct SurfaceChain {
        std::unique_ptr<Swapchain> swapchain;
        Swapchain::Settings settings;

        // The window of the surface, on which the device makes a new surface once the window system took this one back.
        Surface window;
        bool dirty = false;
        bool acquired = false;
        bool drawn = false;
        std::uint32_t imageIndex = 0;

        // The serial of the frame whose acquire found no image of the swapchain, whose later passes into the surface draw nothing instead of asking again.
        std::uint64_t refusedSerial = 0;

        // The transactions of the window, where the platform offers them, with the frames that present through them where the GPU draws into the buffers of the platform, and whether the frame that records draws into one of those frames at the image index instead of the swapchain.
        WindowTransactions* transactions = nullptr;
        std::unique_ptr<WindowFrames> windowFrames;
        bool transacted = false;

        [[nodiscard]] VkImage getImage() const noexcept {
            return transacted ? windowFrames->getImage(imageIndex) : swapchain->getImage(imageIndex);
        }

        [[nodiscard]] VkImageView getView() const noexcept {
            return transacted ? windowFrames->getView(imageIndex) : swapchain->getView(imageIndex);
        }
    };

    // The color format, depth format and sample count of the swapchain of the window that pipelines drawing into a swapchain take, whose generation changes with any of them. The swapchains of the other surfaces take them too.
    struct SwapchainTarget {
        VkFormat color = VK_FORMAT_B8G8R8A8_UNORM;
        VkFormat depth = VK_FORMAT_D24_UNORM_S8_UINT;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        std::uint32_t generation = 0;
    };

    struct AttachmentTarget {
        VkImageView view = VK_NULL_HANDLE;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        VkAttachmentLoadOp load = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        VkAttachmentStoreOp store = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        VkAttachmentLoadOp stencilLoad = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        VkAttachmentStoreOp stencilStore = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        VkClearValue clear{};
        VkImageView resolveView = VK_NULL_HANDLE;
        VkFormat resolveFormat = VK_FORMAT_UNDEFINED;
        VkResolveModeFlagBits resolveMode = VK_RESOLVE_MODE_NONE;
    };

    // The attachments of a pass as both ways of recording passes take them, with the mask of its views, none for a pass of one view, the view of the map of density that shades it, none for a pass that draws every pixel, and the view of the image of its shading rates, or none.
    struct PassTarget {
        std::array<AttachmentTarget, kMaxColorTargets> colors{};
        std::uint32_t colorCount = 0;
        AttachmentTarget depth{};
        bool hasDepth = false;
        VkExtent2D extent{};
        std::uint32_t viewMask = 0;
        VkImageView densityMap = VK_NULL_HANDLE;
        VkImageView shadingRates = VK_NULL_HANDLE;
    };

    // A part of an image that a pass moves out of its resting layout, and back once the pass ends, with the stages and the accesses that the pass uses it in.
    struct Transition {
        VkImage image = VK_NULL_HANDLE;
        VkImageSubresourceRange range{};
        VkImageLayout attachmentLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        VkImageLayout fromLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkImageLayout restLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkPipelineStageFlags stages = 0;
        VkAccessFlags access = 0;
    };

    struct PassState {
        bool skipped = false;
        bool swapchain = false;
        bool labeled = false;
        VkExtent2D extent{};
        // The quarter turns of the images of a swapchain pass and the size of its window before them.
        int turns = 0;
        VkExtent2D window{};
        std::array<Transition, RenderPassCache::kMaxViews> transitions{};
        std::size_t transitionCount = 0;
        // Whether a map of density shades the pass, whose pipelines are then the twins that such passes take.
        bool foveated = false;
        // The render pass, 0 under dynamic rendering, the formats of the first color and of the depth and the samples of the pass, which a native scope inside it hands over.
        NativeScope native{};
    };

    // What the draws of a pass bound so far, so a draw sends only what changed, with the layout of the pipeline that is bound, the one of its program or of a conversion of its frames. Each uniform block of the program, by its index, reads its buffer from its dynamic offset, a chunk of the uniform arena or a uniform buffer of the bindings.
    struct DrawState {
        PipelineRecord* pipeline = nullptr;
        ProgramRecord* program = nullptr;
        VkPipeline boundPipeline = VK_NULL_HANDLE;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        VkDescriptorSetLayout resourceLayout = VK_NULL_HANDLE;
        Bindings bindings;
        bool vertexDirty = true;
        bool indexDirty = true;
        bool resourcesDirty = true;
        bool uniformsDirty = true;
        VkDescriptorSet uniformSet = VK_NULL_HANDLE;
        std::uint32_t uniformMask = 0;
        std::array<VkBuffer, kMaxBlocks> uniformBuffers{};
        std::array<std::uint32_t, kMaxBlocks> uniformOffsets{};
    };

    // The state of the rasterizer that the pass asked for, of which a draw records what changed since the last one.
    struct RasterState {
        VkViewport viewport{};
        VkRect2D scissor{};
        std::array<float, 4> blendColor{};
        std::uint32_t stencilReference = 0;
        bool viewportDirty = true;
        bool scissorDirty = true;
        bool blendColorDirty = true;
        bool stencilReferenceDirty = true;
    };

    void createFrames();
    [[nodiscard]] void* getRenderDocDevice() const noexcept;
    void fillCapabilities();
    [[nodiscard]] bool isFeatureEnabled(PixelFormat format) const noexcept;
    [[nodiscard]] std::uint8_t getSampleCounts(VkFormat format, bool depth) const;
    [[nodiscard]] std::uint8_t getSampledCounts(VkFormat format, std::uint8_t sampleCounts) const;
    [[nodiscard]] int chooseSamples(int asked);
    void makeFrameSampler();
    void readDriverIssues();
    void shutdown() noexcept;

    [[nodiscard]] bool ensureFrame();
    void completeFrame(std::size_t slot);
    void collectPassTimes(std::size_t slot);
    void collectQueries(std::size_t slot);
    void pollFrames();
    void releaseRetired(std::uint64_t completed);
    void waitForSurfaces();
    void waitForPresents();
    void waitForNextFrame();
    void markLost(VkResult result);
    void abandonFrame() noexcept;
    void waitIdle();

    // Waits until the GPU finished the frames and the readbacks, and gives whether it did. A GPU that went silent loses the device.
    [[nodiscard]] bool waitForWork();
    void loseSilently();
    void finishTrim();
    void forgetDestroyedUniforms() noexcept;

    [[nodiscard]] static std::vector<std::unique_ptr<SurfaceChain>> makeChains(const Instance& owner, const std::optional<Surface>& surface);
    [[nodiscard]] SurfaceChain* findChain(int surface) const noexcept;
    [[nodiscard]] SurfaceChain& requireChain(int surface) const;
    [[nodiscard]] SurfaceChain& requireAddedChain(int surface) const;
    void forgetViews(std::span<const VkImageView> views);
    void reconfigureSwapchain(SurfaceChain& chain);
    void renewSurface(SurfaceChain& chain);
    void releaseSwapchainViews(SurfaceChain& chain);
    void configureWindowFrames(SurfaceChain& chain);
    [[nodiscard]] bool presentsWithWindow(SurfaceChain& chain);
    [[nodiscard]] bool acquireWindowFrame(SurfaceChain& chain);
    void releaseWindowFrame(SurfaceChain& chain, VkCommandBuffer commands);
    [[nodiscard]] const Swapchain* findTargetSwapchain() const noexcept;
    // The color format of the swapchains that exist, or `VK_FORMAT_UNDEFINED` while none does.
    [[nodiscard]] VkFormat getDrawnFormat() const noexcept;
    [[nodiscard]] VkColorSpaceKHR chooseColorSpace() const noexcept;
    void updateSwapchainTarget();
    [[nodiscard]] bool acquireSwapchainImage(SurfaceChain& chain);

    [[nodiscard]] static AccessState startAccess(Accesses reads) noexcept;
    static void checkImageLimits(const ImageDesc& desc, const VkImageCreateInfo& info, const VkImageFormatProperties& supported);
    [[nodiscard]] VkFormat resolveFormat(PixelFormat format) const noexcept;
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    [[nodiscard]] VkImageView makeSampleView(const ImageRecord& image, const ViewDesc& range);
    [[nodiscard]] VkImageView getAttachmentView(ImageRecord& record, int mipLevel, int layer, int views);
    [[nodiscard]] VkImageView findDensityView(const PassDesc& desc, int views);
    [[nodiscard]] VkImageView makeLayerView(VkImage image, VkFormat format, VkImageAspectFlags aspects, int mipLevel, int layer, int views);
    [[nodiscard]] math::Rect2D getPassPixels(const math::Rect2D& window) const noexcept;
    void uploadLevels(const ImageRecord& record, std::span<const std::span<const std::byte>> levels);
    void clearImage(const ImageRecord& record);
    void restImage(const ImageRecord& record);
    void uploadBuffer(const BufferRecord& record, std::span<const std::byte> data);
    void writeStream(BufferRecord& record, std::size_t offset, std::span<const std::byte> data);
    void recordBufferCopy(VkBuffer source, VkDeviceSize sourceOffset, BufferRecord& destination, VkDeviceSize destinationOffset, VkDeviceSize size, AccessState::Barrier sourceBarrier);
    void releaseImage(ImageRecord& record, std::uint64_t serial);
    void releaseProgram(ProgramRecord& record, std::uint64_t serial);
    void forgetProgramUse(std::uint64_t program, std::uint64_t serial) noexcept;

    [[nodiscard]] PipelineBuild prepareBuild(std::shared_ptr<const StoredPipeline> stored, const ProgramRecord& program, VkPipelineLayout layout, bool foveated = false);
    [[nodiscard]] VkPipeline buildPipeline(const std::shared_ptr<const StoredPipeline>& stored, const ProgramRecord& program, VkPipelineLayout layout, bool foveated = false);
    void landPipelines();
    [[nodiscard]] VkPipeline getFoveatedPipeline(PipelineRecord& record);
    [[nodiscard]] const ConvertedPipeline& getConvertedPipeline(PipelineRecord& record, const ProgramRecord& program, const std::array<VkSampler, kMaxTextures>& immutables, bool foveated);
    void retireConvertedPipelines(PipelineRecord& record) noexcept;
    void applyConversions();
    void rebuildPipeline(PipelineRecord& record);

    void recordPass(const PassDesc& desc, const PassRules::Extent& extent);
    void beginSwapchainPass(const PassDesc& desc);
    void beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent);
    void addTransition(const ImageRecord& record, int mipLevel, int layer, int views, bool keeps, bool resolvesDepth);
    [[nodiscard]] static std::uint32_t getViewMask(int views) noexcept;
    void beginRendering(const PassTarget& target, std::string_view label);
    void endRendering();
    void beginPassTime(std::string_view label, bool compute);
    void endPassTime();
    void endSwapchainRendering();
    void resetDrawState() noexcept;

    // Sets the viewport, the scissor, the blend color and the stencil reference that a pass begins with.
    void applyPassDefaults();
    void beginWindowPart();
    [[nodiscard]] VkResult submitParts(const Frame& frame);

    // Moves every image that a native scope uses between the layout it rests in and the layout of the scope, the way in as the scope begins and the way out as it ends, in one barrier that also makes every write before it visible to every access after it.
    void moveNativeImages(std::span<const NativeUse> uses, bool leaving);
    [[nodiscard]] static bool sharesUniforms(const ProgramRecord& first, const ProgramRecord& second) noexcept;
    void bindVertexBuffers();
    void bindIndexBuffer();
    void bindResources();
    [[nodiscard]] VkDescriptorSet getResourceSet(const ProgramRecord& program, VkDescriptorSetLayout layout, const std::array<Buffer, kMaxStorageBuffers>& boundBuffers, const std::array<Image, kMaxTextures>& boundTextures, const std::array<Sampler, kMaxSamplers>& boundSamplers, std::span<const StorageImage> boundImages);
    [[nodiscard]] VkShaderModule makeModule(std::span<const std::byte> bytecode, std::string_view label);
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    void feedUniformBlocks(const Bindings& bindings);
    void recordBarrier(const AccessState::Barrier& barrier);
    void prepareDispatch(AccessState::Barrier barrier);
    void useImage(Image image, int mipLevel, Accesses access, AccessState::Barrier& barrier);
    void bindDrawState(bool indexed);
    void bindRasterState();
    void bindUniforms();
    [[nodiscard]] UploadMemory::Arena::Allocation allocateUniform(std::size_t index, std::size_t size);
    void setUniformBlock(std::size_t index, VkBuffer buffer, VkDeviceSize offset) noexcept;

    // The requests that the instance and the context meet while the device starts.
    DeviceRequestList requests;
    std::unique_ptr<Instance> instance;
    // The captures of RenderDoc when RenderDoc launched the app.
    FrameCapture capture{renderdoc::Capturer::find(getRenderDocDevice()), renderdoc::Capturer::kMissing};

    // The swapchains of the surfaces at their numbers, the window at 0, with an empty place for a surface that went away.
    std::vector<std::unique_ptr<SurfaceChain>> chains;
    WindowSamples windowSamples;
    std::unique_ptr<Context> context;
    Retired::Queue releases;
    YcbcrConversions conversions;
    LayoutCache layouts;
    DescriptorCache descriptors;
    RenderPassCache renderPasses;
    UploadMemory stagingMemory;
    UploadMemory uniformMemory;
    UploadMemory::Arena staging;
    UploadMemory::Arena uniforms;
    // The alignment of the offsets of uniform blocks in the arena, which Vulkan bounds by `kUniformBufferAlignment`.
    std::size_t uniformAlignment = 0;
    ReadbackQueue readbacks;
    std::shared_ptr<PreparedModules> prepared;
    const VolkDeviceTable& vk;
    // The cache of the pipelines, which a device that failed to start or ended has none of.
    std::optional<PipelineCache> pipelineCache;

    // The sampler of the combined image samplers of stream frames, which read their base level with a linear filter, clamped to their edges.
    VkSampler frameSampler = VK_NULL_HANDLE;
    PFN_vkCmdBeginRendering beginRenderingCommand = nullptr;
    PFN_vkCmdEndRendering endRenderingCommand = nullptr;
    PFN_vkCmdDrawIndirectCount drawIndirectCountCommand = nullptr;
    PFN_vkCmdDrawIndexedIndirectCount drawIndexedIndirectCountCommand = nullptr;
    bool dynamicRendering = false;
    bool labels = false;
    // The color space that the swapchains ask for, extended sRGB for a device of extended range and Display P3 for one of standard range that asks for it, where the loader offers them.
    bool extendedRange = false;
    bool displayP3 = false;
    VkColorSpaceKHR colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    // Whether a pass that keeps the depth of a format without stencil also stores it and keeps the stencil, which the driver issues ask of a driver that reads such depth as cleared otherwise.
    bool storeKeptDepth = false;
    // The longest wait for the next image of a swapchain, which is endless where the driver issues say the platform takes no other.
    std::uint64_t acquireTimeout = Swapchain::kAcquireTimeout;
    Capabilities capabilities;

    HandleTable<BufferRecord> buffers{"buffer"};
    HandleTable<ImageRecord> images{"image"};
    HandleTable<SamplerRecord> samplers{"sampler"};
    HandleTable<ProgramRecord> programs{"program"};
    HandleTable<PipelineRecord> pipelines{"pipeline"};
    HandleTable<QuerySetRecord> querySets{"query set"};
    Compiles compiles;

    std::array<Frame, kFramesInFlight> frames{};
    std::size_t frameIndex = 0;
    bool frameOpen = false;
    bool bufferUploads = false;

    // Whether a frame presented a surface since the platform last waited for the display.
    bool presentedSinceWait = false;

    // Whether the frame that records presents with the window, which its commit ends.
    bool withWindow = false;
    std::uint64_t nextSerial = 1;
    std::uint64_t completedSerial = 0;
    std::optional<GpuFrameTime> gpuFrameTime;
    PassTimeline timeline;
    PassTimes passTimes{kFramesInFlight};
    // The pass that is being timed and the occlusion query that is open.
    std::optional<std::size_t> timedPass;
    OpenQuery openQuery;
    bool lost = false;

    // Whether the GPU went silent, after which nothing waits for it again.
    bool silent = false;
    // The serial of the last frame that may use an object released before the trim, after which the empty memory blocks go.
    std::optional<std::uint64_t> trimSerial;

    SwapchainTarget swapchainTarget;
    bool swapchainRendering = false;
    int renderingSurface = 0;

    FrameRules rules;
    RecordedBundles bundles;
    PassState pass;
    DrawState bound;
    RasterState raster;

    // Whether the part of the frame that records drew a pass or ran a dispatch, and whether the frame draws into a window.
    bool partDraws = false;
    bool frameShows = false;

    // The compute pipeline that the compute pass applied last with its program and bindings, and the buffers and the mip levels of storage images that its dispatches wrote, whose writes become visible to every read that may follow when it ends.
    const PipelineRecord* computePipeline = nullptr;
    const ProgramRecord* computeProgram = nullptr;
    ComputeBindings computeBindings{};
    std::vector<std::uint64_t> computeBuffers;
    std::vector<StoredLevel> computeLevels;
    bool computeLabeled = false;
    std::string labelText;
    std::vector<VkImageMemoryBarrier> imageBarriers;
    std::vector<VkBufferImageCopy> copyRegions;
    std::vector<ImageCopy> imageCopies;
    std::vector<VkWriteDescriptorSet> descriptorWrites;
    std::vector<VkDescriptorImageInfo> descriptorImages;
    std::vector<VkDescriptorBufferInfo> descriptorBuffers;

    // The semaphores and stages of the submission of a frame, which waits for the image of every swapchain it draws into and signals each for its presentation.
    std::vector<VkSemaphore> waitSemaphores;

    // The stages that wait for the fence of a video frame, and that its barrier, which takes the frame from its producer, waits for in turn.
    static constexpr VkPipelineStageFlags kFrameWaitStages = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;

    std::uint64_t adapter = 0;

    // The semaphores of the fences of the video frames that the open frame imported, which its submission waits for.
    std::vector<HardwareBuffers::Fence> frameWaits;
    std::vector<VkPipelineStageFlags> waitStages;
    std::vector<VkSemaphore> signalSemaphores;

    // What the part of the frame that is submitted waits for, with the value of each timeline semaphore.
    std::vector<VkSemaphore> partSemaphores;
    std::vector<VkPipelineStageFlags> partStages;
    std::vector<std::uint64_t> partValues;
};

} // namespace haylen::gpu::vulkan
