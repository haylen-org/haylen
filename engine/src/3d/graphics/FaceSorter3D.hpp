#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "3d/graphics/ViewFace3D.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Puts the faces of a view in the order that a painter draws them, from the farthest to the nearest, so a face never covers one before it. It parts the faces by planes again and again and cuts a face that lies across a plane, so faces that pass through each other or overlap in a ring come out right. Faces on one plane keep their order. Throws `std::invalid_argument` once the cuts leave more faces than an SVG image holds.
class FaceSorter3D final {
  public:
    // The camera sits at the origin of the space of the faces and looks along negative z, or sees along negative z from every point of a flat view.
    explicit FaceSorter3D(bool parallel) noexcept : flat(parallel) {}

    [[nodiscard]] std::vector<ViewFace3D> sort(std::vector<ViewFace3D> faces) const;

  private:
    // The faces up to which a part of the space is parted by the planes of its own faces, instead of by a plane across its middle, which keeps the work of a closed mesh small.
    static constexpr std::size_t kFewFaces = 256;
    static constexpr std::size_t kCandidates = 5;

    // A corner this share of the size of the scene away from a plane lies on it.
    static constexpr float kThickness = 4e-6F;

    // Faces that wait for their order, or faces of one plane that have it.
    struct Part {
        std::vector<ViewFace3D> faces{};
        bool sorted = false;
    };

    [[nodiscard]] static float getTolerance(const std::vector<ViewFace3D>& faces) noexcept;

    // The plane across the middle of the longest side of the box of the faces, or none for faces that all start at one point.
    [[nodiscard]] static std::optional<math::Plane3D> findMiddle(const std::vector<ViewFace3D>& faces);

    // The plane of one of a few of the faces that cuts the fewest and parts the rest most evenly.
    [[nodiscard]] static math::Plane3D choosePlane(const std::vector<ViewFace3D>& faces, float tolerance) noexcept;

    // Whether the camera sees the front of the plane.
    [[nodiscard]] bool seesFront(const math::Plane3D& plane) const noexcept;

    bool flat = false;
};

} // namespace haylen::graphics3d
