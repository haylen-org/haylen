#pragma once

#include "3d/graphics/PointerTarget3D.hpp"
#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The space of 3D for `nodes::PointerContacts`: a pointer aims with a ray, and a pinch lies on the plane of its normal that faces the person.
struct PointerSpace3D {
    using Node = nodes3d::Node3D;
    using Point = math::Vec3;
    using Aim = math::Ray3D;
    using Hit = RenderWorld3D::Hit;
    using Plane = math::Vec3;
    using Target = PointerTarget3D;
    using Event = Pointer3D::Event;

    // How a drag moves, along the axis or on the plane of its normal, with the basis of the steps on that plane.
    struct Path {
        Pointer3D::Drag constraint = Pointer3D::Drag::None;
        math::Vec3 axis{};
        math::Vec3 first{};
        math::Vec3 second{};
    };
};

} // namespace haylen::graphics3d
