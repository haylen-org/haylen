#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::GuiPanel3D> {
    static constexpr const char* kName = "haylen.GuiPanel3D";
    using Storage = std::shared_ptr<haylen::graphics3d::GuiPanel3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `GuiPanel3D` class of `haylen.graphics3d`, whose properties are the options that `world:addGuiPanel` takes, besides the `surface` that the GUIs of the panel mount on. A panel keeps its render world alive.
class GuiPanel3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a panel to the render world with `world:addGuiPanel([options])`.
    static int addGuiPanel(lua_State* L);

    // Returns the panel of a `guiPanel3d` component with `graphics3d.guiPanel(component)`.
    static int guiPanel(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 20> kFields{"size", "unitsPerMeter", "curveRadius", "resolution", "maxSide", "clearColor", "color", "interactive", "focusOnPress", "decorative", "depthTest", "lit", "toneMapped", "fog", "renderOrder", "layers", "castsShadows", "receivesShadows", "visible", "transform"};
    static constexpr std::array<std::string_view, 1> kOwnerFields{"owner"};

    static int surface(lua_State* L);
    static int layer(lua_State* L);
    static int worldPoint(lua_State* L);
    static int findPoint(lua_State* L);
    static int screenPoint(lua_State* L);
    static int updateLayer(lua_State* L);
    static int removeLayer(lua_State* L);
};

} // namespace haylen::lua::graphics3d
