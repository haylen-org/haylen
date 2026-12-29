#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"

struct lua_State;

namespace haylen::graphics {
class Viewport;
}

namespace haylen::lua::platform {

// Installs `haylen.window`, which controls the window or the canvas of the app: its size, fullscreen, title, cursor, on-screen keyboard, orientation, the fold of foldable devices and back button, and on desktops its decorations, level, taskbar presence, focus, frame, dragging and mouse passthrough.
class WindowBinding final {
  public:
    // The units of the regions of `window.setMousePassthrough`: the design units of the app or the pixels of the framebuffer.
    enum class Units { Design, Pixels };

    static void install(lua_State* L);

  private:
    // What a call of the window answers with once the system took or refused it.
    static constexpr std::array<std::string_view, 2> kFullscreenOptions{"display", "mode"};
    static constexpr std::array<std::string_view, 1> kMouseModeOptions{"raw"};
    static constexpr std::array<std::string_view, 2> kMouseRequestOptions{"raw", "owner"};
    static constexpr std::array<std::string_view, 2> kRedrawOptions{"after", "owner"};
    static constexpr std::array<std::string_view, 1> kPassthroughFields{"units"};
    static constexpr std::array<std::string_view, 4> kModeFields{"width", "height", "refreshRate", "pixelDensity"};

    [[nodiscard]] static bool isRect(lua_State* L, int index);
    [[nodiscard]] static haylen::platform::Display::Mode readMode(lua_State* L, int index);
    [[nodiscard]] static haylen::math::Polygon2D::Outline readRegion(lua_State* L, int index);
    [[nodiscard]] static haylen::math::Rect2D toDesign(const haylen::graphics::Viewport& viewport, const haylen::math::Rect2D& pixels);

    // Pushes a rectangle of framebuffer pixels as a table of design units with `x`, `y`, `width` and `height`, as the events of the window carry it.
    static void pushArea(lua_State* L, const haylen::graphics::Viewport& viewport, const haylen::math::Rect2D& pixels);
    static void pushFoldChanged(lua_State* L, const haylen::core::Engine::WindowFoldChanged& event);
    static void pushCutoutsChanged(lua_State* L, const haylen::core::Engine::WindowCutoutsChanged& event);

    // The answer of a request of a script, which only the log hears since the request returns its connection.
    [[nodiscard]] static std::function<void(haylen::platform::SystemAnswer)> logAnswer(std::string_view function);

    static int attached(lua_State* L);
    static int framebufferSize(lua_State* L);
    static int pixelDensity(lua_State* L);
    static int fullscreen(lua_State* L);
    static int setFullscreen(lua_State* L);
    static int resizable(lua_State* L);
    static int setResizable(lua_State* L);
    static int setTitle(lua_State* L);
    static int cursor(lua_State* L);
    static int setCursor(lua_State* L);
    static int addCursor(lua_State* L);
    static int addFullscreen(lua_State* L);
    static int addMouseMode(lua_State* L);
    static int addOrientationLock(lua_State* L);
    static int addStatusBar(lua_State* L);
    static int addNavigationBar(lua_State* L);
    static int addKeepScreenOn(lua_State* L);
    static int addFrameRate(lua_State* L);
    [[nodiscard]] static std::optional<int> readFrameRate(lua_State* L);
    static int mouseMode(lua_State* L);
    static int mouseRaw(lua_State* L);
    static int setMouseMode(lua_State* L);
    static int setKeyboardVisible(lua_State* L);
    static int orientation(lua_State* L);
    static int lockOrientation(lua_State* L);
    static int statusBar(lua_State* L);
    static int setStatusBar(lua_State* L);
    static int statusBarColor(lua_State* L);
    static int setStatusBarColor(lua_State* L);
    static int navigationBarVisible(lua_State* L);
    static int setNavigationBarVisible(lua_State* L);
    static int systemGestures(lua_State* L);
    static int setSystemGestures(lua_State* L);
    static int redraw(lua_State* L);
    static int dynamicRange(lua_State* L);
    static int colorSpace(lua_State* L);
    static int setRedraw(lua_State* L);
    static int requestRedraw(lua_State* L);
    static int fold(lua_State* L);
    static int posture(lua_State* L);
    static int segments(lua_State* L);
    static int foldSimulation(lua_State* L);
    static int setFoldSimulation(lua_State* L);
    static int hasPointerDevice(lua_State* L);
    static int round(lua_State* L);
    static int ambient(lua_State* L);
    static int hasKeyRepeats(lua_State* L);
    static int hasEdgeBack(lua_State* L);
    static int backLeavesApp(lua_State* L);
    static int setBackLeavesApp(lua_State* L);
    static int keepScreenOn(lua_State* L);
    static int setKeepScreenOn(lua_State* L);
    static int frameRate(lua_State* L);
    static int setFrameRate(lua_State* L);
    static int vsync(lua_State* L);
    static int setVsync(lua_State* L);
    static int maxPixelDensity(lua_State* L);
    static int setMaxPixelDensity(lua_State* L);
    static int canBeTransparent(lua_State* L);
    static int transparent(lua_State* L);
    static int setTransparent(lua_State* L);
    static int decorated(lua_State* L);
    static int setDecorated(lua_State* L);
    static int alwaysOnTop(lua_State* L);
    static int setAlwaysOnTop(lua_State* L);
    static int showInTaskbar(lua_State* L);
    static int setShowInTaskbar(lua_State* L);
    static int focusable(lua_State* L);
    static int setFocusable(lua_State* L);
    static int frame(lua_State* L);
    static int setFrame(lua_State* L);
    static int place(lua_State* L);
    static int mousePassthrough(lua_State* L);
    static int setMousePassthrough(lua_State* L);
    static int startDrag(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::platform

namespace haylen::core {

template <> struct EnumNames<haylen::lua::platform::WindowBinding::Units> : EnumTable<haylen::lua::platform::WindowBinding::Units> {
    static constexpr std::array<Entry, 2> kNames{{{"design", Value::Design}, {"pixels", Value::Pixels}}};
};

} // namespace haylen::core
