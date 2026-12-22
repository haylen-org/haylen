#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/ui/Surface.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::ui::Surface> {
    static constexpr const char* kName = "haylen.Surface";
    using Storage = std::shared_ptr<haylen::ui::Surface>;
};

} // namespace haylen::lua

namespace haylen::lua::ui {

// Installs the `Surface` class of `haylen.ui`, a place besides the screen where GUIs draw, which `ui.newSurface(options)` makes and `ui.mount` takes in its `surface` option.
class SurfaceBinding final {
  public:
    static void install(lua_State* L);
    static int create(lua_State* L);

    // Returns the surface that the `surface` option of a mount names at the index, or null for `nil`, and raises an error for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::ui::Surface> toSurface(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 8> kOptions{"width", "height", "scale", "safeInsets", "clearColor", "decorative", "output", "owner"};
    static constexpr std::array<std::string_view, 4> kShapeOptions{"width", "height", "scale", "safeInsets"};
    static constexpr std::array<std::string_view, 5> kPointerOptions{"id", "device", "button", "scrollX", "scrollY"};

    static void readShape(const lua::Options& fields, haylen::ui::Surface::Options& options);

    static int width(lua_State* L);
    static int height(lua_State* L);
    static int scale(lua_State* L);
    static int safeArea(lua_State* L);
    static int target(lua_State* L);
    static int output(lua_State* L);
    static int closed(lua_State* L);
    static int focused(lua_State* L);
    static int setFocused(lua_State* L);
    static int clearColor(lua_State* L);
    static int setClearColor(lua_State* L);
    static int decorative(lua_State* L);
    static int setDecorative(lua_State* L);
    static int screenCorners(lua_State* L);
    static int setScreenCorners(lua_State* L);
    static int pointer(lua_State* L);
    static int reshape(lua_State* L);
    static int close(lua_State* L);
};

} // namespace haylen::lua::ui
