#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <SDL3/SDL_video.h>
#include <wayland-client-core.h>

#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"

struct wl_registry;

namespace haylen::platform::sdl::linux {

// The desktop window of a Wayland session, whose compositor places, raises and lists every window itself, so no protocol of Wayland lets an app place its window, keep it above the others or leave the taskbar. The window takes its decorations and whether the person resizes it through SDL, its size in the points of the desktop and the clicks outside its regions through the input region of its surface, the compositor moves it with the press of the mouse that SDL publishes, and its frame sits at the origin. The input region, the move and the activation go through the library of Wayland that SDL loaded, and what they bind lives on a queue of its own.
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

    // Asks the compositor to activate the window with the token that the desktop gave the process that a link started, and returns whether the compositor takes tokens.
    [[nodiscard]] bool activate(SDL_Window* window, const std::string& token);

    // Destroys what the desktop bound and its queue and forgets the input region, so the next window starts without one.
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

    // The interface `xdg_activation_v1` of the protocol of the same name, which the library of Wayland does not carry, with the requests in the order of the protocol. The library reads the types of a request only for the objects that it creates, and the desktop never sends the request for a token, so none has a type.
    static constexpr std::uint32_t kActivationVersion = 1;
    static constexpr std::uint32_t kActivationDestroy = 0;
    static constexpr std::uint32_t kActivationActivate = 2;
    static constexpr std::array<const wl_interface*, 2> kUntyped{};
    static constexpr std::array<wl_message, 3> kActivationRequests{{
        {.name = "destroy", .signature = "", .types = const_cast<const wl_interface**>(kUntyped.data())},
        {.name = "get_activation_token", .signature = "n", .types = const_cast<const wl_interface**>(kUntyped.data())},
        {.name = "activate", .signature = "so", .types = const_cast<const wl_interface**>(kUntyped.data())},
    }};
    static constexpr wl_interface kActivationInterface{.name = "xdg_activation_v1", .version = kActivationVersion, .method_count = kActivationRequests.size(), .methods = kActivationRequests.data(), .event_count = 0, .events = nullptr};

    static constexpr std::uint32_t kCompositorVersion = 1;
    static constexpr std::uint32_t kToplevelMove = 5;

    Library library;
    wl_event_queue* queue = nullptr;
    wl_proxy* compositor = nullptr;
    wl_proxy* activation = nullptr;
    platform::Window::Passthrough passthrough = platform::Window::Passthrough::Off;
    std::vector<math::Polygon2D::Outline> regions;

    [[nodiscard]] wl_proxy* getSurface(SDL_Window* window);
    [[nodiscard]] wl_proxy* findCompositor(SDL_Window* window);

    // Binds the compositor and the activation of the session once, as far as the session announces them.
    void bindGlobals(SDL_Window* window);
    [[nodiscard]] bool load();
    static void announceGlobal(void* data, wl_registry* registry, std::uint32_t name, const char* interface, std::uint32_t version);
    void bindGlobal(wl_registry* registry, std::uint32_t name, std::string_view interface);
    static void removeGlobal(void* data, wl_registry* registry, std::uint32_t name);
};

} // namespace haylen::platform::sdl::linux
