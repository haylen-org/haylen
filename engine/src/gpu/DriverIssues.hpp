#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The drivers whose bugs the devices work around, each with the reason that the tests on its GPU showed. An entry names the graphics API, a piece of the name the driver gives its GPU, which an entry for every GPU leaves out, and the versions that have the bug where they are known, as a piece of the version text of the driver or as the last version number where the API numbers its drivers, so a newer driver that fixed the bug leaves the entry.
class DriverIssues final {
  public:
    enum class Issue : std::uint8_t {
        // The device of the API refuses to start, so the platform draws through the next API of its order.
        AvoidApi,
        // The 32-bit float formats are not marked filterable, although the driver names an extension that says they are.
        NoFloatFiltering,
        // Every pass ends with a flush, which hands its commands to the GPU before the next pass records.
        FlushEachPass,
        // A pass that keeps the depth of a format without stencil also stores the depth and keeps the stencil it has no plane for.
        StoreKeptDepth,
        // The GPU timer reads no disjoint state, since the driver names the extension of disjoint timer queries but refuses its `GL_GPU_DISJOINT_EXT`.
        NoGpuDisjoint,
        // The context compiles shaders and links programs on the thread that asks for them, without the compiler threads of the driver.
        CompileOnCallingThread,
        // The clears of a pass reach only the first layer of an array or a volume texture, so a pass clears an attachment at a later layer by drawing.
        ClearLayersByDrawing,
        // The blits into an array or a volume texture reach only the first layer, so a pass resolves into a later layer by drawing.
        BlitLayersByDrawing,
        // A dispatch runs before the buffer copies in front of it, so a dispatch that writes a buffer flushes the copies that read it first.
        FlushCopiesBeforeCompute,
        // A dispatch keeps the uniforms of the dispatch before it when their buffer changed and stayed bound, so a write to a uniform buffer binds it again.
        BindWrittenUniforms,
        // An invalidate at the start of a pass loses that pass when an earlier pass of the frame drew into the same framebuffer, so a pass clears the attachments whose contents it does not need.
        ClearUnneededContents,
        // The blocks that a buffer holds do not reach every level of a layer, so no compressed format takes blocks from a buffer.
        NoBlockCopies,
        // The driver hands over the code of its programs and refuses it afterwards, so the device keeps no programs between the runs of an app.
        RefusesKeptPrograms,
        // The clears of a multisampled color attachment reach only one of its samples, so a pass clears a multisampled attachment by drawing.
        ClearSamplesByDrawing,
        // Textures filter without anisotropy, since the anisotropic filtering of the driver ignores the slopes that a shader gives a lookup.
        NoAnisotropy,
        // The swapchain waits for its next image without a timeout, since its platform takes no other wait and warns at every bounded one.
        UnboundedAcquire,
        // Textures of 32-bit float depth are made with a stencil plane, since the lookups of the driver read the depth that its draws write into a texture of 32-bit float depth alone in other places.
        MakeFloatDepthWithStencil,
        // A pass draws no depth into a layer after the first of a depth stencil image, since the draws of the driver into such a layer land in another one.
        NoDepthLayers,
        // A draw whose pipeline writes no color loses the depth that its fragment stage writes, since the driver skips that stage.
        NoColorlessFragmentDepth,
        // A draw that samples a depth texture through a sampler that does not compare, beside the lookups of a sampler that compares, breaks the comparisons, so 3D views draw without shadows.
        NoDepthReadsBesideComparisons,
        // A compute program as large as the one that traces the paths of 3D takes the memory of the machine before it compiles, so 3D views trace no paths.
        NoLargeComputePrograms,
        // Objects take no names for GPU debuggers, since the naming of the driver reads the handles of some objects as objects of its own runtime and crashes.
        NoObjectNames,
        // The framebuffer that the context reads from does not stay bound, so every blit and readback binds it again.
        LosesReadFramebuffer,
        // An invalidate of a layer of an array or a volume texture loses every layer of its mip level, so a pass clears such a layer whose contents it does not need and keeps one that it would discard.
        InvalidatesEveryLayer,
        // A pass of several views that starts after the first layer of an array loses the draws of its first view or of both, so such a pass attaches an array view that starts at its layer.
        LosesFirstViewOfLaterLayers,
        // The context reports an error once a fence passes a copy of indices into a buffer that the page reads, so a readback of indices copies them into a buffer whose use names a copy.
        RefusesIndexReads,
        // The context reports an error for a program that is deleted while its driver still links it, so such a program is deleted once the driver is done.
        AsksDeletedPrograms,
    };

    // A driver as its graphics API describes it: the name of its GPU, its version text and its version number, which is 0 where the API gives none.
    struct Driver {
        Api api = Api::None;
        std::string_view renderer;
        std::string_view version{};
        std::uint64_t versionNumber = 0;
    };

    // The reason of the entry of the issue that matches the driver, or nothing when its driver has no such issue.
    [[nodiscard]] static std::optional<std::string_view> find(const Driver& driver, Issue issue) noexcept;

    // The version number of a driver of Mesa from the version text of its OpenGL or OpenGL ES, such as `4.5 (Core Profile) Mesa 26.0.8`, made as Mesa numbers its Vulkan drivers, or 0 for the text of another driver.
    [[nodiscard]] static std::uint64_t readMesaVersion(std::string_view version) noexcept;

  private:
    struct Entry {
        Api api = Api::None;
        Issue issue = Issue::AvoidApi;
        std::string_view renderer{};
        std::string_view version{};
        std::uint64_t lastVersionNumber = 0;
        std::string_view reason;
    };

    [[nodiscard]] static std::span<const Entry> getEntries() noexcept;

    // Mesa numbers its Vulkan drivers with 10 bits for the minor version and 12 bits for the patch, so larger parts saturate there.
    [[nodiscard]] static constexpr std::uint64_t makeMesaVersion(std::uint64_t major, std::uint64_t minor, std::uint64_t patch) noexcept {
        return (major << 22U) | (std::min<std::uint64_t>(minor, 1023) << 12U) | std::min<std::uint64_t>(patch, 4095);
    }

    [[nodiscard]] static bool matches(const Entry& entry, const Driver& driver, Issue issue) noexcept;
};

} // namespace haylen::gpu
