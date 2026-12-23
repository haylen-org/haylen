#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ReflectionProbeInstance3D> {
    static constexpr const char* kName = "haylen.ReflectionProbeInstance3D";
    using Storage = haylen::graphics3d::ReflectionProbeInstance3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ReflectionProbeInstance3D` class of `haylen.graphics3d` and holds the functions of a render world that add and remove its reflection probes. A probe keeps its world alive, its properties read and write the world, and a world takes only its own probes.
class ReflectionProbe3DBinding final {
  public:
    static void install(lua_State* L);

    static int addReflectionProbe(lua_State* L);
    static int removeReflectionProbe(lua_State* L);
    static int getReflectionProbeCount(lua_State* L);

    // Gives a `reflectionProbe3d` component of a 3D node the probe of a table of options with `graphics3d.setReflectionProbe(component, options)`, whose position and rotation come from the node, and captures the world again for it with `graphics3d.refreshReflectionProbe(component)`.
    static int setReflectionProbe(lua_State* L);
    static int refreshReflectionProbe(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 20> kFields{"position", "rotation", "size", "captureOffset", "blendDistance", "boxProjection", "intensity", "priority", "resolution", "update", "updateInterval", "facesPerFrame", "layers", "captureLayers", "nearPlane", "farPlane", "clearColor", "visible", "environment", "turnsEnvironment"};

    [[nodiscard]] static haylen::lighting3d::ReflectionProbe3D readOptions(lua_State* L, int index);

    // The properties of a probe, which read and write one field of its options in its world, and its environment, which is `nil` for a probe that captures the world.
    template <auto Field> static int getField(lua_State* L);
    template <auto Field> static int setField(lua_State* L);
    static int getEnvironment(lua_State* L);
    static int setEnvironment(lua_State* L);

    // Captures the world again with `probe:refresh()`.
    static int refresh(lua_State* L);
    static int getValid(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::graphics3d
