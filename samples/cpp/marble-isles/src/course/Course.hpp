#pragma once

#include <memory>
#include <string>
#include <vector>

#include "course/CourseData.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/graphics/Texture.hpp"

namespace marble {

// A course ready to build, the asset that `Courses` loads: its data, the model and the picture of its islands and the shapes that the marble touches.
struct Course {
    // The shape of a surface, named by what it is: the ground, the ice or the crowns of the trees, which stop the camera alone.
    struct Surface {
        std::string name;
        std::shared_ptr<const haylen::physics3d::CollisionShape3D> shape;
    };

    CourseData data;
    std::vector<Surface> surfaces;
    haylen::graphics3d::Model3D islands;
    haylen::graphics::Texture path;
};

} // namespace marble
