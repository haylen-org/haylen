#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

#include <span>
#include <string>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/DesktopClient.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"

namespace haylen::platform::apple {

// The desktop window of macOS. AppKit counts screen coordinates from the bottom of the primary screen, so frames flip against it. A window takes or ignores the mouse as a whole, so passthrough follows the mouse every frame and lets the window ignore it outside the regions, while the app keeps hearing the mouse move.
class Desktop final {
  public:
    static void setStyle(const WindowStyle& value);
    static void setBackground(const math::Color& value);
    [[nodiscard]] static math::Rect2D getFrame();
    static void setFrame(const math::Rect2D& value);
    [[nodiscard]] static std::vector<Display> getDisplays();
    [[nodiscard]] static std::string getWindowDisplayId();
    void setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value);
    void startDrag();
    void watch();
    void update();
    [[nodiscard]] static DesktopClient::NativeWindow getNativeWindow();

  private:
    [[nodiscard]] static NSWindow* getWindow();
    [[nodiscard]] static math::Rect2D toDesktop(NSRect rect);
    [[nodiscard]] static NSRect toScreen(const math::Rect2D& rect);
    [[nodiscard]] static std::string getDisplayId(NSScreen* screen);
    [[nodiscard]] static std::vector<Display::Mode> getModes(CGDirectDisplayID display);
    [[nodiscard]] bool isOverRegion(math::Vec2 pixel) const;
    void followPointer(math::Vec2 pixel, bool inside);
    void finishDrag(math::Vec2 pixel);

    NSEvent* lastMouseDown = nil;
    Window::Passthrough passthrough = Window::Passthrough::Off;
    std::vector<math::Polygon2D::Outline> regions;
    math::Vec2 pointer;
    bool pointerInside = false;
    bool dragging = false;
};

} // namespace haylen::platform::apple
#endif
