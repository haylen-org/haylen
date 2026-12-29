#include "runtime/linux/X11Desktop.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string_view>

#include "haylen/core/Log.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/linux/VisualColor.hpp"

// Xlib defines macros such as `None` and `Bool`, so it comes after the engine headers that use those names.
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xresource.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>

namespace haylen::platform::linux {

::Display* X11Desktop::getDisplay() {
    return static_cast<::Display*>(NativeWindow::getDisplay());
}

::Window X11Desktop::getWindow() {
    return static_cast<::Window>(reinterpret_cast<std::uintptr_t>(NativeWindow::getHandle()));
}

// Desktop points follow `Xft.dpi`, the scale that the toolkits of the desktop share, and a desktop without it has the standard 96 DPI.
float X11Desktop::getDesktopScale(::Display* display) {
    constexpr float kStandardDpi = 96.0F;
    XrmInitialize();
    const char* resources = XResourceManagerString(display);
    XrmDatabase database = resources != nullptr ? XrmGetStringDatabase(resources) : nullptr;
    if (database == nullptr) {
        return 1.0F;
    }

    float dpi = kStandardDpi;
    XrmValue value{};
    char* type = nullptr;
    if (XrmGetResource(database, "Xft.dpi", "Xft.Dpi", &type, &value) == True && type != nullptr && std::string_view(type) == "String") {
        dpi = std::strtof(value.addr, nullptr);
    }

    XrmDestroyDatabase(database);
    return dpi > 0.0F ? dpi / kStandardDpi : 1.0F;
}

std::vector<long> X11Desktop::readValues(::Display* display, ::Window window, const char* name) {
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long remaining = 0;
    unsigned char* data = nullptr;
    const int status = XGetWindowProperty(display, window, XInternAtom(display, name, False), 0, 1024, False, AnyPropertyType, &type, &format, &count, &remaining, &data);
    std::vector<long> values;
    if (status == Success && data != nullptr && format == 32) {
        const auto* items = reinterpret_cast<const long*>(data);
        values.assign(items, items + count);
    }

    if (data != nullptr) {
        XFree(data);
    }

    return values;
}

// The window manager publishes one work area for the whole screen on every virtual desktop, and the current desktop picks its own.
math::Rect2D X11Desktop::readWorkArea(::Display* display, float scale) {
    const ::Window root = DefaultRootWindow(display);
    const std::vector<long> current = readValues(display, root, "_NET_CURRENT_DESKTOP");
    const std::vector<long> areas = readValues(display, root, "_NET_WORKAREA");
    const std::size_t desktop = current.empty() ? 0 : static_cast<std::size_t>(current.front());
    if (areas.size() < (desktop + 1) * 4) {
        return {};
    }

    const long* area = areas.data() + desktop * 4;
    return {static_cast<float>(area[0]) / scale, static_cast<float>(area[1]) / scale, static_cast<float>(area[2]) / scale, static_cast<float>(area[3]) / scale};
}

// The rate of a mode is its pixel clock over the pixels of a whole frame, the blanking included, which an interlaced mode draws twice and a double scanned one once in two.
float X11Desktop::getRefreshRate(const XRRModeInfo& mode) {
    if (mode.hTotal == 0 || mode.vTotal == 0) {
        return 0.0F;
    }

    double rate = static_cast<double>(mode.dotClock) / (static_cast<double>(mode.hTotal) * static_cast<double>(mode.vTotal));
    if ((mode.modeFlags & RR_Interlace) != 0) {
        rate *= 2.0;
    }

    if ((mode.modeFlags & RR_DoubleScan) != 0) {
        rate /= 2.0;
    }

    return static_cast<float>(rate);
}

// A monitor of RandR shows one output or more, and the first one names it, with the name of its connector, such as `DP-1`, which stays the same across runs and reconnections, its modes and the rate of the mode it shows.
void X11Desktop::describeOutput(::Display* display, XRRScreenResources* resources, RROutput output, platform::Display& described) {
    XRROutputInfo* info = XRRGetOutputInfo(display, resources, output);
    if (info == nullptr) {
        return;
    }

    described.id.assign(info->name, static_cast<std::size_t>(info->nameLen));
    RRMode current = None;
    if (XRRCrtcInfo* crtc = info->crtc != None ? XRRGetCrtcInfo(display, resources, info->crtc) : nullptr) {
        current = crtc->mode;
        XRRFreeCrtcInfo(crtc);
    }

    for (int index = 0; index < info->nmode; ++index) {
        for (int known = 0; known < resources->nmode; ++known) {
            const XRRModeInfo& mode = resources->modes[known];
            if (mode.id != info->modes[index]) {
                continue;
            }

            const platform::Display::Mode found{.width = static_cast<int>(mode.width), .height = static_cast<int>(mode.height), .refreshRate = getRefreshRate(mode), .pixelDensity = described.pixelDensity};
            if (std::ranges::find(described.modes, found) == described.modes.end()) {
                described.modes.push_back(found);
            }

            if (mode.id == current) {
                described.refreshRate = found.refreshRate;
            }
        }
    }

    XRRFreeOutputInfo(info);
}

std::vector<platform::Display> X11Desktop::readDisplays(::Display* display) {
    const float scale = getDesktopScale(display);
    const math::Rect2D workArea = readWorkArea(display, scale);
    const auto toPoints = [scale](int x, int y, int width, int height) { return math::Rect2D{static_cast<float>(x) / scale, static_cast<float>(y) / scale, static_cast<float>(width) / scale, static_cast<float>(height) / scale}; };
    const auto clip = [&workArea](const math::Rect2D& bounds) { return workArea.intersects(bounds) ? workArea.intersection(bounds) : bounds; };

    std::vector<platform::Display> displays;
    const ::Window root = DefaultRootWindow(display);
    XRRScreenResources* resources = XRRGetScreenResourcesCurrent(display, root);
    int count = 0;
    XRRMonitorInfo* infos = XRRGetMonitors(display, root, True, &count);
    for (int index = 0; index < count; ++index) {
        const XRRMonitorInfo& info = infos[index];
        char* name = XGetAtomName(display, info.name);
        const math::Rect2D bounds = toPoints(info.x, info.y, info.width, info.height);
        platform::Display& added = displays.emplace_back(platform::Display{.id = name != nullptr ? name : "", .name = name != nullptr ? name : "", .bounds = bounds, .workArea = clip(bounds), .pixelDensity = scale, .primary = info.primary != 0});
        XFree(name);

        if (resources != nullptr && info.noutput > 0) {
            describeOutput(display, resources, info.outputs[0], added);
        }
    }

    if (infos != nullptr) {
        XRRFreeMonitors(infos);
    }

    if (resources != nullptr) {
        XRRFreeScreenResources(resources);
    }

    // Servers that report no monitors through RandR, such as some virtual displays, have their whole screen as the only display.
    if (displays.empty()) {
        const int screen = DefaultScreen(display);
        const math::Rect2D bounds = toPoints(0, 0, DisplayWidth(display, screen), DisplayHeight(display, screen));
        displays.push_back({.id = "screen", .name = "screen", .bounds = bounds, .workArea = clip(bounds), .pixelDensity = scale, .primary = true});
    }

    return displays;
}

// The player places the window before SDL connects to the display, so it reads the displays through a connection of its own then.
std::vector<platform::Display> X11Desktop::getDisplays() {
    if (::Display* display = getDisplay()) {
        return readDisplays(display);
    }

    ::Display* display = XOpenDisplay(nullptr);
    if (display == nullptr) {
        throw std::runtime_error("The X11 display could not be opened to read its displays.");
    }

    std::vector<platform::Display> displays = readDisplays(display);
    XCloseDisplay(display);
    return displays;
}

std::string X11Desktop::getWindowDisplayId() {
    const std::vector<platform::Display> displays = getDisplays();
    return platform::Display::findHolding(displays, getFrame()).id;
}

// A window manager changes the state of a window it manages, minimized ones included, when the window asks the root window, and reads the state of any other window from its property as the window shows.
void X11Desktop::changeState(::Display* display, ::Window window, const char* state, bool enabled) {
    const std::vector<long> managed = readValues(display, window, "WM_STATE");
    if (managed.empty() || managed.front() == WithdrawnState) {
        writeState(display, window, state, enabled);
        return;
    }

    XEvent event{};
    event.xclient.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = XInternAtom(display, "_NET_WM_STATE", False);
    event.xclient.format = 32;
    event.xclient.data.l[0] = enabled ? 1 : 0;
    event.xclient.data.l[1] = static_cast<long>(XInternAtom(display, state, False));
    event.xclient.data.l[3] = kFromApplication;
    XSendEvent(display, DefaultRootWindow(display), False, SubstructureRedirectMask | SubstructureNotifyMask, &event);
}

void X11Desktop::writeState(::Display* display, ::Window window, const char* state, bool enabled) {
    const auto atom = static_cast<long>(XInternAtom(display, state, False));
    std::vector<long> states = readValues(display, window, "_NET_WM_STATE");
    std::erase(states, atom);
    if (enabled) {
        states.push_back(atom);
    }

    XChangeProperty(display, window, XInternAtom(display, "_NET_WM_STATE", False), XA_ATOM, 32, PropModeReplace, reinterpret_cast<const unsigned char*>(states.data()), static_cast<int>(states.size()));
}

// Static gravity places frames by their content area, and a window whose smallest and largest sizes match keeps that size.
void X11Desktop::applySizeHints(::Display* display, ::Window window, int width, int height) const {
    XSizeHints hints{};
    hints.flags = PWinGravity;
    hints.win_gravity = StaticGravity;
    if (!style.resizable) {
        hints.flags |= PMinSize | PMaxSize;
        hints.min_width = hints.max_width = width;
        hints.min_height = hints.max_height = height;
    }

    XSetWMNormalHints(display, window, &hints);
}

// The server fills a window with its background as it maps it, before the app presented a frame into it, and with or without a compositor it keeps nothing that the app presented while the window was hidden. A window of a visual of another class than true color keeps its background.
void X11Desktop::setBackground(const math::Color& value) {
    ::Display* display = getDisplay();
    if (display == nullptr) {
        return;
    }

    const ::Window window = getWindow();
    XWindowAttributes attributes{};
    if (XGetWindowAttributes(display, window, &attributes) == 0 || attributes.visual == nullptr || attributes.visual->c_class != TrueColor) {
        return;
    }

    const Visual& visual = *attributes.visual;
    XSetWindowBackground(display, window, VisualColor::toPixel(value, visual.red_mask, visual.green_mask, visual.blue_mask));
    XFlush(display);
}

// Motif hints are how X11 apps ask window managers for a window without decorations.
void X11Desktop::setStyle(const WindowStyle& value) {
    style = value;
    ::Display* display = getDisplay();
    if (display == nullptr) {
        return;
    }

    const ::Window window = getWindow();
    const Atom motif = XInternAtom(display, "_MOTIF_WM_HINTS", False);
    const std::array<long, 5> hints{kMotifDecorations, 0, value.decorated ? 1 : 0, 0, 0};
    XChangeProperty(display, window, motif, motif, 32, PropModeReplace, reinterpret_cast<const unsigned char*>(hints.data()), static_cast<int>(hints.size()));
    changeState(display, window, "_NET_WM_STATE_ABOVE", value.alwaysOnTop);
    changeState(display, window, "_NET_WM_STATE_SKIP_TASKBAR", !value.shownInTaskbar);
    changeState(display, window, "_NET_WM_STATE_SKIP_PAGER", !value.shownInTaskbar);
    const math::Vec2 size = NativeWindow::getFramebufferSize() / NativeWindow::getScale();
    applySizeHints(display, window, static_cast<int>(std::lround(size.x)), static_cast<int>(std::lround(size.y)));
    XFlush(display);
}

// The scale of the window turns its framebuffer into its pixels, which are the units of X11.
math::Rect2D X11Desktop::getFrame() {
    const math::Vec2 pixels = NativeWindow::getFramebufferSize() / NativeWindow::getScale();
    ::Display* display = getDisplay();
    if (display == nullptr) {
        return {0.0F, 0.0F, pixels.x, pixels.y};
    }

    int x = 0;
    int y = 0;
    ::Window child = 0;
    XTranslateCoordinates(display, getWindow(), DefaultRootWindow(display), 0, 0, &x, &y, &child);
    const float scale = getDesktopScale(display);
    return {static_cast<float>(x) / scale, static_cast<float>(y) / scale, pixels.x / scale, pixels.y / scale};
}

std::string X11Desktop::getTitle() {
    return getTitle(getWindow());
}

std::string X11Desktop::getTitle(unsigned long window) {
    ::Display* display = getDisplay();
    char* name = nullptr;
    if (display == nullptr || XFetchName(display, window, &name) == 0 || name == nullptr) {
        return {};
    }

    std::string title(name);
    XFree(name);
    return title;
}

math::Vec2 X11Desktop::getOrigin() {
    return getOrigin(getWindow());
}

math::Vec2 X11Desktop::getOrigin(unsigned long window) {
    ::Display* display = getDisplay();
    if (display == nullptr) {
        return {};
    }

    int x = 0;
    int y = 0;
    ::Window child = 0;
    XTranslateCoordinates(display, window, DefaultRootWindow(display), 0, 0, &x, &y, &child);
    return {static_cast<float>(x), static_cast<float>(y)};
}

void X11Desktop::setFrame(const math::Rect2D& value) {
    ::Display* display = getDisplay();
    if (display == nullptr) {
        return;
    }

    const ::Window window = getWindow();
    const float scale = getDesktopScale(display);
    const auto width = static_cast<int>(std::lround(value.width * scale));
    const auto height = static_cast<int>(std::lround(value.height * scale));
    applySizeHints(display, window, width, height);
    XMoveResizeWindow(display, window, static_cast<int>(std::lround(value.x * scale)), static_cast<int>(std::lround(value.y * scale)), static_cast<unsigned int>(width), static_cast<unsigned int>(height));
    XFlush(display);
}

// The window takes the mouse only inside its input shape, which changes only when the regions do, since apps may give them every frame.
void X11Desktop::setPassthrough(Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value) {
    if (mode == passthrough && std::ranges::equal(value, regions)) {
        return;
    }

    passthrough = mode;
    regions.assign(value.begin(), value.end());

    ::Display* display = getDisplay();
    if (display == nullptr) {
        return;
    }

    const ::Window window = getWindow();
    if (mode == Window::Passthrough::Off) {
        XShapeCombineMask(display, window, ShapeInput, 0, 0, None, ShapeSet);
        XFlush(display);
        return;
    }

    // An empty shape lets every click through the whole window, and the regions in framebuffer pixels shape it in the pixels of the window.
    Region shape = XCreateRegion();
    if (mode == Window::Passthrough::Regions) {
        const float scale = NativeWindow::getScale();
        for (const math::Polygon2D::Outline& region : regions) {
            std::vector<XPoint> points;
            points.reserve(region.size());
            for (const math::Vec2 point : region) {
                points.push_back({.x = static_cast<short>(std::lround(point.x / scale)), .y = static_cast<short>(std::lround(point.y / scale))});
            }

            Region polygon = XPolygonRegion(points.data(), static_cast<int>(points.size()), WindingRule);
            XUnionRegion(shape, polygon, shape);
            XDestroyRegion(polygon);
        }
    }

    XShapeCombineRegion(display, window, ShapeInput, 0, 0, shape, ShapeSet);
    XDestroyRegion(shape);
    XFlush(display);
}

// The window manager moves the window once the grab of the press ends, and keeps the release of the button from the window.
void X11Desktop::startDrag() {
    ::Display* display = getDisplay();
    if (display == nullptr) {
        return;
    }

    const ::Window window = getWindow();
    ::Window root = 0;
    ::Window child = 0;
    int rootX = 0;
    int rootY = 0;
    int x = 0;
    int y = 0;
    unsigned int buttons = 0;
    XQueryPointer(display, window, &root, &child, &rootX, &rootY, &x, &y, &buttons);
    if ((buttons & Button1Mask) == 0) {
        return;
    }

    XUngrabPointer(display, CurrentTime);
    XEvent event{};
    event.xclient.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = XInternAtom(display, "_NET_WM_MOVERESIZE", False);
    event.xclient.format = 32;
    event.xclient.data.l[0] = rootX;
    event.xclient.data.l[1] = rootY;
    event.xclient.data.l[2] = kMoveWindow;
    event.xclient.data.l[3] = Button1;
    event.xclient.data.l[4] = kFromApplication;
    XSendEvent(display, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &event);
    XFlush(display);
    dragging = true;
}

// The event loop of SDL drops events it does not handle, so a connection of its own hears the configure events of the window, the work area and RandR.
// The watch of a window that closed ends before the one of the window that took its place.
void X11Desktop::watch() {
    release();
    if (getDisplay() == nullptr) {
        return;
    }

    watcher = XOpenDisplay(nullptr);
    if (watcher == nullptr) {
        core::Log::error("A second connection to the X11 display could not be opened, so the app will not hear window moves and display changes.");
        return;
    }

    const ::Window root = DefaultRootWindow(watcher);
    XSelectInput(watcher, getWindow(), StructureNotifyMask);
    XSelectInput(watcher, root, PropertyChangeMask);
    workAreaAtom = XInternAtom(watcher, "_NET_WORKAREA", False);
    int errors = 0;
    if (XRRQueryExtension(watcher, &randrEvents, &errors) == True) {
        XRRSelectInput(watcher, root, RRScreenChangeNotifyMask | RRCrtcChangeNotifyMask | RROutputChangeNotifyMask);
    }

    XFlush(watcher);
}

void X11Desktop::update() {
    if (dragging) {
        followDrag(getDisplay());
    }

    if (watcher != nullptr) {
        readEvents();
    }
}

// The window takes the release that the window manager kept as the event that the server would have sent, so SDL lets go of the button, without which it drops the next press, and brings the release to the app like every other one.
void X11Desktop::followDrag(::Display* display) {
    const ::Window window = getWindow();
    ::Window root = 0;
    ::Window child = 0;
    int rootX = 0;
    int rootY = 0;
    int x = 0;
    int y = 0;
    unsigned int buttons = 0;
    XQueryPointer(display, window, &root, &child, &rootX, &rootY, &x, &y, &buttons);
    if ((buttons & Button1Mask) != 0) {
        return;
    }

    dragging = false;
    XEvent event{};
    event.xbutton.type = ButtonRelease;
    event.xbutton.window = window;
    event.xbutton.root = root;
    event.xbutton.time = CurrentTime;
    event.xbutton.x = x;
    event.xbutton.y = y;
    event.xbutton.x_root = rootX;
    event.xbutton.y_root = rootY;
    event.xbutton.state = buttons | Button1Mask;
    event.xbutton.button = Button1;
    event.xbutton.same_screen = True;
    XSendEvent(display, window, False, NoEventMask, &event);
    XFlush(display);
}

void X11Desktop::readEvents() const {
    while (XPending(watcher) > 0) {
        XEvent event{};
        XNextEvent(watcher, &event);
        const bool randr = randrEvents > 0 && (event.type == randrEvents + RRScreenChangeNotify || event.type == randrEvents + RRNotify);
        if (randr) {
            XRRUpdateConfiguration(&event);
        }

        if (event.type == ConfigureNotify) {
            Player::handleEvent({.type = Event::Type::WindowMoved});
        } else if (randr || (event.type == PropertyNotify && event.xproperty.atom == workAreaAtom)) {
            Player::handleEvent({.type = Event::Type::DisplaysChanged});
        }
    }
}

void X11Desktop::release() noexcept {
    if (watcher != nullptr) {
        XCloseDisplay(watcher);
        watcher = nullptr;
    }
}

} // namespace haylen::platform::linux
