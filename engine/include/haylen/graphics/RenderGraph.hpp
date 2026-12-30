#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/InplaceFunction.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics {

class Device;
class FrameComposer;
class RenderTarget;

// The passes of a frame as a graph, which 2D, 3D and XR share: each pass says which images it samples and which it draws into, and the graph orders the passes by what they read, drops the passes whose images nothing reads, makes the images that live inside the frame and lets two of them share one image of the device when their lives do not overlap, picks the loads and stores that keep only what a later pass reads, which tile GPUs never write back to memory, and runs passes that draw into the same images one after another in one pass of the device. Every write of an image makes a new version of it, which a later pass names to read what that write drew, so a pass may come before the pass that writes what it reads. A step is work that runs between the passes of the device, in its place among them, such as the passes that a renderer records on its own. Building, compiling and running a graph that repeats the one before it allocates nothing, and every method runs on the frame thread.
class RenderGraph final {
  public:
    // A version of an image of the graph, which a pass reads or draws over.
    struct Resource {
        std::uint32_t index = kNone;

        [[nodiscard]] bool isValid() const noexcept {
            return index != kNone;
        }

        friend bool operator==(Resource, Resource) = default;
    };

    struct Pass {
        std::uint32_t index = kNone;

        friend bool operator==(Pass, Pass) = default;
    };

    // An image of the graph covers one mip level and one layer, a color or a depth by its format.
    struct ImageDesc {
        int width = 1;
        int height = 1;
        gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;

        friend bool operator==(const ImageDesc&, const ImageDesc&) = default;
    };

    // How a pass begins with an image it draws into: cleared to its value, with what the version it names holds, which reads that version, or with nothing that it keeps.
    struct Attachment {
        gpu::Device::Load load = gpu::Device::Load::Clear;
        math::Color clear = math::Color::transparent();
        float clearDepth = 1.0F;
        std::uint8_t clearStencil = 0;
    };

    // What a compiled graph holds, for the inspector and the scripts: each pass with the pass of the device it runs in, which a pass that the graph dropped and a step lack, and each image with the image of the device it takes.
    struct Description {
        struct PassInfo {
            std::string name;
            std::optional<std::size_t> devicePass;
            bool step = false;
        };

        struct ImageInfo {
            std::string name;
            ImageDesc desc;
            bool imported = false;
            bool memoryless = false;
            std::optional<std::size_t> deviceImage;
        };

        std::vector<PassInfo> passes;
        std::vector<ImageInfo> images;
        std::size_t devicePasses = 0;
        std::size_t deviceImages = 0;

        // The bytes of the images that the graph makes, as one image each would take, and as the images of the device that they share take.
        std::size_t imageBytes = 0;
        std::size_t deviceImageBytes = 0;
    };

    using Execute = core::InplaceFunction<void(const RenderGraph&)>;

    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;
    static constexpr std::size_t kMaxColors = 4;

    // The frames that an image of the device waits for a frame to need its size and format again, such as the sizes of a blur whose radius moves, and the bytes that the waiting images may hold, past which the oldest go back to the device.
    static constexpr std::uint32_t kSpareFrames = 120;
    static constexpr std::size_t kSpareBytes = 32U * 1024U * 1024U;

    explicit RenderGraph(Device& graphicsDevice);
    ~RenderGraph();

    RenderGraph(const RenderGraph&) = delete;
    RenderGraph& operator=(const RenderGraph&) = delete;

    // Drops the passes and images of the frame while their storage stays, so the next frame builds its graph without allocating. Names stay valid until then.
    void clear() noexcept;

    // An image that the graph makes for the frame, which holds nothing until a pass draws into it, and an image of the device that outlives the frame, such as a render target of the app, whose contents a pass may read and whose last version the frame always keeps.
    [[nodiscard]] Resource createImage(std::string_view name, const ImageDesc& desc);
    [[nodiscard]] Resource importImage(std::string_view name, gpu::Device::Image image, const ImageDesc& desc);

    // The first color of a render target, whose passes draw into its samples when it has several, which resolve into its texture as each pass of the device ends, and the swapchain of a surface with the size of its framebuffer, 0 for the window. A pass draws into the swapchain alone, with the depth and the stencil that the swapchain brings, and no pass samples it.
    [[nodiscard]] Resource importTarget(std::string_view name, const RenderTarget& target);
    [[nodiscard]] Resource importSwapchain(std::string_view name, int width, int height, int surface = 0);

    // Adds a pass that runs the function inside its pass of the device, with the images that it draws into bound as its attachments and the viewport and the scissor over all of them.
    [[nodiscard]] Pass addPass(std::string_view name, Execute execute);

    // Adds a step, which the graph always runs between two passes of the device, in the place where it was added. Its function begins and ends the passes that it needs, and `read` names the versions that it samples.
    Pass addStep(std::string_view name, Execute execute);

    // Puts the passes and steps that follow into a debug group until the matching pop, inside the groups open then. Only passes of one group share a pass of the device. Throws `std::logic_error` for a pop without a group.
    void pushGroup(std::string_view name);
    void popGroup();

    // How many passes and steps the graph holds, and what leaves the passes and steps from the first up to the end without their functions, such as those of a renderer that is gone, while their images still load and store.
    [[nodiscard]] std::size_t getPassCount() const noexcept;
    void dropFunctions(std::size_t first, std::size_t end) noexcept;

    // The pass samples the version of the image. Throws `std::invalid_argument` for a pass or a version that the graph does not hold.
    void read(Pass pass, Resource resource);

    // Lets go of the images of the device that the last graph left unused, as a low memory warning of the system asks, instead of keeping them for a later one.
    void releaseSpareImages();

    // The pass draws into the next free color attachment, or into its depth, over the version of the image, and returns the version that it draws. Without an attachment it clears the image to transparent and the depth to 1. Throws `std::invalid_argument` for a version that another pass already draws over, for a color format on the depth or a depth format on a color, for more colors than `kMaxColors`, for a second depth, for attachments of different sizes, for a swapchain with any other attachment and for a step.
    [[nodiscard]] Resource writeColor(Pass pass, Resource resource);
    [[nodiscard]] Resource writeColor(Pass pass, Resource resource, const Attachment& attachment);
    [[nodiscard]] Resource writeDepth(Pass pass, Resource resource);
    [[nodiscard]] Resource writeDepth(Pass pass, Resource resource, const Attachment& attachment);

    // Orders the passes and steps, drops the passes whose images reach no import, makes the images of the device and the passes they run in. Throws `std::logic_error` with the names of the passes of a cycle, of a pass that reads an image before any pass draws it, and of a pass that samples an image it draws into.
    void compile();

    // Runs the passes in their order through the passes of the composer, each pass in a debug group of its name.
    void execute(FrameComposer& composer);

    // The image of the device that a version takes while the graph runs, which draws sample. Throws `std::logic_error` inside a pass or a step that reads no version of the image, since another image may take its memory by then.
    [[nodiscard]] gpu::Device::Image getImage(Resource resource) const;

    // Whether the pass whose function runs is the first one of its pass of the device, so a renderer counts the passes of the device that it makes.
    [[nodiscard]] bool opensDevicePass() const noexcept;

    // Builds the description of the graph that compiled last, which allocates.
    [[nodiscard]] Description getDescription() const;

  private:
    // A version of an image, and whether a pass that runs samples it.
    struct Version {
        std::uint32_t image = kNone;
        std::uint32_t writer = kNone;
        std::uint32_t next = kNone;
        bool sampled = false;
    };

    // An image of the graph with its last version, and what compiling finds: the first and the last run that use it, whether a pass samples it, and the image of the device it takes. An imported image names the image that draws sample and the one that passes draw into, which differ where samples resolve, whether its samples stay past a pass, and the surface of a swapchain.
    struct GraphImage {
        std::string_view name;
        ImageDesc desc;
        bool imported = false;
        gpu::Device::Image importedImage{};
        gpu::Device::Image attachment{};
        bool losesSamples = false;
        std::optional<int> surface{};
        std::uint32_t last = kNone;
        std::uint32_t firstUse = kNone;
        std::uint32_t lastUse = 0;
        bool sampled = false;
        std::uint32_t deviceImage = kNone;
    };

    // A write of a pass makes its version over the version before it, which it reads when it keeps what that version holds.
    struct Write {
        std::uint32_t version = kNone;
        std::uint32_t over = kNone;
        Attachment attachment;
    };

    struct GraphPass {
        std::string_view name;
        Execute execute;
        std::array<Write, kMaxColors> colors{};
        std::size_t colorCount = 0;
        Write depth{};
        std::uint32_t group = kNone;
        bool step = false;
        bool silent = false;
        bool alive = false;

        // The place of the pass among the runs of the graph, where a run is a pass of the device with the passes that share it or a step, and the pass of the device.
        std::uint32_t run = kNone;
        std::uint32_t devicePass = kNone;
    };

    struct Group {
        std::string_view name;
        std::uint32_t parent = kNone;
        std::uint32_t depth = 0;
    };

    struct Read {
        std::uint32_t pass = kNone;
        std::uint32_t version = kNone;
    };

    // A pass that must run before another one, because the other reads what it draws or because it reads or draws a version that the other draws over, which only the first kind carries to the passes that the graph keeps.
    struct Edge {
        std::uint32_t from = kNone;
        std::uint32_t to = kNone;
        bool data = false;
    };

    // An image of the device that images of the graph share, kept between frames, the run up to which the graph compiling now gave it out, and the frames that left it unused.
    struct DeviceImage {
        ImageDesc desc;
        bool memoryless = false;
        GpuObject<gpu::Device::Image> image;
        std::uint32_t busyUntil = kNone;
        bool used = false;
        std::uint32_t unusedFrames = 0;

        [[nodiscard]] std::size_t getBytes() const noexcept;
    };

    [[nodiscard]] GraphPass& getPass(Pass pass);
    [[nodiscard]] const Version& getVersion(Resource resource) const;
    [[nodiscard]] Resource write(Pass pass, Resource resource, const Attachment& attachment, bool depth);
    [[nodiscard]] std::uint32_t getImageOf(std::uint32_t version) const noexcept;
    [[nodiscard]] std::span<const Read> getReads(std::uint32_t pass) const noexcept;
    [[nodiscard]] std::span<const Edge> getEdgesInto(std::uint32_t pass) const noexcept;

    void findEdges();
    void addReadEdges(std::uint32_t reader, std::uint32_t version, bool sampled);
    void sortPasses();
    [[noreturn]] void refuseCycle();
    void cullPasses();
    void findRuns();
    [[nodiscard]] bool canMerge(const GraphPass& previous, const GraphPass& next) const;
    void findLifetimes();
    void useImage(std::uint32_t version, std::uint32_t run, bool sampled);
    void trimDeviceImages();
    void placeImages();
    void placeImage(GraphImage& image);
    [[nodiscard]] gpu::Device::Image getDeviceImage(const GraphImage& image) const;
    [[nodiscard]] gpu::Device::Image getAttachment(std::uint32_t version) const;
    [[nodiscard]] gpu::Device::Store getStore(std::uint32_t version, std::uint32_t run) const;
    void runFunction(std::uint32_t pass);
    void runDevicePass(FrameComposer& composer, std::size_t first, std::size_t end);
    void beginDevicePass(FrameComposer& composer, const GraphPass& opening, const GraphPass& closing);

    // Closes and opens debug groups of the composer until the open ones are those of the group.
    void enterGroup(FrameComposer& composer, std::uint32_t group);
    void openGroups(FrameComposer& composer, std::uint32_t group, std::uint32_t outer);

    Device& device;
    std::vector<GraphImage> images;
    std::vector<Version> versions;
    std::vector<GraphPass> passes;
    std::vector<Group> groups;
    std::uint32_t buildingGroup = kNone;
    std::uint32_t runningGroup = kNone;
    std::uint32_t runningPass = kNone;

    // The reads by their pass once the graph compiles, the edges by the pass that waits, how many each pass waits for, the order of the passes that run, the path that a cycle takes and the images by the run that uses them first.
    std::vector<Read> reads;
    std::vector<Edge> edges;
    std::vector<std::uint32_t> incoming;
    std::vector<std::uint32_t> order;
    std::vector<std::uint32_t> walk;
    std::vector<std::uint32_t> placed;
    std::uint32_t devicePassCount = 0;
    std::vector<DeviceImage> deviceImages;
    bool compiled = false;
    bool opening = false;
};

} // namespace haylen::graphics
