#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/MeshBooleans3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/Boolean3DClient.hpp"

namespace haylen::lua::procedural3d {

// The functions of `haylen.procedural3d` that join, cut and intersect meshes.
class MeshBooleans3DBinding final {
  public:
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"operation", "transform", "material"};

    // What a boolean reads, which a job keeps for itself.
    struct Work {
        haylen::graphics3d::MeshData3D first{};
        haylen::graphics3d::MeshData3D second{};
        haylen::graphics3d::MeshBooleans3D::Options options{};
        haylen::procedural3d::Boolean3DClient boolean{};
    };

    [[nodiscard]] static haylen::graphics3d::MeshBooleans3D::Options readOptions(lua_State* L, int index, std::span<const std::string_view> extra);
    [[nodiscard]] static haylen::procedural3d::Boolean3DClient findBoolean(lua_State* L);

    // Returns nothing where the meshes leave nothing, as every generator does.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::MeshData3D> run(const haylen::graphics3d::MeshData3D& first, const haylen::graphics3d::MeshData3D& second, const haylen::graphics3d::MeshBooleans3D::Options& options, haylen::procedural3d::Boolean3DClient boolean);

    static int combine(lua_State* L);
    static int combineAsync(lua_State* L);
};

} // namespace haylen::lua::procedural3d
