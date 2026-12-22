#pragma once

#include <string_view>

namespace haylen::gpu {

class GlContext;

// The window a device draws into, as the platform hands it over: the native handles of the window that the graphics API makes its swapchain on, the size of its drawable in pixels and how the frames reach the screen.
struct Surface {
    // The time without a sign of the window system after which it counts as holding the frames of a surface, such as a compositor whose outputs sleep, so a device stops waiting for the display and the platform plays frames that present nothing. The only sign of a held frame is time, and no refresh of a display or of a compositor that throttles a window comes that far apart, while a quarter of a second keeps the timers and the network of the app running without a gap that a person notices.
    static constexpr double kHeldPresentSeconds = 0.25;

    // The size in pixels of the drawable that the swapchain passes draw into and of the window that shows it. The window is larger while the app caps its pixel density, and then the system stretches the drawable over the window where it can, such as a `CAMetalLayer`, a swapchain of DXGI or the native window of Android, and the device scales it into the window itself elsewhere. A platform whose window takes the size of the drawable, such as Android, reports the drawable as the window.
    struct Size {
        int width = 0;
        int height = 0;
        int windowWidth = 0;
        int windowHeight = 0;

        // Whether the drawable has pixels to draw into. A window without area, such as a canvas that its page hides, keeps the last surface that had one, since the engine draws nothing until it has an area again.
        [[nodiscard]] bool hasArea() const noexcept {
            return width > 0 && height > 0;
        }

        // Whether the window shows the drawable at another size, which the device then scales.
        [[nodiscard]] bool isScaled() const noexcept {
            return windowWidth != width || windowHeight != height;
        }

        friend bool operator==(const Size&, const Size&) = default;
    };

    enum class Kind : unsigned char {
        // A `CAMetalLayer` in `layer`.
        MetalLayer,
        // An `HWND` in `window` and the `HINSTANCE` of the process in `display`.
        Win32,
        // An `IDCompositionVisual` of DirectComposition in `layer`, which the composition of the `HWND` in `window` shows, with the `IDCompositionDevice2` that made the visual in `display`. The platform owns the composition, so it stacks the frames of the app with visuals of its own, such as the native views of plugins. The device sets the content and the transform of the visual, so the platform places it through the visual it adds it to, and only the devices of Direct3D draw into it.
        DirectComposition,
        // An X11 `Window` in `window` and its `Display` in `display`.
        Xlib,
        // A Wayland `wl_surface` in `window` and its `wl_display` in `display`.
        Wayland,
        // An `ANativeWindow` in `window`.
        Android,
        // The canvas of the page under the selector `canvas`.
        WebCanvas,
        // The context of OpenGL, OpenGL ES or WebGL2 in `gl`, which owns the drawable.
        Gl,
        // The native handles of the window of a port in `window` and `display`, which only the device of the port reads.
        Port,
    };

    Kind kind = Kind::MetalLayer;
    void* layer = nullptr;
    void* window = nullptr;
    void* display = nullptr;
    std::string_view canvas{};
    GlContext* gl = nullptr;
    Size size{};
    int sampleCount = 1;
    bool vsync = true;

    // Whether the window shows what lies behind it through the alpha of its pixels, which the swapchain then composites as premultiplied.
    bool transparent = false;
};

} // namespace haylen::gpu
