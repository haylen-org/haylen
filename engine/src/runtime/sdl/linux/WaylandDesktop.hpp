#pragma once

#include <cstdint>
#include <span>

#include <SDL3/SDL_video.h>
#include <vector>

#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"

struct wl_display;
struct wl_event_queue;
struct wl_interface;
struct wl_proxy;
struct wl_registry;

namespace haylen::platform::sdl::linux {

// The desktop window of a Wayland session, whose compositor places, raises and lists every window itself, so no protocol of Wayland lets an app place its window, keep it above the others or leave the taskbar. The window takes its decorations and whether the person resizes it through SDL, its size in the points of the desktop and the clicks outside its regions through the input region of its surface, the compositor moves it with the press of the mouse that SDL publishes, and its frame sits at the origin. The input region and the move go through the library of Wayland that SDL loaded, the input region on a queue of its own.
class WaylandDesktop final {
  public:
    // Throws `core::ContractError` with `unsupported` and the reason for a style that the compositor keeps from the window.
    static void checkStyle(const WindowStyle& value);
    static void applyStyle(SDL_Window* window, const WindowStyle& value);

    [[nodiscard]] static math::Rect2D getFrame();

    // Sizes a window that keeps its place. Throws `core::ContractError` with `unsupported` for another place.
    static void setFrame(SDL_Window* window, const math::Rect2D& value);

    // Lets clicks through the window outside the regions in framebuffer pixels, which the scale turns into the points of its surface.
    void setPassthrough(SDL_Window* window, float scale, platform::Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions);

    // Moves the window with the press of the left button while it stays down, and does nothing once it is up.
    void startDrag(SDL_Window* window);

    // Destroys the compositor and the queue that the input region took and forgets the region, so the next window starts without one.
    void release() noexcept;

  private:
    // The functions of the library of Wayland that SDL loaded, which the desktop finds without loading it again.
    struct Library {
        wl_proxy* (*marshal)(wl_proxy*, std::uint32_t, const wl_interface*, std::uint32_t, std::uint32_t, ...) = nullptr;
        int (*addListener)(wl_proxy*, void (**)(), void*) = nullptr;
        void (*destroy)(wl_proxy*) = nullptr;
        std::uint32_t (*getVersion)(wl_proxy*) = nullptr;
        wl_event_queue* (*createQueue)(wl_display*) = nullptr;
        void (*destroyQueue)(wl_event_queue*) = nullptr;
        int (*roundtripQueue)(wl_display*, wl_event_queue*) = nullptr;
        void* (*createWrapper)(void*) = nullptr;
        void (*destroyWrapper)(void*) = nullptr;
        void (*setQueue)(wl_proxy*, wl_event_queue*) = nullptr;
        const wl_interface* registryInterface = nullptr;
        const wl_interface* compositorInterface = nullptr;
        const wl_interface* regionInterface = nullptr;
    };

    static constexpr std::uint32_t kCompositorVersion = 1;
    static constexpr std::uint32_t kToplevelMove = 5;

    Library library;
    wl_event_queue* queue = nullptr;
    wl_proxy* compositor = nullptr;
    platform::Window::Passthrough passthrough = platform::Window::Passthrough::Off;
    std::vector<math::Polygon2D::Outline> regions;

    [[nodiscard]] wl_proxy* getSurface(SDL_Window* window);
    [[nodiscard]] wl_proxy* findCompositor(SDL_Window* window);
    [[nodiscard]] bool load();
    static void announceGlobal(void* data, wl_registry* registry, std::uint32_t name, const char* interface, std::uint32_t version);
    void bindCompositor(wl_registry* registry, std::uint32_t name, const char* interface);
    static void removeGlobal(void* data, wl_registry* registry, std::uint32_t name);
};

} // namespace haylen::platform::sdl::linux
