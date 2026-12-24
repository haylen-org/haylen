#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/ClipCapDrawer3D.hpp"
#include "3d/graphics/CopyCulling3D.hpp"
#include "3d/graphics/DetailLevels3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/LodLevels3D.hpp"
#include "3d/graphics/LodPrograms3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "3d/graphics/RendererExtensions3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ShadowPlanner3D.hpp"
#include "3d/graphics/SurfacePipelines3D.hpp"
#include "3d/graphics/SurfaceVariants3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/ViewStillness3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// Finds what a view draws: tests the instances, lists their surfaces, sorts them and joins them in runs, and gathers the casters of its shadows.
class ViewCulling3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        const RendererExtensions3D& extensions;
        const SurfaceVariants3D& variants;
        SurfacePipelines3D& pipelines;
        const DetailLevels3D& detailLevels;
        const CopyCulling3D& copyCulling;
        const ViewStillness3D& stillness;
        const ClipCapDrawer3D& capDrawer;
    };

    explicit ViewCulling3D(const Parts& parts) noexcept : shared(parts.shared), extensions(parts.extensions), variants(parts.variants), pipelines(parts.pipelines), detailLevels(parts.detailLevels), copyCulling(parts.copyCulling), stillness(parts.stillness), capDrawer(parts.capDrawer) {}

    void cull(ViewState3D& view) const;
    void answerLevels(ViewState3D& view);
    [[nodiscard]] std::uint64_t foldPrograms(const ViewState3D& view) const;
    [[nodiscard]] std::uint64_t foldTraits(const ViewState3D& view) const;
    void addCaster(std::vector<DrawItem3D>& casters, RecordStream3D& stream, const ShadowPlanner3D::Caster& caster, const math::Frustum3D& frustum, const RenderWorld3D::Instances& instances) const;
    void joinRuns(std::vector<DrawItem3D>& draws, RecordStream3D& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers = 0, bool apart = false) const;

  private:
    // What a list of the draws of an instance takes: every draw of a level, the surfaces of a level that leaves, or the surfaces whose programs a change of level waits for, which draw nothing.
    enum class Listing : std::uint8_t {
        Shown,
        Leaving,
        Asked,
    };

    // How a submesh of an instance joins the draws of a view: its queue, its distance along the camera, whether the lights of the view cast shadows, what it is listed for, and the ranges of its copies that draw.
    struct Listed {
        DrawItem3D::Queue queue = DrawItem3D::Queue::Opaque;
        float distance = 0.0F;
        bool shadowed = false;
        bool clouded = false;
        Listing listing = Listing::Shown;
        std::span<const DrawItem3D::CopyRange> ranges;
    };

    // The instances of a world that one job tests at a time.
    static constexpr std::size_t kClassifiedInstances = 1024;

    void gatherCasters(ViewState3D& view, std::size_t tile, std::span<const ShadowPlanner3D::Caster> planned, std::vector<DrawItem3D>& casters) const;
    void showBlocks(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, int groupStep) const;
    [[nodiscard]] LodLevels3D::Shown showBlockLevel(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t block, bool shadowed, bool holds) const;
    void listBlocks(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed) const;
    [[nodiscard]] LodLevels3D::Shown showLevel(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, bool holds) const;
    void showGroups(ViewState3D& view, const RenderWorld3D::Instances& instances, bool shadowed) const;
    LodPrograms3D::Readiness askGroup(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t slot, std::uint32_t level, bool shadowed) const;
    LodPrograms3D::Readiness askLevel(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed) const;

    // Lists the draws of an instance, and returns whether any of its surfaces draws, which the clip planes may all cut away.
    bool listInstance(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed, Listing listing = Listing::Shown, int step = 0, std::span<const DrawItem3D::CopyRange> ranges = {}) const;

    // Lists the draws of a submesh, and returns what the clip planes do to it.
    ClipPlanes3D::Side listSubmesh(ViewState3D& view, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const;
    void listParts(ViewState3D& view, DrawItem3D draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const;
    void listSurface(ViewState3D& view, DrawItem3D draw, const RenderWorld3D::Instances& instances, const Material3D& material, Listing listing, std::span<const DrawItem3D::CopyRange> ranges) const;
    void listPrepared(ViewState3D& view, const RenderWorld3D::Instances& instances, bool shadowed) const;
    void listDraw(ViewState3D& view, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, const Material3D& material, std::span<const DrawItem3D::CopyRange> ranges) const;
    static void listContour(ViewState3D& view, const DrawItem3D& draw, std::span<const DrawItem3D::CopyRange> ranges);
    void listWireframe(ViewState3D& view, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, const Material3D& material, DrawItem3D::Queue queue, const Listed& listed) const;
    static void takeWhole(std::vector<DrawItem3D::CopyRange>& ranges, const RenderWorld3D::Instances& instances, std::uint32_t place);
    void takeBlocks(RecordStream3D& stream, const RenderWorld3D::Instances& instances, std::uint32_t place, std::vector<DrawItem3D::CopyRange>& ranges) const;
    static void listShortRanges(RecordStream3D& stream, std::uint32_t place, std::vector<DrawItem3D::CopyRange>& ranges, std::size_t first, std::size_t most);
    [[nodiscard]] math::Sphere3D getDrawnBounds(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Mat4& viewProjection) const noexcept;
    void classify(ViewState3D& view, const RenderWorld3D::Instances& instances) const;
    static void sortDraws(std::vector<DrawItem3D>& draws);
    static void joinPools(std::vector<DrawItem3D>& draws, RecordStream3D& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers);
    [[nodiscard]] static bool isPooled(const DrawItem3D& draw, const RenderWorld3D::Instances& instances, bool casters);
    [[nodiscard]] static bool sharesPool(const DrawItem3D& draw, const DrawItem3D& first, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers);
    [[nodiscard]] static std::uint32_t getMaterialId(const DrawItem3D& draw, const RenderWorld3D::Instances& instances);
    [[nodiscard]] static bool sharesDraw(const DrawItem3D& draw, const DrawItem3D& run, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers) noexcept;
    static void addShells(DrawItem3D& draw, std::span<const DrawItem3D> members, RecordStream3D& stream, const RenderWorld3D::Instances& instances);

    RendererState3D& shared;
    const RendererExtensions3D& extensions;
    const SurfaceVariants3D& variants;
    SurfacePipelines3D& pipelines;
    const DetailLevels3D& detailLevels;
    const CopyCulling3D& copyCulling;
    const ViewStillness3D& stillness;
    const ClipCapDrawer3D& capDrawer;
};

} // namespace haylen::graphics3d
