#include "3d/graphics/ViewFace3D.hpp"

#include <cstddef>

namespace haylen::graphics3d {

ViewFace3D::Side ViewFace3D::getSide(const math::Plane3D& cut, float tolerance) const noexcept {
    bool front = false;
    bool back = false;
    for (const Corner& corner : corners) {
        const float distance = cut.getSignedDistance(corner.point);
        front = front || distance > tolerance;
        back = back || distance < -tolerance;
    }

    if (front && back) {
        return Side::Across;
    }

    if (front) {
        return Side::Front;
    }

    return back ? Side::Back : Side::On;
}

void ViewFace3D::split(const math::Plane3D& cut, float tolerance, ViewFace3D& front, ViewFace3D& back) const {
    front = {.corners = {}, .plane = plane, .color = color};
    back = {.corners = {}, .plane = plane, .color = color};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const Corner& corner = corners[index];
        const Corner& next = corners[(index + 1) % corners.size()];
        const float distance = cut.getSignedDistance(corner.point);
        const float nextDistance = cut.getSignedDistance(next.point);
        const bool ahead = distance > tolerance;
        const bool behind = distance < -tolerance;
        const bool nextAhead = nextDistance > tolerance;
        const bool nextBehind = nextDistance < -tolerance;

        // A corner on the plane belongs to both parts, and the part that the next corner leaves goes on along the cut.
        if (!behind) {
            front.corners.push_back({.point = corner.point, .edge = corner.edge && (ahead || !nextBehind)});
        }

        if (!ahead) {
            back.corners.push_back({.point = corner.point, .edge = corner.edge && (behind || !nextAhead)});
        }

        if ((ahead && nextBehind) || (behind && nextAhead)) {
            const math::Vec3 point = math::Vec3::lerp(corner.point, next.point, distance / (distance - nextDistance));
            front.corners.push_back({.point = point, .edge = corner.edge && nextAhead});
            back.corners.push_back({.point = point, .edge = corner.edge && nextBehind});
        }
    }
}

} // namespace haylen::graphics3d
