#include <gtest/gtest.h>

#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client-core.h>
#include <wayland-client-protocol.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
#include "runtime/sdl/linux/WaylandDesktop.hpp"
#include "runtime/sdl/linux/WaylandDisplays.hpp"
#include "support/MissingPackage.hpp"

namespace haylen::platform::sdl::linux {

// The desktop of a Wayland session drives a window on the compositor that "HAYLEN_TEST_WAYLAND_DISPLAY" names, such as the headless compositor of continuous integration, so no test opens a window on the desktop of a person or presses its mouse. The tests press the mouse through a virtual pointer of the compositor, which the protocol of virtual pointers of wlroots offers.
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

    // Binds the memory of surfaces and the virtual pointers that the compositor announces, on a queue of their own, so their events never reach the queue that SDL dispatches.
    void bindGlobals() {
        wl_display* display = getDisplay();
        queue = library.createQueue(display);
        auto* wrapper = static_cast<wl_proxy*>(library.createWrapper(display));
        library.setQueue(wrapper, queue);
        wl_proxy* registry = library.marshal(wrapper, WL_DISPLAY_GET_REGISTRY, library.registryInterface, library.getVersion(wrapper), 0, nullptr);
        library.destroyWrapper(wrapper);

        static constexpr wl_registry_listener kListener{.global = &WaylandDesktopTest::announceGlobal, .global_remove = &WaylandDesktopTest::removeGlobal};
        library.addListener(registry, reinterpret_cast<void (**)()>(const_cast<wl_registry_listener*>(&kListener)), this);
        ASSERT_GE(library.roundtripQueue(display, queue), 0);
        library.destroy(registry);
        ASSERT_NE(memory, nullptr) << "The compositor of the tests offers no memory for surfaces.";
        ASSERT_NE(pointers, nullptr) << "The compositor of the tests offers no virtual pointers.";
        pointer = library.marshal(pointers, kCreatePointer, &kPointerInterface, kPointerVersion, 0, nullptr, nullptr);

        // The virtual pointer gives the seat a pointer, which SDL binds once it reads the news of the seat.
        ASSERT_TRUE(isConnectionSound());
    }

    // A surface shows, and takes the pointer, only once it holds a buffer, which SDL attaches only when the app draws, so the test attaches one of its own as large as the window that the compositor gave it.
    void showSurface() {
        SDL_PumpEvents();
        int width = 0;
        int height = 0;
        ASSERT_TRUE(SDL_GetWindowSizeInPixels(window, &width, &height)) << SDL_GetError();
        const int stride = width * 4;
        const int file = memfd_create("haylen-tests", MFD_CLOEXEC);
        ASSERT_GE(file, 0);
        ASSERT_EQ(ftruncate(file, stride * height), 0);
        pool = library.marshal(memory, WL_SHM_CREATE_POOL, library.poolInterface, kMemoryVersion, 0, nullptr, file, stride * height);
        close(file);
        buffer = library.marshal(pool, WL_SHM_POOL_CREATE_BUFFER, library.bufferInterface, kMemoryVersion, 0, nullptr, 0, width, height, stride, static_cast<std::uint32_t>(WL_SHM_FORMAT_XRGB8888));

        auto* surface = static_cast<wl_proxy*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
        ASSERT_NE(surface, nullptr);
        const std::uint32_t version = library.getVersion(surface);
        library.marshal(surface, WL_SURFACE_ATTACH, nullptr, version, 0, buffer, 0, 0);
        library.marshal(surface, WL_SURFACE_DAMAGE, nullptr, version, 0, 0, 0, width, height);
        library.marshal(surface, WL_SURFACE_COMMIT, nullptr, version, 0);
        ASSERT_TRUE(isConnectionSound());
    }

    // Moves the virtual pointer to the middle of the output, where the compositor centers the window of the test, which floats since the person cannot resize it, until the window has the pointer. The compositor shows a window that it placed only once the window draws at its place or a short wait passes, so the pointer reaches the window within a bound.
    [[nodiscard]] bool pointAtWindow() {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        std::uint32_t nudge = 0;
        while (std::chrono::steady_clock::now() < deadline) {
            library.marshal(pointer, kPointerMotionAbsolute, nullptr, kPointerVersion, 0, ++eventTime, kExtent / 2 + nudge, kExtent / 2, kExtent, kExtent);
            library.marshal(pointer, kPointerFrame, nullptr, kPointerVersion, 0);
            if (library.roundtripQueue(getDisplay(), queue) < 0) {
                return false;
            }

            SDL_PumpEvents();
            if (SDL_GetMouseFocus() == window) {
                return true;
            }

            nudge = 1 - nudge;
            SDL_Delay(10);
        }

        return false;
    }

    // Presses or releases the left button of the virtual pointer.
    void press(bool down) {
        static constexpr std::uint32_t kLeftButton = 0x110;
        library.marshal(pointer, kPointerButton, nullptr, kPointerVersion, 0, ++eventTime, kLeftButton, down ? 1U : 0U);
        library.marshal(pointer, kPointerFrame, nullptr, kPointerVersion, 0);
        ASSERT_GE(library.roundtripQueue(getDisplay(), queue), 0);
    }

    // Lets SDL read the events of the compositor until the window holds a press of the left button or none, within the bound.
    [[nodiscard]] bool waitForPress(bool held, std::chrono::milliseconds bound = std::chrono::seconds(5)) const {
        const auto deadline = std::chrono::steady_clock::now() + bound;
        while (std::chrono::steady_clock::now() < deadline) {
            SDL_PumpEvents();
            if ((SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_PRESS_SEAT_POINTER, nullptr) != nullptr) == held) {
                return true;
            }

            SDL_Delay(5);
        }

        return false;
    }

    void TearDown() override {
        if (!connected) {
            return;
        }

        desktop.release();
        for (const auto& [proxy, destructor] : {std::pair{pointer, kPointerDestroy}, std::pair{buffer, kBufferDestroy}, std::pair{pool, kPoolDestroy}, std::pair{pointers, kPointersDestroy}}) {
            if (proxy != nullptr) {
                library.marshal(proxy, destructor, nullptr, library.getVersion(proxy), WL_MARSHAL_FLAG_DESTROY);
            }
        }

        if (memory != nullptr) {
            library.destroy(memory);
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

    WaylandDesktop desktop;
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
        const wl_interface* memoryInterface = nullptr;
        const wl_interface* poolInterface = nullptr;
        const wl_interface* bufferInterface = nullptr;
    };

    static constexpr std::uint32_t kMemoryVersion = 1;
    static constexpr std::uint32_t kPoolDestroy = 1;
    static constexpr std::uint32_t kBufferDestroy = 0;
    static constexpr std::uint32_t kPointerVersion = 1;
    static constexpr std::uint32_t kCreatePointer = 0;
    static constexpr std::uint32_t kPointersDestroy = 1;
    static constexpr std::uint32_t kPointerMotionAbsolute = 1;
    static constexpr std::uint32_t kPointerButton = 2;
    static constexpr std::uint32_t kPointerFrame = 4;
    static constexpr std::uint32_t kPointerDestroy = 8;
    static constexpr std::uint32_t kExtent = 1000;

    // The requests of the virtual pointers of wlroots, whose protocol no package of the system describes for its clients. A request names the interfaces of its objects only when it creates one, so the others take no types.
    static inline const wl_interface* pointerTypes[4]{};
    static inline const wl_message kPointerRequests[] = {
        {"motion", "uff", pointerTypes}, {"motion_absolute", "uuuuu", pointerTypes}, {"button", "uuu", pointerTypes}, {"axis", "uuf", pointerTypes}, {"frame", "", pointerTypes}, {"axis_source", "u", pointerTypes}, {"axis_stop", "uu", pointerTypes}, {"axis_discrete", "uufi", pointerTypes}, {"destroy", "", pointerTypes},
    };
    static inline const wl_interface kPointerInterface{"zwlr_virtual_pointer_v1", kPointerVersion, 9, kPointerRequests, 0, nullptr};
    static inline const wl_interface* pointersTypes[2]{};
    static inline const wl_message kPointersRequests[] = {{"create_virtual_pointer", "?on", pointersTypes}, {"destroy", "", pointerTypes}};
    static inline const wl_interface kPointersInterface{"zwlr_virtual_pointer_manager_v1", kPointerVersion, 2, kPointersRequests, 0, nullptr};

    template <typename Function> [[nodiscard]] static bool find(void* handle, Function& function, const char* name) {
        function = reinterpret_cast<Function>(dlsym(handle, name));
        return function != nullptr;
    }

    template <typename Value> [[nodiscard]] static bool find(void* handle, const Value*& value, const char* name) {
        value = static_cast<const Value*>(dlsym(handle, name));
        return value != nullptr;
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
        complete = find(handle, library.registryInterface, "wl_registry_interface") && complete;
        complete = find(handle, library.seatInterface, "wl_seat_interface") && complete;
        complete = find(handle, library.memoryInterface, "wl_shm_interface") && complete;
        complete = find(handle, library.poolInterface, "wl_shm_pool_interface") && complete;
        complete = find(handle, library.bufferInterface, "wl_buffer_interface") && complete;
        dlclose(handle);
        pointersTypes[0] = library.seatInterface;
        pointersTypes[1] = &kPointerInterface;
        return complete;
    }

    [[nodiscard]] wl_display* getDisplay() const {
        return static_cast<wl_display*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
    }

    static void announceGlobal(void* data, wl_registry* registry, std::uint32_t name, const char* interface, std::uint32_t) {
        // clang-format off
        BoundaryGuard::run(__func__, [&] {
            auto* test = static_cast<WaylandDesktopTest*>(data);
            auto* proxy = reinterpret_cast<wl_proxy*>(registry);
            const Library& functions = test->library;
            if (test->memory == nullptr && std::string_view(interface) == functions.memoryInterface->name) {
                test->memory = functions.marshal(proxy, WL_REGISTRY_BIND, functions.memoryInterface, kMemoryVersion, 0, name, functions.memoryInterface->name, kMemoryVersion, nullptr);
            }

            if (test->pointers == nullptr && std::string_view(interface) == kPointersInterface.name) {
                test->pointers = functions.marshal(proxy, WL_REGISTRY_BIND, &kPointersInterface, kPointerVersion, 0, name, kPointersInterface.name, kPointerVersion, nullptr);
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
    wl_proxy* memory = nullptr;
    wl_proxy* pool = nullptr;
    wl_proxy* buffer = nullptr;
    wl_proxy* pointers = nullptr;
    wl_proxy* pointer = nullptr;
    std::uint32_t eventTime = 0;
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
        GTEST_SKIP() << test::MissingPackage::report(kSkipReason);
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
        GTEST_SKIP() << test::MissingPackage::report(kSkipReason);
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display));
    const std::vector<math::Polygon2D::Outline> regions{{{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 50.0F}, {0.0F, 50.0F}}, {{150.0F, 60.0F}, {250.0F, 60.0F}, {200.0F, 140.0F}}};

    desktop.setPassthrough(window, 2.0F, platform::Window::Passthrough::Regions, regions);
    EXPECT_TRUE(isConnectionSound());
    desktop.setPassthrough(window, 2.0F, platform::Window::Passthrough::Whole, {});
    EXPECT_TRUE(isConnectionSound());
    desktop.setPassthrough(window, 2.0F, platform::Window::Passthrough::Off, {});
    EXPECT_TRUE(isConnectionSound());
}

// A real press of the left button makes SDL publish its seat and its serial, with which the drag hands the window to the compositor, which then takes the pointer from the window until the button goes up, while a serial of no press moves nothing. Once the button is up the drag asks for no move, since the compositor would take none.
TEST_F(WaylandDesktopTest, MovesTheWindowWithThePressOfTheLeftButton) {
    const char* display = findCompositor();
    if (display == nullptr) {
        GTEST_SKIP() << test::MissingPackage::report(kSkipReason);
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display, 0));
    ASSERT_NO_FATAL_FAILURE(bindGlobals());
    ASSERT_NO_FATAL_FAILURE(showSurface());
    ASSERT_TRUE(pointAtWindow()) << "The pointer never reached the window.";

    ASSERT_NO_FATAL_FAILURE(press(true));
    ASSERT_TRUE(waitForPress(true)) << "The press of the left button never reached the window.";
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    const Sint64 serial = SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, 0);
    ASSERT_NE(serial, 0);

    ASSERT_TRUE(SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, serial + 1000)) << SDL_GetError();
    desktop.startDrag(window);
    EXPECT_FALSE(waitForPress(false, std::chrono::milliseconds(500))) << "The compositor took the pointer for a serial of no press.";
    ASSERT_TRUE(SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, serial)) << SDL_GetError();

    desktop.startDrag(window);
    EXPECT_TRUE(waitForPress(false)) << "The compositor did not take the pointer to move the window.";
    EXPECT_TRUE(isConnectionSound());

    ASSERT_NO_FATAL_FAILURE(press(false));
    ASSERT_TRUE(waitForPress(false));
    desktop.startDrag(window);
    EXPECT_TRUE(isConnectionSound());
}

} // namespace haylen::platform::sdl::linux
