#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/VoxelGlobalIllumination3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::VoxelGlobalIllumination3D> {
    static constexpr const char* kName = "haylen.VoxelGlobalIllumination3D";
    using Storage = std::shared_ptr<haylen::graphics3d::VoxelGlobalIllumination3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `VoxelGlobalIllumination3D` class of `haylen.graphics3d`, a global illumination of the voxels with options of its own, which are its properties, that `addEffect` offers to cameras under a name.
class VoxelGlobalIllumination3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a global illumination of the voxels with `newVoxelGlobalIllumination([options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kFields{"voxelSize", "centerDistance", "distance", "roughnessFade", "history"};
};

} // namespace haylen::lua::graphics3d
