#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::procedural3d {

// Turns the surface of a distance field into triangles with smooth normals, and with colors once an edit painted the field. Regions that lie side by side give surfaces that meet without a crack, with the same vertices and normals along their seam, so a game keeps one mesh for each region and builds again only the ones that an edit touched. A solid that reaches the edge of the field stays open there, unless an edit intersects it with a box inside the field.
class SurfaceExtraction3D final {
  public:
    // Marching cubes put vertices on the lines between the samples and keep every detail that the samples hold. Surface nets put one vertex in each cell that the surface crosses, which gives fewer and more even triangles with softer edges.
    enum class Method : std::uint8_t {
        MarchingCubes,
        SurfaceNets,
    };

    // The region picks the cells whose centers it holds, every cell of the field without one, and the surface lies where the distance is `level` meters, so a level above zero grows the solid.
    struct Options {
        Method method = Method::SurfaceNets;
        std::optional<math::Box3D> region{};
        float level = 0.0F;
    };

    SurfaceExtraction3D() = delete;

    // Returns the triangles, none where the surface crosses no cell. Throws `std::invalid_argument` for a level that is not finite.
    [[nodiscard]] static Geometry3D extract(const DistanceField3D& field, const Options& options);

  private:
    using Cells = DistanceField3D::Cells;

    class MarchingCubes;
    class SurfaceNets;

    // A surface through a sample itself gives several vertices one place, and the triangles between them, which have no area, stay out.
    static void addTriangle(Geometry3D& geometry, const std::array<std::uint32_t, 3>& vertices);
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::SurfaceExtraction3D::Method> : EnumTable<haylen::procedural3d::SurfaceExtraction3D::Method> {
    static constexpr std::array<Entry, 2> kNames{{{"marchingCubes", Value::MarchingCubes}, {"surfaceNets", Value::SurfaceNets}}};
};

} // namespace haylen::core
