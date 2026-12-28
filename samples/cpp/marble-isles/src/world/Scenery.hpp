#pragma once

#include <string_view>

#include "course/CourseData.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "world/Stage.hpp"

namespace marble {

// Everything of a course that stands still: the islands, the bridges, the plants and the houses, with the bodies that the marble rolls on.
class Scenery final {
  public:
    Scenery(Stage& owner, const CourseData& data);

  private:
    // The friction of the ice, on which the marble slides more than it rolls.
    static constexpr float kIceFriction = 0.10F;

    // The meters from the edge of the path that the darkest and the brightest tone of its picture mean, as `tools/course_builder.py` paints it.
    static constexpr float kPathNear = -1.5F;
    static constexpr float kPathFar = 4.0F;

    void showIslands(const CourseData& data);
    void addBodies(const CourseData& data);
    void plant(const CourseData& data);
    [[nodiscard]] haylen::graphics3d::Material3D makeGround(const CourseData& data, const CourseLook::Ground& colors, float roughness) const;
    [[nodiscard]] haylen::graphics3d::Material3D makePlant(float sway) const;
    [[nodiscard]] static bool isTree(std::string_view kind);

    Stage& stage;
};

} // namespace marble
