#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/ClipCap3D.hpp"
#include "3d/graphics/DetailLevels3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/ViewStillness3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "3d/graphics/WorldRecords3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// Finds the caps that close the solids that clip planes cut, and writes their quads.
class ClipCapDrawer3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        WorldRecords3D& worldRecords;
        const DetailLevels3D& detailLevels;
        const ViewStillness3D& stillness;
    };

    explicit ClipCapDrawer3D(const Parts& parts) noexcept : shared(parts.shared), worldRecords(parts.worldRecords), detailLevels(parts.detailLevels), stillness(parts.stillness) {}

    void beginCaps();
    void listCaps(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::uint32_t capped, std::span<const DrawItem3D::CopyRange> ranges) const;
    void prepareCaps(ViewState3D& view);
    void writeCapQuads();
    void writeCaps(ViewState3D& view, const WorldBuffer3D& buffer);

  private:
    // The highest bit of `DrawItem3D::clips` of the draws of caps, which no number of `ClipOwners3D` reaches.
    static constexpr std::uint32_t kCapClips = 1U << 31U;

    static void listCapDraws(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, std::span<const DrawItem3D::CopyRange> ranges, bool wipes);

    RendererState3D& shared;
    WorldRecords3D& worldRecords;
    const DetailLevels3D& detailLevels;
    const ViewStillness3D& stillness;

    // The quads that the faces of the caps of every view draw, each a submesh of one mesh: those of the frame, those that the mesh holds, and the data that writes them.
    std::vector<ClipCap3D::Quad> capQuads;
    std::vector<ClipCap3D::Quad> writtenCapQuads;
    MeshData3D capData;
};

} // namespace haylen::graphics3d
