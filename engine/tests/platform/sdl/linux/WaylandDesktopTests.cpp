#include <gtest/gtest.h>

#include <dlfcn.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/Polygon.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/sdl/linux/WaylandDesktop.hpp"
#include "platform/sdl/linux/WaylandDisplays.hpp"

namespace haylen::platform::sdl {

// The desktop of a Wayland session drives a window on the compositor that "HAYLEN_TEST_WAYLAND_DISPLAY" names, such as the headless compositor of continuous integration, so no test opens a window on the desktop of a person.
class WaylandDesktopTest : public ::testing::Test {
  protected:
    static constexpr const char* kSkipReason = "No Wayland compositor runs on this machine.";

    [[nodiscard]] static const char* findCompositor() {
        const char* display = std::getenv("HAYLEN_TEST_WAYLAND_DISPLAY");
        if (display == nullptr || *display == '\0') {
            return nullptr;
        }

        return display;
    }

    // Connects SDL to the compositor of the tests through its Wayland driver and opens a window there, hidden unless the test shows it.
    void openWindow(const char* display, SDL_WindowFlags flags = SDL_WINDOW_HIDDEN) {
        if (const char* session = std::getenv("WAYLAND_DISPLAY")) {
            sessionDisplay = session;
        }

        ASSERT_EQ(setenv("WAYLAND_DISPLAY", display, 1), 0);
        connected = true;
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland");
        ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
        ASSERT_TRUE(WaylandDisplays::isSession());
        window = SDL_CreateWindow("Haylen", 320, 200, flags);
        ASSERT_NE(window, nullptr) << SDL_GetError();
        ASSERT_TRUE(load());
    }

    // Whether the compositor took every request so far, since a protocol error ends the connection.
    [[nodiscard]] bool isConnectionSound() const {
        wl_display* display = getDisplay();
        return library.roundtrip(display) >= 0 && library.getError(display) == 0;
    }

    // Binds the seat that the compositor announces on a queue of its own, so its events never reach the queue that SDL dispatches.
    [[nodiscard]] wl_proxy* bindSeat() {
        wl_display* display = getDisplay();
        queue = library.createQueue(display);
        auto* wrapper = static_cast<wl_proxy*>(library.createWrapper(display));
        library.setQueue(wrapper, queue);
        wl_proxy* registry = library.marshal(wrapper, WL_DISPLAY_GET_REGISTRY, library.registryInterface, library.getVersion(wrapper), 0, nullptr);
        library.destroyWrapper(wrapper);

        static constexpr wl_registry_listener kListener{.global = &WaylandDesktopTest::announceGlobal, .global_remove = &WaylandDesktopTest::removeGlobal};
        library.addListener(registry, reinterpret_cast<void (**)()>(const_cast<wl_registry_listener*>(&kListener)), this);
        library.roundtripQueue(display, queue);
        library.destroy(registry);
        return seat;
    }

    void TearDown() override {
        if (!connected) {
            return;
        }

        WaylandDesktop::release();
        if (seat != nullptr) {
            library.destroy(seat);
        }

        if (queue != nullptr) {
            library.destroyQueue(queue);
        }

        if (window != nullptr) {
            SDL_DestroyWindow(window);
        }

        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        if (sessionDisplay) {
            setenv("WAYLAND_DISPLAY", sessionDisplay->c_str(), 1);
        } else {
            unsetenv("WAYLAND_DISPLAY");
        }
    }

    SDL_Window* window = nullptr;

  private:
    // The functions of the library of Wayland that SDL loaded, which the test reaches without loading it again.
    struct Library {
        decltype(&wl_proxy_marshal_flags) marshal = nullptr;
        decltype(&wl_proxy_add_listener) addListener = nullptr;
        decltype(&wl_proxy_destroy) destroy = nullptr;
        decltype(&wl_proxy_get_version) getVersion = nullptr;
        decltype(&wl_proxy_create_wrapper) createWrapper = nullptr;
        decltype(&wl_proxy_wrapper_destroy) destroyWrapper = nullptr;
        decltype(&wl_proxy_set_queue) setQueue = nullptr;
        decltype(&wl_display_create_queue) createQueue = nullptr;
        decltype(&wl_event_queue_destroy) destroyQueue = nullptr;
        decltype(&wl_display_roundtrip_queue) roundtripQueue = nullptr;
        decltype(&wl_display_roundtrip) roundtrip = nullptr;
        decltype(&wl_display_get_error) getError = nullptr;
        const wl_interface* registryInterface = nullptr;
        const wl_interface* seatInterface = nullptr;
    };

    static constexpr std::uint32_t kSeatVersion = 1;

    template <typename Function> [[nodiscard]] static bool find(void* handle, Function& function, const char* name) {
        function = reinterpret_cast<Function>(dlsym(handle, name));
        return function != nullptr;
    }

    // The library stays loaded while SDL uses it, so the handle that this lookup took goes back at once.
    [[nodiscard]] bool load() {
        void* handle = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
        if (handle == nullptr) {
            return false;
        }

        bool complete = find(handle, library.marshal, "wl_proxy_marshal_flags");
        complete = find(handle, library.addListener, "wl_proxy_add_listener") && complete;
        complete = find(handle, library.destroy, "wl_proxy_destroy") && complete;
        complete = find(handle, library.getVersion, "wl_proxy_get_version") && complete;
        complete = find(handle, library.createWrapper, "wl_proxy_create_wrapper") && complete;
        complete = find(handle, library.destroyWrapper, "wl_proxy_wrapper_destroy") && complete;
        complete = find(handle, library.setQueue, "wl_proxy_set_queue") && complete;
        complete = find(handle, library.createQueue, "wl_display_create_queue") && complete;
        complete = find(handle, library.destroyQueue, "wl_event_queue_destroy") && complete;
        complete = find(handle, library.roundtripQueue, "wl_display_roundtrip_queue") && complete;
        complete = find(handle, library.roundtrip, "wl_display_roundtrip") && complete;
        complete = find(handle, library.getError, "wl_display_get_error") && complete;
        library.registryInterface = static_cast<const wl_interface*>(dlsym(handle, "wl_registry_interface"));
        library.seatInterface = static_cast<const wl_interface*>(dlsym(handle, "wl_seat_interface"));
        dlclose(handle);
        return complete && library.registryInterface != nullptr && library.seatInterface != nullptr;
    }

    [[nodiscard]] wl_display* getDisplay() const {
        return static_cast<wl_display*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
    }

    static void announceGlobal(void* data, wl_registry* registry, std::uint32_t name, const char* interface, std::uint32_t) {
        // clang-format off
        BoundaryGuard::run(__func__, [&] {
            auto* test = static_cast<WaylandDesktopTest*>(data);
            if (test->seat == nullptr && std::string_view(interface) == test->library.seatInterface->name) {
                test->seat = test->library.marshal(reinterpret_cast<wl_proxy*>(registry), WL_REGISTRY_BIND, test->library.seatInterface, kSeatVersion, 0, name, test->library.seatInterface->name, kSeatVersion, nullptr);
            }
        });
        // clang-format on
    }

    // The registry lives only for the lookup, so no global leaves while it listens.
    static void removeGlobal(void*, wl_registry*, std::uint32_t) {
        BoundaryGuard::run(__func__, [] {});
    }

    Library library;
    wl_event_queue* queue = nullptr;
    wl_proxy* seat = nullptr;
    std::optional<std::string> sessionDisplay;
    bool connected = false;
};

// The compositor keeps the level of every window and its taskbar to itself, so the app hears the reason of each refusal.
TEST_F(WaylandDesktopTest, RefusesTheLevelAndTheTaskbarThatTheCompositorKeeps) {
    EXPECT_NO_THROW(WaylandDesktop::checkStyle({.decorated = false}));

    for (const WindowStyle& style : {WindowStyle{.alwaysOnTop = true}, WindowStyle{.shownInTaskbar = false}}) {
        try {
            WaylandDesktop::checkStyle(style);
            ADD_FAILURE() << "The style was not refused.";
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
            EXPECT_NE(std::string(error.what()).find("in a Wayland session"), std::string::npos) << error.what();
        }
    }
}

// A window keeps the place that the compositor gave it, so only a frame at that place sizes it, and any other place raises the reason.
TEST_F(WaylandDesktopTest, SizesTheWindowAtThePlaceThatTheCompositorGaveIt) {
    const char* display = findCompositor();
    if (display == nullptr) {
        GTEST_SKIP() << kSkipReason;
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display));
    try {
        WaylandDesktop::setFrame(window, {40.0F, 60.0F, 300.0F, 180.0F});
        ADD_FAILURE() << "The place was not refused.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        EXPECT_NE(std::string(error.what()).find("places every window itself"), std::string::npos) << error.what();
    }

    WaylandDesktop::setFrame(window, {0.0F, 0.0F, 300.0F, 180.0F});
    int width = 0;
    int height = 0;
    ASSERT_TRUE(SDL_GetWindowSize(window, &width, &height)) << SDL_GetError();
    EXPECT_EQ(width, 300);
    EXPECT_EQ(height, 180);
}

// The regions where the app keeps the mouse, the whole window and no passthrough each become the input region of the surface, which the compositor takes without a protocol error.
TEST_F(WaylandDesktopTest, LetsClicksThroughTheInputRegionOfTheSurface) {
    const char* display = findCompositor();
    if (display == nullptr) {
        GTEST_SKIP() << kSkipReason;
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display));
    const std::vector<math::Polygon::Outline> regions{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 50.0F}, {0.0F, 50.0F}}, {{150.0F, 60.0F}, {250.0F, 60.0F}, {200.0F, 140.0F}}};

    WaylandDesktop::setPassthrough(window, 2.0F, platform::Window::Passthrough::Regions, regions);
    EXPECT_TRUE(isConnectionSound());
    WaylandDesktop::setPassthrough(window, 2.0F, platform::Window::Passthrough::Whole, {});
    EXPECT_TRUE(isConnectionSound());
    WaylandDesktop::setPassthrough(window, 2.0F, platform::Window::Passthrough::Off, {});
    EXPECT_TRUE(isConnectionSound());
}

// A shown window moves with the seat and the serial of the press of the left button that SDL publishes, and the compositor takes the move without a protocol error. A headless compositor has no person who presses, so the test hands the window a press of the seat that it binds, whose serial the compositor ignores as the serial of no press.
TEST_F(WaylandDesktopTest, MovesTheWindowWithThePressOfTheLeftButton) {
    const char* display = findCompositor();
    if (display == nullptr) {
        GTEST_SKIP() << kSkipReason;
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display, 0));
    wl_proxy* pressSeat = bindSeat();
    ASSERT_NE(pressSeat, nullptr) << "The compositor of the tests announced no seat.";

    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    ASSERT_NE(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_POINTER, nullptr), nullptr);
    ASSERT_TRUE(SDL_SetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SEAT_POINTER, pressSeat)) << SDL_GetError();
    ASSERT_TRUE(SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, 1)) << SDL_GetError();

    WaylandDesktop::startDrag(window);
    EXPECT_TRUE(isConnectionSound());
}

// Once the left button is up the compositor would take no move, so the drag asks for none, and a move without a seat would end the connection.
TEST_F(WaylandDesktopTest, AsksNoMoveOnceTheLeftButtonIsUp) {
    const char* display = findCompositor();
    if (display == nullptr) {
        GTEST_SKIP() << kSkipReason;
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display, 0));
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    ASSERT_TRUE(SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, 1)) << SDL_GetError();

    WaylandDesktop::startDrag(window);
    EXPECT_TRUE(isConnectionSound());
}

} // namespace haylen::platform::sdl
