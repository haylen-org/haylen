#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewImages3D.hpp"
#include "3d/graphics/ViewPlanner3D.hpp"
#include "3d/graphics/ViewReadiness3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "3d/graphics/WorldRecords3D.hpp"
#include "3d/graphics/WornMaterials3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/FrameSource.hpp"

namespace haylen::graphics3d {

// Draws what comes to a world out of sight until its programs compiled.
class ViewPreparations3D final {
  public:
    // The side in pixels of the target of a preparation, whose pipelines are those of a view of any size, and the frames it draws once nothing waits, the second of which runs the steps that read the frame before.
    static constexpr int kPreparedSide = 256;

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        WorldRecords3D& worldRecords;
        ViewImages3D& viewImages;
        CameraChecks3D& cameraChecks;
        ViewReadiness3D& readiness;
        ViewPlanner3D& viewPlanner;
    };

    explicit ViewPreparations3D(const Parts& parts) noexcept : shared(parts.shared), worldRecords(parts.worldRecords), viewImages(parts.viewImages), cameraChecks(parts.cameraChecks), readiness(parts.readiness), viewPlanner(parts.viewPlanner) {}

    void forgetPreparations();
    void dropEndedPreparations();
    void dropQualityJobs();
    void addQualityJob(const ViewState3D& view);
    void prepareWorld(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, Renderer3D::PrepareCallback done, core::Lifetime owner);
    void finishPreparedFrame(const ViewState3D& view);

    // Ends the preparation of a view whose passes failed as they drew, in the next frame, since it would fail in every frame that draws it again.
    void failPreparedFrame(const ViewState3D& view, core::Failure failure);
    void prepareComing();
    void keepMaterials();
    void takeArrivals(WorldBuffer3D& buffer, std::size_t index);

    // Lets the worlds of the frame draw what their instances go on with, and ends it once the frame drew, so everything outside of the frame reads what the app gave them.
    void showKept();
    void endKept();
    void drawPreparations(graphics::FrameSource& source);

    [[nodiscard]] const std::vector<ViewReadiness3D::PreparationJob>& getPreparations() const noexcept {
        return preparations;
    }

  private:
    static constexpr int kPreparedFrames = 2;

    void prepareArrivals(std::size_t buffer, const std::shared_ptr<RenderWorld3D>& programs, std::uint64_t number);
    void finishPreparation(ViewReadiness3D::PreparationJob job, const core::Result<void>& prepared);
    [[nodiscard]] ViewReadiness3D::PreparationJob makePreparation(const ViewState3D& view);
    void gatherAsked();
    static void takePrograms(ViewReadiness3D::PreparationJob& job, std::shared_ptr<RenderWorld3D> programs);
    void restartQualityJobs();

    // A world with one instance for each of the programs that the places draw through, or for every one of the world without places, and the lights that pick programs, so a preparation costs what its programs cost whatever the count of the instances of the world.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> gatherPrograms(RenderWorld3D& world, std::optional<std::span<const std::uint32_t>> places);
    static void copyInstance(RenderWorld3D& into, const RenderWorld3D::Instances& instances, std::uint32_t place);
    [[nodiscard]] bool isShown(std::size_t buffer) const;
    static void awaitArrival(WorldBuffer3D& buffer, RenderWorld3D& world, const WorldBuffer3D::Arrival& arrival);

    // Whether a preparation of the arrivals of the number waits or draws, which every arrival has until it shows unless a refusal took it along.
    [[nodiscard]] bool isPreparing(std::uint64_t arrival) const noexcept;
    void followMaterials(std::span<const Material3D> materials);

    // A group of one plane stands for the clip groups of an instance, since the programs follow whether planes cut it and what closes the cut, never where they lie.
    [[nodiscard]] static ClipGroup3D copyClips(RenderWorld3D& into, const RenderWorld3D::Instances& instances, std::uint32_t place);
    static void copyLights(RenderWorld3D& into, const RenderWorld3D& world);
    void drawPreparation(ViewReadiness3D::PreparationJob& job, graphics::FrameSource& source);

    RendererState3D& shared;
    WorldRecords3D& worldRecords;
    ViewImages3D& viewImages;
    CameraChecks3D& cameraChecks;
    ViewReadiness3D& readiness;
    ViewPlanner3D& viewPlanner;

    // The materials that the instances of the worlds wear, as they were in the last frame.
    WornMaterials3D wornMaterials;

    // The worlds that draw what their instances go on with in this frame.
    std::vector<std::shared_ptr<RenderWorld3D>> showing;

    // The preparations in the order they were asked for.
    std::vector<ViewReadiness3D::PreparationJob> preparations;

    // The number of the last arrivals.
    std::uint64_t arrivalNumber = 0;
};

} // namespace haylen::graphics3d
