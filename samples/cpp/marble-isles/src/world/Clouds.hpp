#pragma once

#include <vector>

#include "course/CourseData.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "world/Figure.hpp"
#include "world/Stage.hpp"

namespace marble {

// The clouds that drift under a course and around it, in one draw, and a balloon among them.
class Clouds final {
  public:
    Clouds(Stage& owner, const CourseData& data);

    void update(float seconds);

  private:
    static constexpr int kCount = 72;

    struct Cloud {
        haylen::math::Vec3 position;
        float scale = 1.0F;
        float yaw = 0.0F;
        float speed = 0.0F;
    };

    void scatter(haylen::math::Vec3 middle);
    void place();

    Stage& stage;
    std::vector<Cloud> clouds;
    std::vector<haylen::math::Mat4> transforms;
    haylen::graphics3d::MeshInstance3D copies;
    haylen::math::Vec3 berth;
    Figure balloon;
    float time = 0.0F;
};

} // namespace marble
