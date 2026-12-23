#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/MeshTopology3D.hpp"
#include "3d/graphics/ModelPlan3D.hpp"
#include "3d/graphics/ViewFace3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/SvgExport3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Draws a view of a world of 3D into an SVG image. The frame that asks takes what the view shows, and the task pool bends its meshes, turns their triangles into faces of the space of the camera, puts the faces in order and writes them.
class SvgExporter3D final {
  public:
    // Hands the image to the callback on the frame thread in a later frame, which a call whose owner ended never does. Throws as `Graphics3DPlugin::encodeSvg` does.
    static void encode(core::JobSystem& jobs, const MeshComponent3D& meshes, const RenderWorld3D& world, const Camera3D& camera, const SvgExport3D& options, SvgExport3D::Callback done, core::Lifetime owner);

  private:
    // How a material colors a face, in linear light: the color that the shade darkens, the light it gives off, and whether what lies behind it shows through, its back faces draw and light shades it.
    struct Paint {
        math::Color base{};
        math::Color emissive{};
        bool drawn = true;
        bool blended = false;
        bool doubleSided = false;
        bool shaded = true;

        // The clip planes that cut the face, in the space of the camera, with the ends of their sets as `ClipPlanes3D::getSetEnds` gives them.
        std::vector<math::Plane3D> clipPlanes{};
        std::uint32_t clipSetEnds = 0;
    };

    // One mesh of the view with the matrices and tints of its copies.
    struct Item {
        ModelPlan3D::Mesh mesh{};
        std::vector<float> weights{};
        std::vector<math::Mat4> palette{};
        std::vector<Paint> paints{};
        std::vector<math::Mat4> transforms{};
        std::vector<math::Color> tints{};
    };

    // What the view shows. A face shows between the planes of the camera, whose fronts face what it sees.
    struct View {
        SvgExport3D options{};
        math::Mat4 matrix{};
        math::Mat4 projection{};
        std::vector<math::Plane3D> planes{};
        bool parallel = false;
        std::vector<Item> items{};
    };

    // The triangles of a mesh with the corners of each in the mesh and its material slot.
    struct Surface {
        MeshTopology3D topology;
        std::vector<std::uint32_t> slots{};
    };
    using SurfaceKey = std::tuple<const void*, std::uint32_t, std::uint32_t>;

    // Where the light comes from in the space of the camera.
    static constexpr math::Vec3 kLight{-0.352F, 0.553F, 0.755F};

    explicit SvgExporter3D(const View& source) noexcept : view(source) {}

    [[nodiscard]] static View readView(const MeshComponent3D& meshes, const RenderWorld3D& world, const Camera3D& camera, const SvgExport3D& options);
    [[nodiscard]] static std::optional<Item> readItem(const MeshComponent3D& meshes, const RenderWorld3D& world, const Camera3D& camera, std::size_t place);
    [[nodiscard]] static Paint readPaint(const ClipOwners3D& owners, const Material3D& material, const Camera3D& camera, const math::Color& tint);
    [[nodiscard]] static math::Plane3D placePlane(const math::Plane3D& plane, const Camera3D& camera) noexcept;
    [[nodiscard]] static std::vector<math::Mat4> readPalette(std::span<const float> rows);

    [[nodiscard]] std::string draw();
    [[nodiscard]] const Surface& getSurface(const ModelPlan3D::Mesh& mesh);
    void addCopy(const Item& item, std::size_t copy, const Surface& surface, const MeshData3D& data);
    [[nodiscard]] math::Color shade(const Item& item, const Paint& paint, const math::Color& tint, const std::array<std::uint32_t, 3>& triangle, math::Vec3 normal) const;

    // Keeps the part of the face that the camera sees between its planes, and then the parts of it that the sets of clip planes from the one at `first` on keep, unless they lie beside the image.
    void addFace(ViewFace3D face, const Paint& paint);
    void cutFace(ViewFace3D face, const Paint& paint, std::size_t first);
    void keepFace(ViewFace3D face);

    const View& view;
    std::map<SurfaceKey, Surface> surfaces;
    std::vector<ViewFace3D> faces;
};

} // namespace haylen::graphics3d
