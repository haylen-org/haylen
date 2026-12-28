#pragma once

#include "course/CourseLook.hpp"
#include "world/Stage.hpp"

namespace marble {

// The painted sky of a course with its sun, which casts the shadows.
class Sky final {
  public:
    static void light(Stage& stage, const CourseLook& look);
};

} // namespace marble
