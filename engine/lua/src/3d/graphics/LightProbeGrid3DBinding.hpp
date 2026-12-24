#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/LightProbeGridInstance3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::LightProbeGridInstance3D> {
    static constexpr const char* kName = "haylen.LightProbeGridInstance3D";
    using Storage = haylen::graphics3d::LightProbeGridInstance3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `LightProbeGridInstance3D` class of `haylen.graphics3d` and holds the functions of a render world that add and remove its grids of light probes. A grid keeps its world alive, its properties read and write the world, and a world takes only its own grids.
class LightProbeGrid3DBinding final {
  public:
    static void install(lua_State* L);

    static int addLightProbeGrid(lua_State* L);
    static int removeLightProbeGrid(lua_State* L);
    static int getLightProbeGridCount(lua_State* L);

    // Reads the baked light at a point with `world:sampleLightProbes(point, {layers})` and returns `{light, share, complete}`, whose light is a `LightHarmonics3D`.
    static int sampleLightProbes(lua_State* L);

    // Gives a `lightProbeGrid3d` component of a 3D node the grid of a table of options with `graphics3d.setLightProbeGrid(component, options)`, whose position and rotation come from the node, and captures the world again for it with `graphics3d.refreshLightProbeGrid(component)`.
    static int setLightProbeGrid(lua_State* L);
    static int refreshLightProbeGrid(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kSampleFields{"layers"};

    static constexpr std::array<std::string_view, 23> kFields{"position", "rotation", "size", "counts", "levels", "blendDistance", "normalBias", "intensity", "priority", "resolution", "update", "updateInterval", "probesPerFrame", "bounces", "raysPerProbe", "hysteresis", "layers", "captureLayers", "nearPlane", "farPlane", "clearColor", "visible", "probes"};

    [[nodiscard]] static haylen::lighting3d::LightProbeGrid3D readOptions(lua_State* L, int index);

    // The properties of a grid, which read and write one field of its options in its world, the counts of its probes as a vector, and its baked probes, which are `nil` for a grid that captures the world.
    template <auto Field> static int getField(lua_State* L);
    template <auto Field> static int setField(lua_State* L);
    static int getCounts(lua_State* L);
    static int setCounts(lua_State* L);
    static int getProbes(lua_State* L);
    static int setProbes(lua_State* L);

    // Captures the world again with `grid:refresh()`.
    static int refresh(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
