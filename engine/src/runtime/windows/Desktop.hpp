#pragma once

#include <windows.h>

#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/windows/AdvancedColorChanges.hpp"
#include "gpu/windows/ThreadQueue.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"

namespace haylen::platform::windows {

class Accessibility;

// The desktop window of Windows, which the desktop service holds for the process. Desktop points are pixels divided by the scale of the primary display, which sizes the window of `haylen.json` too. Only a layered window lets clicks through, so passthrough follows the mouse every frame and makes the window transparent to clicks outside the regions, while the app keeps hearing the mouse move. The window procedure of SDL gets a procedure in front of it that reports moves and display changes, answers the screen readers through `Accessibility` and starts drags between frames, while the changes of the system reach the observers through `Messages`. The desktop holds the dispatcher queue of the thread of the window, which the changes of the advanced color of its monitor reach, so the headroom of the displays follows the brightness and the SDR white while the app runs.
class Desktop final {
  public:
    explicit Desktop(std::shared_ptr<Accessibility> value);

    static void setStyle(const WindowStyle& value);
    [[nodiscard]] static std::vector<Display> getDisplays();
    [[nodiscard]] static std::string getWindowDisplayId();
    static void startDrag();
    static void raise();

    // The frame of the content area, which a minimized window keeps, since Windows parks its real one off the screen. A frame that a minimized window gets is the one it returns to.
    [[nodiscard]] math::Rect2D getFrame() const;
    void setFrame(const math::Rect2D& value);
    void setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value);
    void watch();
    void update();

  private:
    static constexpr UINT kStartDragMessage = WM_APP + 1;

    // The property of the window that leads its procedure to the desktop that watches it.
    static constexpr const wchar_t* kProperty = L"haylen.desktop";

    struct DisplayList {
        std::vector<Display> displays{};
        float desktopScale = 1.0F;
    };

    // The id and the name of a monitor.
    struct Identity {
        std::string id;
        std::string name;
    };

    [[nodiscard]] static HWND getWindow();
    [[nodiscard]] static float getScale(HMONITOR monitor);
    [[nodiscard]] static float getDesktopScale();
    [[nodiscard]] static RECT getContent(HWND window);
    [[nodiscard]] static RECT toOuterFrame(HWND window, RECT content);
    static void setRestoredFrame(HWND window, RECT frame);
    [[nodiscard]] static Identity identify(std::wstring_view device);
    [[nodiscard]] static std::vector<Display::Mode> getModes(const wchar_t* device, float scale);
    static BOOL CALLBACK addDisplay(HMONITOR monitor, HDC context, LPRECT area, LPARAM list);
    static LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    [[nodiscard]] bool isOverRegion(math::Vec2 pixel) const;
    void setClickThrough(bool value);
    void followPointer(math::Vec2 pixel, bool inside);
    [[nodiscard]] LRESULT handle(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    std::shared_ptr<Accessibility> accessibility;
    gpu::ThreadQueue queue;
    std::unique_ptr<gpu::AdvancedColorChanges> colorChanges;
    WNDPROC sdlProcedure = nullptr;
    RECT shownContent{};
    bool placing = false;
    Window::Passthrough passthrough = Window::Passthrough::Off;
    std::vector<math::Polygon2D::Outline> regions;
    math::Vec2 pointer{};
    bool pointerInside = false;
    bool clickThrough = false;
};

} // namespace haylen::platform::windows
