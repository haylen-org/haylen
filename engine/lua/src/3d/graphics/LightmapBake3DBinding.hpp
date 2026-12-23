#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/LightmapBake3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/lua/Options.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Bakes the lightmap of a mesh that stands in a render world while the app runs, for `haylen.graphics3d`.
class LightmapBake3DBinding final {
  public:
    // Bakes with `bakeLightmapAsync(instance, progress, {width, height, samples, bounces, frameTime, layers, copy, baked, realTime, owner, cancel})`, whose instance is one of a render world or a `mesh3d` component and whose lights are ones of the same world or `light3d` components. It hands `progress` the share that is done and returns a promise of the table `{width, height, light}` that `meshTools.encodeLightmap` takes. The owner and the cancellation stop the bake, and a device that bakes none rejects the promise with the code `unsupported`.
    static int bakeAsync(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 9> kFields{"width", "height", "samples", "bounces", "frameTime", "layers", "copy", "baked", "realTime"};

    // The mesh that a bake lights, in the render world that holds it.
    struct Subject {
        std::shared_ptr<haylen::graphics3d::RenderWorld3D> world;
        haylen::graphics3d::MeshInstance3D instance;
    };

    [[nodiscard]] static Subject readSubject(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics3d::LightmapBake3D readOptions(lua_State* L, const lua::Options& fields, const haylen::graphics3d::RenderWorld3D& world);
    [[nodiscard]] static std::vector<haylen::graphics3d::LightInstance3D> readLights(lua_State* L, const lua::Options& fields, const char* field, const haylen::graphics3d::RenderWorld3D& world);
    [[nodiscard]] static haylen::graphics3d::LightInstance3D readLight(lua_State* L, const char* field, const haylen::graphics3d::RenderWorld3D& world);
    [[nodiscard]] static haylen::graphics3d::Renderer3D::LightmapProgress readProgress(lua_State* L, int index, const std::optional<lua::Options>& fields);
};

} // namespace haylen::lua::graphics3d
