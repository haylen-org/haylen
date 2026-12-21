#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/xr/Layer.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::xr::Layer> {
    static constexpr const char* kName = "haylen.XrLayer";
    using Storage = std::shared_ptr<haylen::xr::Layer>;
};

} // namespace haylen::lua

namespace haylen::lua::xr {

// Installs the `XrLayer` class of `haylen.xr`, a composition layer that `session:addLayer` adds, with the image that the app draws it into and the place and size of its shape as properties.
class LayerBinding final {
  public:
    static constexpr std::array<std::string_view, 15> kShapeOptions{"kind", "layout", "space", "position", "orientation", "width", "height", "radius", "centralAngle", "aspectRatio", "centralHorizontalAngle", "upperVerticalAngle", "lowerVerticalAngle", "pixelWidth", "pixelHeight"};

    static void install(lua_State* L);

    // Reads the options of `session:addLayer` over the default shape of their kind in the space of the session.
    [[nodiscard]] static haylen::xr::Layer::Shape readShape(const lua::Options& fields, haylen::xr::SessionClient::Space space);

  private:
    template <float haylen::xr::Layer::Shape::* Field> static int getSize(lua_State* L);
    template <float haylen::xr::Layer::Shape::* Field> static int setSize(lua_State* L);

    static int kind(lua_State* L);
    static int layout(lua_State* L);
    static int space(lua_State* L);
    static int composed(lua_State* L);
    static int removed(lua_State* L);
    static int target(lua_State* L);
    static int position(lua_State* L);
    static int setPosition(lua_State* L);
    static int orientation(lua_State* L);
    static int setOrientation(lua_State* L);
    static int faceTarget(lua_State* L);
    static int remove(lua_State* L);

    static void pushTarget(lua_State* L, const haylen::graphics::RenderTarget& target);
};

} // namespace haylen::lua::xr
