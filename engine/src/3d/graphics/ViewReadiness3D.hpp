#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_set>

#include "3d/graphics/CameraChecks3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowMaps3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceTraits3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "3d/graphics/WorldRecords3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// Tells whether the programs of a view drew before, holds the camera and the lights that it shows while those of the next ones compile, and tells what a view waits for.
class ViewReadiness3D final {
  public:
    // A preparation that waits or draws: the world and the camera whose pipelines compile, the target of its views, the number that stands for them as the tile of a capture does, the frames in a row that drew without waiting, the callback and its owner. A preparation for a change of the quality draws a view of the app again, through the sight of its group, and as the two eyes of a pair where it is one.
    struct PreparationJob {
        std::shared_ptr<RenderWorld3D> world{};
        Camera3D camera{};
        math::DVec3 origin{};
        graphics::RenderTarget target{};
        std::uint64_t number = 0;
        int ready = 0;
        Renderer3D::PrepareCallback done{};
        core::Lifetime owner{};
        std::optional<Camera3D> group{};
        math::Mat4 groupProjection{};
        bool paired = false;
        bool forQuality = false;

        // What a view on the screen waits for: the camera or the lights whose programs the job readies, by their key, or the arrivals of a world, by the number that they joined under, with the programs that the view draws through and whether the job holds every program of the world.
        std::uint64_t coming = 0;
        std::uint64_t arrival = 0;

        // The world that the job readies, which its own world stands for where that one holds an instance for each program alone. A job that a view asked for as its frame ended holds no world of its own until the next frame gathers its programs.
        std::weak_ptr<RenderWorld3D> source{};
        std::uint64_t expected = 0;
        std::uint64_t traits = 0;
        SurfaceTraits3D like{};
        bool whole = false;

        // Why a frame could not draw the job, which ends it in the next one.
        std::optional<core::Failure> failure{};
    };

    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const ShadowPlanner3D& planner;
        WorldRecords3D& worldRecords;
        const SurfaceVariants3D& variants;
        SurfacePipelines3D& pipelines;
        const ShadowMaps3D& shadowMaps;
        CameraChecks3D& cameraChecks;
    };

    explicit ViewReadiness3D(const Parts& parts) noexcept : shared(parts.shared), planner(parts.planner), worldRecords(parts.worldRecords), variants(parts.variants), pipelines(parts.pipelines), shadowMaps(parts.shadowMaps), cameraChecks(parts.cameraChecks) {}

    void forgetReady();

    // Whether the arrivals of the job change the passes of their view, so every other program of the world has to be ready for those passes too.
    [[nodiscard]] static bool preparesWhole(const PreparationJob& job) noexcept;

    // Whether a view on the screen goes on with the programs of the camera before, since those of the new one still compile.
    [[nodiscard]] bool holdsCamera(ViewState3D& view, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, bool shows);
    void holdLights(ViewState3D& view, std::size_t taken) const;

    // Whether a preparation of the app readied the programs of a signature for every view on the screen that draws the world of the buffer.
    [[nodiscard]] bool isReady(const WorldBuffer3D& buffer, std::size_t index, std::uint64_t signature) const;

    // Takes the programs of a job, whose last frame drew them all without waiting, as ready.
    void keepReady(const PreparationJob& job, const ViewState3D& view);

    // Brings in the instances whose programs are ready, besides those that changed again meanwhile and wait among the others.
    static void showArrivals(RenderWorld3D& world, std::span<const WorldBuffer3D::Arrival> arrivals, std::span<const WorldBuffer3D::Arrival> waiting);

    // A number that tells the programs that an instance draws through from those of another one.
    [[nodiscard]] std::uint64_t getSignature(const RenderWorld3D::Instances& instances, std::uint32_t place);
    [[nodiscard]] std::uint64_t getSignature(const Mesh3D& mesh, const Material3D& material);

    // A number that tells the programs that a material may draw through on any mesh from those of another one.
    [[nodiscard]] std::uint64_t getMaterialKey(const Material3D& material);

    // The signature of an instance that comes after another one, whose signature it takes where nothing that picks a program differs, so thousands of copies cost one signature and a short comparison each.
    [[nodiscard]] std::uint64_t followSignature(const RenderWorld3D::Instances& instances, std::uint32_t place, std::optional<std::uint32_t> before, std::uint64_t signature);
    [[nodiscard]] static SurfaceTraits3D getSurfaceTraits(const ViewState3D& view) noexcept;
    [[nodiscard]] bool isWaiting(const ViewState3D& view, std::size_t before) const noexcept;
    [[nodiscard]] static bool awaitsLight(const ViewState3D& view) noexcept;

  private:
    [[nodiscard]] bool drawsCamera(const Camera3D& camera);

    RendererState3D& shared;
    const ShadowPlanner3D& planner;
    WorldRecords3D& worldRecords;
    const SurfaceVariants3D& variants;
    SurfacePipelines3D& pipelines;
    const ShadowMaps3D& shadowMaps;
    CameraChecks3D& cameraChecks;

    // The signatures that a preparation readied in any world, each folded into the key of its camera and the traits of its view, so an instance that was prepared in a world of its own shows at once in another one that draws the same way.
    std::unordered_set<std::uint64_t> readyPrograms;
};

} // namespace haylen::graphics3d
