#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/procedural/MarchingCubes3D.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::procedural3d {

// Walks the cells of a field in slabs of layers that the task pool shares, whose geometry joins in their order, so the surface is the same on every machine.
class MarchingSlabs3D final {
  public:
    // Puts the surface into the geometry in place of what it holds. The slabs keep their memory for the next surface, and `finish` ends each of them on its thread, such as with the colors of its vertices.
    template <typename Field, typename Finish> static void build(const Field& field, const DistanceField3D::Cells& cells, core::JobSystem& jobs, std::vector<Geometry3D>& slabs, Geometry3D& surface, Finish&& finish) {
        const auto layers = static_cast<std::size_t>(cells.end.z - cells.first.z);
        const std::size_t count = (layers + kLayers - 1) / kLayers;
        slabs.resize(std::max(slabs.size(), count));

        // clang-format off
        jobs.parallelFor(0, count, 1, [&](std::size_t first, std::size_t end) {
            for (std::size_t slab = first; slab < end; ++slab) {
                DistanceField3D::Cells part = cells;
                part.first.z = cells.first.z + static_cast<int>(slab) * kLayers;
                part.end.z = std::min(part.first.z + kLayers, cells.end.z);
                clear(slabs[slab]);
                MarchingCubes3D(field, part, 0.0F, slabs[slab]).build();
                finish(slabs[slab]);
            }
        });
        // clang-format on

        clear(surface);
        for (const Geometry3D& slab : std::span(slabs).first(count)) {
            append(slab, surface);
        }
    }

    static void clear(Geometry3D& geometry) noexcept {
        geometry.positions.clear();
        geometry.normals.clear();
        geometry.colors.clear();
        geometry.indices.clear();
    }

  private:
    // The layers of cells that one job walks.
    static constexpr int kLayers = 8;

    static void append(const Geometry3D& slab, Geometry3D& surface) {
        const auto base = static_cast<std::uint32_t>(surface.positions.size());
        surface.positions.insert(surface.positions.end(), slab.positions.begin(), slab.positions.end());
        surface.normals.insert(surface.normals.end(), slab.normals.begin(), slab.normals.end());
        surface.colors.insert(surface.colors.end(), slab.colors.begin(), slab.colors.end());
        for (const std::uint32_t index : slab.indices) {
            surface.indices.push_back(base + index);
        }
    }
};

} // namespace haylen::procedural3d
