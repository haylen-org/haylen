#pragma once

#include <cstdint>

#include "haylen/3d/graphics/Camera3D.hpp"

namespace haylen::graphics3d {

// The part of a camera that picks the programs of its view, such as its effects, its antialiasing, its samples and its tone mapping. A view on the screen whose camera asks for other programs keeps the part it had until they compiled, and takes the rest of the camera, such as its place, its exposure and the settings of its effects, at once.
class CameraPrograms3D final {
  public:
    // The same number for two cameras whose views draw through the same programs, where a camera that names no samples takes those of the quality.
    [[nodiscard]] static std::uint64_t getKey(const Camera3D& camera, int samples);

    // Gives the camera the part of the shown one, whose view then draws through the programs that it already has.
    static void keep(Camera3D& camera, const Camera3D& shown);
};

} // namespace haylen::graphics3d
