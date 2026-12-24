#include "runtime/sdl/linux/WaylandDesktop.hpp"

#include <dlfcn.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/linux/Glib.hpp"
#include "runtime/linux/WaylandInputRegion.hpp"

namespace haylen::platform::sdl::linux {

void WaylandDesktop::checkStyle(const WindowStyle& value) {
    if (value.alwaysOnTop) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A Wayland compositor keeps every window at the level it chooses, so the window of the app cannot stay above the other windows in a Wayland session.");
    }

    if (!value.shownInTaskbar) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A Wayland compositor lists every window in its taskbar, so the window of the app cannot leave the taskbar in a Wayland session.");
    }
}

// Whether the window can be transparent lasts for the whole run, so the style changes only its decorations and whether the person resizes it.
void WaylandDesktop::applyStyle(SDL_Window* window, const WindowStyle& value) {
    SDL_SetWindowBordered(window, value.decorated);
    SDL_SetWindowResizable(window, value.resizable);
}

math::Rect2D WaylandDesktop::getFrame() {
    const math::Vec2 points = NativeWindow::getFramebufferSize() / NativeWindow::getScale();
    return {0.0F, 0.0F, points.x, points.y};
}

// The compositor tells no window where it placed it, so the window keeps the origin as its place.
void WaylandDesktop::setFrame(SDL_Window* window, const math::Rect2D& value) {
    if (value.getPosition() != math::Vec2{}) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "A Wayland compositor places every window itself, so the window of the app keeps the place that the compositor gives it in a Wayland session. Ask only for a size, at the place that \"window.frame()\" reports.");
    }

    SDL_SetWindowSize(window, static_cast<int>(std::lround(value.width)), static_cast<int>(std::lround(value.height)));
}

// The surface takes the mouse only inside its input region, which changes only when the regions do, since apps may give them every frame. A region without rectangles lets every click through the whole window, and no region takes the mouse everywhere. The region applies with the next commit of the surface, which comes at once.
void WaylandDesktop::setPassthrough(SDL_Window* window, float scale, platform::Window::Passthrough mode, std::span<const math::Polygon2D::Outline> value) {
    if (mode == passthrough && std::ranges::equal(value, regions)) {
        return;
    }

    wl_proxy* surface = getSurface(window);
    wl_proxy* region = nullptr;
    if (mode != platform::Window::Passthrough::Off) {
        region = library.marshal(findCompositor(window), WL_COMPOSITOR_CREATE_REGION, library.regionInterface, kCompositorVersion, 0, nullptr);
    }

    if (mode == platform::Window::Passthrough::Regions) {
        for (const platform::linux::WaylandInputRegion::Rectangle& rectangle : platform::linux::WaylandInputRegion::fill(value, scale)) {
            library.marshal(region, WL_REGION_ADD, nullptr, kCompositorVersion, 0, rectangle.x, rectangle.y, rectangle.width, rectangle.height);
        }
    }

    library.marshal(surface, WL_SURFACE_SET_INPUT_REGION, nullptr, library.getVersion(surface), 0, region);
    if (region != nullptr) {
        library.marshal(region, WL_REGION_DESTROY, nullptr, kCompositorVersion, WL_MARSHAL_FLAG_DESTROY);
    }

    library.marshal(surface, WL_SURFACE_COMMIT, nullptr, library.getVersion(surface), 0);
    passthrough = mode;
    regions.assign(value.begin(), value.end());
}

// The compositor moves the window only with a press of a button that stays down, so the drag takes the seat and the serial of the left button that SDL publishes while it is down, and a window that shows nothing has no toplevel to move. When libdecor draws the frame, SDL publishes the toplevel of that frame, whose move is the same request.
void WaylandDesktop::startDrag(SDL_Window* window) {
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    auto* seat = static_cast<wl_proxy*>(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SEAT_POINTER, nullptr));
    auto* toplevel = static_cast<wl_proxy*>(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_POINTER, nullptr));
    if (seat == nullptr || toplevel == nullptr) {
        return;
    }

    if (!load()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The library of Wayland that the window system loaded lacks the functions that move a window, so the window cannot follow the mouse.");
    }

    const auto serial = static_cast<std::uint32_t>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, 0));
    library.marshal(toplevel, kToplevelMove, nullptr, library.getVersion(toplevel), 0, seat, serial);
}

bool WaylandDesktop::activate(SDL_Window* window, const std::string& token) {
    if (!load()) {
        return false;
    }

    bindGlobals(window);
    if (activation == nullptr) {
        return false;
    }

    library.marshal(activation, kActivationActivate, nullptr, kActivationVersion, 0, token.c_str(), getSurface(window));
    return true;
}

void WaylandDesktop::release() noexcept {
    if (activation != nullptr) {
        library.marshal(activation, kActivationDestroy, nullptr, kActivationVersion, WL_MARSHAL_FLAG_DESTROY);
        activation = nullptr;
    }

    if (compositor != nullptr) {
        library.destroy(compositor);
        compositor = nullptr;
    }

    if (queue != nullptr) {
        library.destroyQueue(queue);
        queue = nullptr;
    }

    passthrough = platform::Window::Passthrough::Off;
    regions.clear();
}

wl_proxy* WaylandDesktop::getSurface(SDL_Window* window) {
    auto* surface = static_cast<wl_proxy*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
    if (surface == nullptr) {
        throw std::runtime_error("The window of the app is no Wayland window.");
    }

    if (!load()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The library of Wayland that the window system loaded lacks the functions of the input region of a window, so the window cannot let clicks through.");
    }

    return surface;
}

wl_proxy* WaylandDesktop::findCompositor(SDL_Window* window) {
    bindGlobals(window);
    if (compositor == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The Wayland compositor announced no compositor of surfaces, so the window cannot let clicks through.");
    }

    return compositor;
}

// The registry lives on a queue of its own, so its events reach this lookup alone and never the queue that SDL dispatches, and what it binds stays on that queue.
void WaylandDesktop::bindGlobals(SDL_Window* window) {
    if (queue != nullptr) {
        return;
    }

    auto* display = static_cast<wl_display*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
    if (display == nullptr) {
        throw std::runtime_error("The app has no Wayland display.");
    }

    queue = library.createQueue(display);
    auto* wrapper = static_cast<wl_proxy*>(library.createWrapper(display));
    library.setQueue(wrapper, queue);
    wl_proxy* registry = library.marshal(wrapper, WL_DISPLAY_GET_REGISTRY, library.registryInterface, library.getVersion(wrapper), 0, nullptr);
    library.destroyWrapper(wrapper);

    static constexpr wl_registry_listener kListener{.global = &WaylandDesktop::announceGlobal, .global_remove = &WaylandDesktop::removeGlobal};
    library.addListener(registry, reinterpret_cast<void (**)()>(const_cast<wl_registry_listener*>(&kListener)), this);
    library.roundtripQueue(display, queue);
    library.destroy(registry);
}

// SDL loaded the library of Wayland when it chose the Wayland driver, so the desktop reaches the same library without loading another copy.
bool WaylandDesktop::load() {
    if (library.marshal != nullptr) {
        return true;
    }

    void* handle = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
    if (handle == nullptr) {
        return false;
    }

    Library functions;
    bool complete = true;
    complete = platform::linux::Glib::find(handle, functions.marshal, "wl_proxy_marshal_flags") && complete;
    complete = platform::linux::Glib::find(handle, functions.addListener, "wl_proxy_add_listener") && complete;
    complete = platform::linux::Glib::find(handle, functions.destroy, "wl_proxy_destroy") && complete;
    complete = platform::linux::Glib::find(handle, functions.getVersion, "wl_proxy_get_version") && complete;
    complete = platform::linux::Glib::find(handle, functions.createQueue, "wl_display_create_queue") && complete;
    complete = platform::linux::Glib::find(handle, functions.destroyQueue, "wl_event_queue_destroy") && complete;
    complete = platform::linux::Glib::find(handle, functions.roundtripQueue, "wl_display_roundtrip_queue") && complete;
    complete = platform::linux::Glib::find(handle, functions.createWrapper, "wl_proxy_create_wrapper") && complete;
    complete = platform::linux::Glib::find(handle, functions.destroyWrapper, "wl_proxy_wrapper_destroy") && complete;
    complete = platform::linux::Glib::find(handle, functions.setQueue, "wl_proxy_set_queue") && complete;
    functions.registryInterface = static_cast<const wl_interface*>(dlsym(handle, "wl_registry_interface"));
    functions.compositorInterface = static_cast<const wl_interface*>(dlsym(handle, "wl_compositor_interface"));
    functions.regionInterface = static_cast<const wl_interface*>(dlsym(handle, "wl_region_interface"));

    // The library stays loaded while SDL uses it, so the handle that this lookup took goes back at once.
    dlclose(handle);
    if (!complete || functions.registryInterface == nullptr || functions.compositorInterface == nullptr || functions.regionInterface == nullptr) {
        return false;
    }

    library = functions;
    return true;
}

void WaylandDesktop::announceGlobal(void* data, wl_registry* registry, std::uint32_t name, const char* interface, std::uint32_t) {
    BoundaryGuard::run(__func__, [&] { static_cast<WaylandDesktop*>(data)->bindGlobal(registry, name, interface); });
}

void WaylandDesktop::bindGlobal(wl_registry* registry, std::uint32_t name, std::string_view interface) {
    if (activation == nullptr && interface == kActivationInterface.name) {
        activation = library.marshal(reinterpret_cast<wl_proxy*>(registry), WL_REGISTRY_BIND, &kActivationInterface, kActivationVersion, 0, name, kActivationInterface.name, kActivationVersion, nullptr);
        return;
    }

    if (compositor == nullptr && interface == library.compositorInterface->name) {
        compositor = library.marshal(reinterpret_cast<wl_proxy*>(registry), WL_REGISTRY_BIND, library.compositorInterface, kCompositorVersion, 0, name, library.compositorInterface->name, kCompositorVersion, nullptr);
    }
}

// The registry lives only for the lookup, so no global leaves while it listens.
void WaylandDesktop::removeGlobal(void*, wl_registry*, std::uint32_t) {
    BoundaryGuard::run(__func__, [] {});
}

} // namespace haylen::platform::sdl::linux
