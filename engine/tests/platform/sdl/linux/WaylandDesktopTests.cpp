#include <gtest/gtest.h>

#include <dlfcn.h>
#include <wayland-client-core.h>

#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/math/Polygon.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowStyle.hpp"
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
    }

    // Whether the compositor took every request so far, since a protocol error ends the connection.
    [[nodiscard]] bool isConnectionSound() const {
        void* library = dlopen("libwayland-client.so.0", RTLD_NOW | RTLD_NOLOAD);
        if (library == nullptr) {
            return false;
        }

        const auto roundtrip = reinterpret_cast<decltype(&wl_display_roundtrip)>(dlsym(library, "wl_display_roundtrip"));
        const auto getError = reinterpret_cast<decltype(&wl_display_get_error)>(dlsym(library, "wl_display_get_error"));
        dlclose(library);
        auto* display = static_cast<wl_display*>(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
        if (roundtrip == nullptr || getError == nullptr || display == nullptr) {
            return false;
        }

        return roundtrip(display) >= 0 && getError(display) == 0;
    }

    void TearDown() override {
        if (!connected) {
            return;
        }

        WaylandDesktop::release();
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

// Once the left button is up the compositor would take no move, so the drag of a shown window asks for none, while a move without a seat would end the connection. The headless compositor of the tests has no seat and no way to press a button, since the test plugin of weston that adds both is built only for its own tests and ships in no package, so a press that SDL publishes and the move that follows it run only where a person presses.
TEST_F(WaylandDesktopTest, AsksNoMoveOnceTheLeftButtonIsUp) {
    const char* display = findCompositor();
    if (display == nullptr) {
        GTEST_SKIP() << kSkipReason;
    }

    ASSERT_NO_FATAL_FAILURE(openWindow(display, 0));
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    ASSERT_NE(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_XDG_TOPLEVEL_POINTER, nullptr), nullptr);
    ASSERT_TRUE(SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_WAYLAND_PRESS_SERIAL_NUMBER, 1)) << SDL_GetError();

    WaylandDesktop::startDrag(window);
    EXPECT_TRUE(isConnectionSound());
}

} // namespace haylen::platform::sdl
