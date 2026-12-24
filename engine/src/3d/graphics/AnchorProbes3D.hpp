#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Anchor3D;
class Camera3D;
class Degradations3D;
class DeviceSupport3D;
class Shaders3D;

// Measures how much of each anchor that the renderer holds the view of its camera sees. The first view of a camera in a frame measures its anchors when something changed since it last measured them, the camera, the world or the points of the anchors, and no read of its last measure waits: it draws one texel for each anchor from the depth of its G-buffer and reads the texels back, and each anchor takes its share a frame or more later, which its fade covers. A frame that changes nothing measures nothing and allocates nothing.
class AnchorProbes3D final {
  public:
    // What the first view of a camera hands the probes as it plans its frame: the camera of the app, the steady projection of the view times its view matrix, whether the world changed since the frame before, the number of the frame and whether the device samples the depth images of the views.
    struct Plan {
        const Camera3D& camera;
        math::Mat4 viewProjection;
        bool worldChanged = false;
        std::uint64_t frame = 0;
    };

    // What a view that measures hands the probes once its G-buffer drew: the camera of the app, the depth of its G-buffer, the depth where no surface drew, its view matrix and the numbers that turn its points into pixels and its depths into distances.
    struct Measure {
        graphics::FrameComposer& composer;
        const Shaders3D& shaders;
        const Camera3D& camera;
        gpu::Device::Image depth;
        float farDepth = 0.0F;
        math::Mat4 viewMatrix;
        ViewEffect3D::Reconstruction reconstruction;
    };

    AnchorProbes3D(graphics::Device& graphics, const DeviceSupport3D& support, Degradations3D& record);

    // The renderer measures an anchor from its next frame while anything else owns it, and adding it twice changes nothing.
    void add(const std::shared_ptr<Anchor3D>& anchor);
    void remove(const Anchor3D& anchor);
    [[nodiscard]] bool contains(const Anchor3D& anchor) const noexcept;

    // Returns whether the view measures the anchors of its camera after its G-buffer, which it then draws in this frame.
    [[nodiscard]] bool plan(const Plan& request);

    void measure(const Measure& request);

    // Lets go of the anchors that nothing else owns and of what the probes keep for cameras that no anchor names, once the frame ended.
    void prune() noexcept;

    // Measures every anchor again, without the reads that wait on a GPU device that was lost.
    void forgetMeasures();

  private:
    // An anchor and where it stood when its camera last measured it.
    struct Entry {
        std::weak_ptr<Anchor3D> anchor;
        std::optional<math::Vec3> measuredPoint;
        float measuredRadius = 0.0F;
    };

    // What the probes keep for one camera: the frame that its first view planned, the matrix it measured through and the one it plans with, whether the world changed since it measured, whether a read waits, the image of its texels with its rows, and the anchors in the order of the texels of the read that waits.
    struct Slot {
        const Camera3D* camera = nullptr;
        std::uint64_t plannedFrame = 0;
        std::optional<math::Mat4> measuredViewProjection;
        math::Mat4 plannedViewProjection;
        bool worldChanged = false;
        bool reading = false;
        graphics::RenderTarget texels;
        int rows = 0;
        std::vector<std::weak_ptr<Anchor3D>> order;
    };

    static constexpr std::size_t kDepthSlot = 0;
    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    // The texels of a row of the image, whose rows grow with the anchors of the camera.
    static constexpr int kColumns = 64;

    // The share of its distance by which a surface may lie in front of an anchor without covering it, so an anchor on a surface sees past it.
    static constexpr float kDepthTolerance = 0.01F;

    // The block of `anchor3d_visibility`, laid out under the std140 rules, whose rows `anchor3d.glsl` describes.
    struct VisibilityBlock {
        std::array<float, 4> anchor{};
        std::array<float, 4> occlusion{};
        ViewEffect3D::Reconstruction reconstruction;
    };

    [[nodiscard]] Slot* findSlot(const Camera3D& camera) noexcept;
    [[nodiscard]] static bool isMeasured(const Anchor3D& anchor);
    [[nodiscard]] bool isNamed(const Slot& slot) const noexcept;
    void prepareTexels(Slot& slot);
    void deliver(const Camera3D* camera, const std::optional<graphics::Image>& image, const std::string& error);

    graphics::Device& device;
    const DeviceSupport3D& deviceSupport;
    Degradations3D& degradations;
    std::optional<graphics::Shader> shader;
    std::vector<Entry> entries;
    std::vector<Slot> slots;
    // Whether the last read failed, so reads that keep failing report it once.
    bool failed = false;
    core::LifetimeSource reads;
};

} // namespace haylen::graphics3d
