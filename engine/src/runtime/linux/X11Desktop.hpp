#pragma once

#include <span>
#include <string>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"

struct _XDisplay;
struct _XRRModeInfo;
struct _XRRScreenResources;

namespace haylen::platform::linux {

// The desktop window of X11. Desktop points are pixels divided by the scale of `Xft.dpi`, which sizes the window of `haylen.json` too. The input shape of the window lets clicks through outside the regions, and a connection of its own hears the moves of the window and the changes of the displays, because the event loop of SDL drops what it does not handle. Window managers apply the hints, and transparency needs a compositing one. Until the window opens, the desktop keeps what the app asks for its opening.
class X11Desktop final {
  public:
    void setStyle(const WindowStyle& value);
    static void setBackground(const math::Color& value);
    [[nodiscard]] static math::Rect2D getFrame();

    // The title of the window of the app, or of another window of it, such as the window of an output, and its top left corner on the screen in pixels, which screen readers read.
    [[nodiscard]] static std::string getTitle();
    [[nodiscard]] static std::string getTitle(unsigned long window);
    [[nodiscard]] static math::Vec2 getOrigin();
    [[nodiscard]] static math::Vec2 getOrigin(unsigned long window);
    void setFrame(const math::Rect2D& value);
    [[nodiscard]] static std::vector<Display> getDisplays();
    [[nodiscard]] static std::string getWindowDisplayId();
    void setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value);
    void startDrag();
    void watch();
    void update();
    void release() noexcept;

  private:
    static constexpr long kMotifDecorations = 2;
    static constexpr long kMoveWindow = 8;
    static constexpr long kFromApplication = 1;

    _XDisplay* watcher = nullptr;
    unsigned long workAreaAtom = 0;
    int randrEvents = 0;
    WindowStyle style{};
    Window::Passthrough passthrough = Window::Passthrough::Off;
    std::vector<math::Polygon2D::Outline> regions;
    bool dragging = false;

    [[nodiscard]] static _XDisplay* getDisplay();
    [[nodiscard]] static unsigned long getWindow();
    [[nodiscard]] static float getDesktopScale(_XDisplay* display);
    [[nodiscard]] static std::vector<long> readValues(_XDisplay* display, unsigned long window, const char* name);
    [[nodiscard]] static math::Rect2D readWorkArea(_XDisplay* display, float scale);
    [[nodiscard]] static std::vector<Display> readDisplays(_XDisplay* display);
    [[nodiscard]] static float getRefreshRate(const _XRRModeInfo& mode);
    static void describeOutput(_XDisplay* display, _XRRScreenResources* resources, unsigned long output, Display& described);
    static void changeState(_XDisplay* display, unsigned long window, const char* state, bool enabled);
    static void writeState(_XDisplay* display, unsigned long window, const char* state, bool enabled);
    void applySizeHints(_XDisplay* display, unsigned long window, int width, int height) const;
    void followDrag(_XDisplay* display);
    void readEvents() const;
};

} // namespace haylen::platform::linux
