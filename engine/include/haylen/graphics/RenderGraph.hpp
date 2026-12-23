#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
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

// The passes of a frame as a graph, which 2D, 3D and XR share: each pass says which images it samples and which it draws into, and the graph orders the passes by what they read, drops the passes whose images nothing reads, makes the images that live inside the frame and lets two of them share one image of the device when their lives do not overlap, picks the loads and stores that keep only what a later pass reads, which tile GPUs never write back to memory, and runs passes that draw into the same images one after another in one pass of the device. Every write of an image makes a new version of it, which a later pass names to read what that write drew, so a pass may come before the pass that writes what it reads. Building, compiling and running a graph that repeats the one before it allocates nothing, and every method runs on the frame thread.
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

    // What a compiled graph holds, for the inspector and the scripts: each pass with the pass of the device it runs in, which a pass that the graph dropped lacks, and each image with the image of the device it takes.
    struct Description {
        struct PassInfo {
            std::string name;
            std::optional<std::size_t> devicePass;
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

    explicit RenderGraph(Device& graphicsDevice);
    ~RenderGraph();

    RenderGraph(const RenderGraph&) = delete;
    RenderGraph& operator=(const RenderGraph&) = delete;

    // Drops the passes and images of the frame while their storage stays, so the next frame builds its graph without allocating. Names stay valid until then.
    void clear() noexcept;

    // An image that the graph makes for the frame, which holds nothing until a pass draws into it, and an image of the device that outlives the frame, such as a render target of the app, whose contents a pass may read and whose last version the frame always keeps.
    [[nodiscard]] Resource createImage(std::string_view name, const ImageDesc& desc);
    [[nodiscard]] Resource importImage(std::string_view name, gpu::Device::Image image, const ImageDesc& desc);

    // Adds a pass that runs the function inside its pass of the device, with the images that it draws into bound as its attachments.
    [[nodiscard]] Pass addPass(std::string_view name, Execute execute);

    // The pass samples the version of the image. Throws `std::invalid_argument` for a pass or a version that the graph does not hold.
    void read(Pass pass, Resource resource);

    // The pass draws into the next free color attachment, or into its depth, over the version of the image, and returns the version that it draws. Without an attachment it clears the image to transparent and the depth to 1. Throws `std::invalid_argument` for a version that another pass already draws over, for a color format on the depth or a depth format on a color, for more colors than `kMaxColors`, for a second depth, and for attachments of different sizes.
    [[nodiscard]] Resource writeColor(Pass pass, Resource resource);
    [[nodiscard]] Resource writeColor(Pass pass, Resource resource, const Attachment& attachment);
    [[nodiscard]] Resource writeDepth(Pass pass, Resource resource);
    [[nodiscard]] Resource writeDepth(Pass pass, Resource resource, const Attachment& attachment);

    // Orders the passes, drops those whose images reach no import, makes the images of the device and the passes they run in. Throws `std::logic_error` with the names of the passes of a cycle, of a pass that reads an image before any pass draws it, and of a pass that samples an image it draws into.
    void compile();

    // Runs the passes in their order through the passes of the composer, each pass in a debug group of its name.
    void execute(FrameComposer& composer);

    // The image of the device that a version takes while the graph runs.
    [[nodiscard]] gpu::Device::Image getImage(Resource resource) const;

    // Builds the description of the graph that compiled last, which allocates.
    [[nodiscard]] Description getDescription() const;

  private:
    struct Version {
        std::uint32_t image = kNone;
        std::uint32_t writer = kNone;
        std::uint32_t next = kNone;
    };

    // An image of the graph with its last version, and what compiling finds: the first and the last pass of the device that use it, whether a pass samples it, and the image of the device it takes.
    struct GraphImage {
        std::string_view name;
        ImageDesc desc;
        bool imported = false;
        gpu::Device::Image importedImage{};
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
        bool alive = false;
        std::uint32_t devicePass = kNone;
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

    // An image of the device that images of the graph share, kept between frames, and whether the graph compiling now gave it out up to a place of the order.
    struct DeviceImage {
        ImageDesc desc;
        bool memoryless = false;
        GpuObject<gpu::Device::Image> image;
        std::uint32_t busyUntil = kNone;
        bool used = false;
    };

    [[nodiscard]] GraphPass& getPass(Pass pass);
    [[nodiscard]] const Version& getVersion(Resource resource) const;
    [[nodiscard]] Resource write(Pass pass, Resource resource, const Attachment& attachment, bool depth);
    [[nodiscard]] std::uint32_t getImageOf(std::uint32_t version) const noexcept;

    void findEdges();
    void addReadEdges(std::uint32_t reader, std::uint32_t version, bool sampled);
    void sortPasses();
    [[noreturn]] void refuseCycle();
    void cullPasses();
    void findDevicePasses();
    [[nodiscard]] bool canMerge(const GraphPass& previous, const GraphPass& next) const;
    void findLifetimes();
    void useImage(std::uint32_t version, std::uint32_t devicePass, bool sampled);
    void placeImages();
    [[nodiscard]] gpu::Device::Store getStore(std::uint32_t version, std::uint32_t devicePass) const;
    void runDevicePass(FrameComposer& composer, std::size_t first, std::size_t end);

    Device& device;
    std::vector<GraphImage> images;
    std::vector<Version> versions;
    std::vector<GraphPass> passes;
    std::vector<Read> reads;

    // The edges between the passes, the passes that wait for none of them yet, the order of the passes that run and the path that a cycle takes.
    std::vector<Edge> edges;
    std::vector<std::uint32_t> incoming;
    std::vector<std::uint32_t> order;
    std::vector<std::uint32_t> walk;
    std::uint32_t devicePassCount = 0;
    std::vector<DeviceImage> deviceImages;
    bool compiled = false;
};

} // namespace haylen::graphics
