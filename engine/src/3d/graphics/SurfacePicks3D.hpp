#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/MaskDrawer3D.hpp"
#include "3d/graphics/Registration3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewPlanner3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldRecords3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics3d {

// Draws the surfaces around a point and answers with the one in front.
class SurfacePicks3D final {
  public:
    // A surface that a pick draws: its instance, the place of the copy in its batch and its submesh.
    struct PickedSurface {
        MeshInstance3D instance{};
        std::uint32_t copy = 0;
        std::uint32_t submesh = 0;
    };

    // The steps of a pick: it draws until every pipeline it needs is ready, then waits for the read of its texels, or ends without one, with the failure that says why it could not draw or with none where the camera shows nothing.
    enum class PickStep : std::uint8_t {
        Drawing,
        Reading,
        Ended,
    };

    // A pick that waits, draws or reads: the world, the camera without what plays no part in it, the ray through the point, the place of the pixel of the point in the whole view, whose size in pixels the camera draws it at, the least alpha of a blended surface, the number that stands for its view as the tile of a capture does, the texel of the number of the nearest surface with the one of its distance, the surfaces by their numbers, its step, the callback and its owner.
    struct PickJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        math::Ray3D ray{};
        math::Rect2D pixel{};
        int width = 1;
        int height = 1;
        float minAlpha = 0.0F;
        std::uint64_t number = 0;
        graphics::RenderTarget texels{};
        std::vector<PickedSurface> surfaces{};
        PickStep step = PickStep::Drawing;
        std::optional<core::Failure> failure{};
        Renderer3D::PickCallback done{};
        core::Lifetime owner{};
    };

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        WorldRecords3D& worldRecords;
        MaskDrawer3D& maskDrawer;
        CameraChecks3D& cameraChecks;
        ViewPlanner3D& viewPlanner;
    };

    explicit SurfacePicks3D(const Parts& parts) noexcept : shared(parts.shared), worldRecords(parts.worldRecords), maskDrawer(parts.maskDrawer), cameraChecks(parts.cameraChecks), viewPlanner(parts.viewPlanner) {}

    void forgetPicks();
    void dropEndedPicks();
    void drawPicks(graphics::FrameSource& source);
    void collectPicked(ViewState3D& view);
    void renderPick(ViewState3D& view);
    void pick(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const Renderer3D::PickOptions& options, Renderer3D::PickCallback done, core::Lifetime owner);
    void setPicking(debug::Picking* value) noexcept;
    [[nodiscard]] bool isPicking() const noexcept;
    [[nodiscard]] bool isPickSearching() const noexcept;
    core::Connection addPickSource(std::string name, std::shared_ptr<const Renderer3D::PickSource> source, core::Lifetime owner);

    // Offers the instances of a view on the screen to the picking: the nearest one under the point of a pick and the selected one.
    void offerPicks(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, int order);

    [[nodiscard]] const std::vector<PickJob>& getPicks() const noexcept {
        return picks;
    }

  private:
    using PickSourceEntry = Registration3D<std::shared_ptr<const Renderer3D::PickSource>>;

    // Moves the selected instance of the pick through the source that placed it in this frame, or in its world where none did.
    class PickMover final : public debug::Picking::Mover3D {
      public:
        void move(const debug::Picking::Tag& tag, const math::Mat4& transform) override {
            const std::shared_ptr<RenderWorld3D> target = world.lock();
            const MeshInstance3D instance = Renderer3D::getPickInstance(tag);
            if (!target || !target->contains(instance)) {
                return;
            }

            const std::shared_ptr<PickSourceEntry> mover = source.lock();
            if (!placed) {
                target->setTransform(instance, transform);
            } else if (mover && mover->isConnected()) {
                mover->value->move(*target, instance, transform);
            }
        }

        std::weak_ptr<RenderWorld3D> world;
        std::weak_ptr<PickSourceEntry> source;
        bool placed = false;
    };

    void drawPick(PickJob& job, graphics::FrameSource& source);
    static void followPick(PickJob& job);

    // Adds the draws of one surface of an instance, one for each copy of a batch that the point may lie on, or those of a cap, which draw together for each copy. The first draw names the instance and its copies.
    void addPicked(ViewState3D& view, PickJob& job, std::span<const DrawItem3D> draws, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum);
    void collectPickedCaps(ViewState3D& view, PickJob& job, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum);
    void preparePickImages();
    void drawPickPass(const ViewState3D& view, const PickJob& job, const MaskDrawer3D::MaskView& mask, std::span<const DrawItem3D> draws, std::size_t first, bool clears);
    void answerPick(std::uint64_t number, const core::Result<graphics::Device::TargetLight>& texels);
    [[nodiscard]] static std::uint32_t readPickTexel(const graphics::Device::TargetLight& texels, std::size_t texel) noexcept;
    [[nodiscard]] static Camera3D makePickCamera(const Camera3D& camera, std::uint32_t layers);
    void offerPick(const std::shared_ptr<RenderWorld3D>& world, MeshInstance3D instance, const graphics::GizmoView& view, const debug::Picking::Depth& rank, std::optional<float> distance);

    // The source of picks that places the instance, whose placement it writes, or null.
    [[nodiscard]] std::shared_ptr<PickSourceEntry> findPickSource(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement);

    RendererState3D& shared;
    WorldRecords3D& worldRecords;
    MaskDrawer3D& maskDrawer;
    CameraChecks3D& cameraChecks;
    ViewPlanner3D& viewPlanner;
    std::vector<std::uint32_t> copiesOfRecords;
    PickSourceEntry::Registry pickSources;
    std::vector<std::shared_ptr<PickSourceEntry>> pickSnapshot;
    PickMover pickMover;
    debug::Picking* picking = nullptr;

    // The picks that wait for their frame or their read, with the depth that their passes draw through, an empty depth of a view for the shaders that declare one and the target of a texel that their entries join.
    std::vector<PickJob> picks;
    graphics::GpuObject<gpu::Device::Image> pickDepth;
    graphics::GpuObject<gpu::Device::Image> pickScene;
    bool pickSceneCleared = false;
    graphics::RenderTarget pickTarget;
    core::LifetimeSource pickReads;
};

} // namespace haylen::graphics3d
