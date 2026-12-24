#pragma once

#include <cstdint>
#include <vector>

#include "3d/graphics/ProbeFaces3D.hpp"
#include "3d/graphics/RendererState3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "3d/graphics/ViewState3D.hpp"
#include "3d/graphics/ViewStillness3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewCells3D.hpp"

namespace haylen::graphics3d {

// Finds the cells whose picture changed and lands their pictures in the image that holds them.
class CellViews3D final {
  public:
    // The parts that this one reads.
    struct Parts {
        RendererState3D& shared;
        ViewOutput3D& viewOutput;
        const ViewStillness3D& stillness;
        ProbeFaces3D& probeFaces;
    };

    explicit CellViews3D(const Parts& parts) noexcept : shared(parts.shared), viewOutput(parts.viewOutput), stillness(parts.stillness), probeFaces(parts.probeFaces) {}

    // Draws the output of a view of cells into the image that holds them, each changed cell inside its scissor, while the others keep their pictures. A view whose pipelines still compile leaves the cells for a later frame.
    void landCells(ViewState3D& view);

    // Clears an image of cells that holds nothing yet, so it shows as transparent while nothing drew into it.
    void clearCells(ViewCells3D& cells);

    void findChangedCells(const RenderWorld3D& world, ViewCells3D& cells);

  private:
    // What a cell shows of an instance, beside what its surfaces are made of, folded into its digest.
    [[nodiscard]] bool foldInstance(std::uint64_t& digest, const RenderWorld3D::Instances& instances, std::uint32_t place) const;

    RendererState3D& shared;
    ViewOutput3D& viewOutput;
    const ViewStillness3D& stillness;
    ProbeFaces3D& probeFaces;
    std::vector<std::uint64_t> cellDigests;
    std::vector<std::uint8_t> cellMoves;
};

} // namespace haylen::graphics3d
