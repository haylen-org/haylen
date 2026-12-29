#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {

// The native window or canvas the app runs in. The screen, the orientation, the status bar, fullscreen, the mouse, the cursor and the frame rate are resources of the system that the app and the plugins share: the setters of the window set the values of the app, and the `add` functions add requests of other owners, such as a video player that keeps the screen on or a plugin that holds the landscape orientation while it shows. The window combines them by one rule for each resource and applies the result: the screen stays on while the app or any request keeps it on, the frame rate is the fastest that the app or a request asks for, and the newest request that lasts decides the orientation lock, the status bar, fullscreen, the mouse mode and the cursor, which follow the values of the app again once no request lasts. A request lasts until its owner ends or its connection disconnects, on the frame thread, and the window then applies what the values that remain combine to.
class Window {
  public:
    enum class Cursor : std::uint8_t {
        Default,
        Arrow,
        IBeam,
        Crosshair,
        PointingHand,
        ResizeHorizontal,
        ResizeVertical,
        ResizeDiagonalDown,
        ResizeDiagonalUp,
        ResizeAll,
        NotAllowed,
    };

    // How the mouse behaves over the window: a visible pointer that moves freely, a hidden one that moves freely, a hidden one that stays in place and reports only its movement, as a camera that the mouse turns needs, or a pointer that stays inside the window, visible or hidden for an app that draws its own cursor, as a game that scrolls at the edges does.
    enum class MouseMode : std::uint8_t {
        Normal,
        Hidden,
        Locked,
        Confined,
        ConfinedHidden,
    };

    // What a request of `setMouseMode` asks for besides the mode: whether a locked mouse reports how far the device moves in its own counts, without the acceleration of the system, as a camera that turns by the hand of the player needs.
    struct MouseModeOptions {
        bool raw = false;
    };

    // Where clicks pass through the window to what is behind it: nowhere, everywhere, or everywhere outside the regions that keep the mouse for the app.
    enum class Passthrough : std::uint8_t {
        Off,
        Whole,
        Regions,
    };

    // How the status bar of a phone or tablet shows over the top of the app: hidden, or shown with the light or dark content that the theme of the system picks or that the app asks for.
    enum class StatusBar : std::uint8_t {
        Hidden,
        Auto,
        Light,
        Dark,
    };

    // How the system gestures at the edges of a phone or tablet answer a swipe: at once with the home indicator showing, only on a second swipe so the app keeps the first one, or at once with a home indicator that hides until the person touches the screen.
    enum class SystemGestures : std::uint8_t {
        System,
        Deferred,
        AutoHideIndicator,
    };

    // When the app updates and draws: in every frame, as a game does, or only in the frames that something changed in, such as input, an animation, a tween, a timer that fired or work of the event loop, as an app of forms and lists does, which keeps the picture it drew on the screen and saves the GPU and the battery in between.
    enum class Redraw : std::uint8_t {
        Always,
        OnChange,
    };

    // The range of light that the window shows: the standard range of every display, whose brightest color is the white of the display, or the extended range of a display of high dynamic range, which shows light brighter than that white where the GPU device makes a swapchain of extended range, as `gpu::Device::getDynamicRange` tells.
    enum class DynamicRange : std::uint8_t {
        Standard,
        Extended,
    };

    // The colors that the window shows: the colors of sRGB, which every display shows, or the wider red and green of Display P3, with the same curve, where the GPU device makes a swapchain of Display P3, as `gpu::Device::getGamut` tells.
    enum class ColorSpace : std::uint8_t {
        Srgb,
        DisplayP3,
    };

    // Where and how the window goes fullscreen, as `enterFullscreen` describes. A mode with a refresh rate of 0 runs at the highest rate of its size.
    struct Fullscreen {
        std::string display;
        std::optional<Display::Mode> mode;
    };

    // The highest frame rate an app may aim for, in frames per second.
    static constexpr int kMaxFrameRate = 1000;

    Window() = default;
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    virtual ~Window();

    // Throws `std::invalid_argument` for a frame rate below 1 or above `kMaxFrameRate`.
    static void requireFrameRate(std::optional<int> value);

    // Throws `std::invalid_argument` for a pixel density cap that is not a positive finite number.
    static void requireMaxPixelDensity(std::optional<float> value);

    // Throws `std::invalid_argument` for the option `raw` with any mode but `Locked`.
    static void requireMouseModeOptions(MouseMode value, MouseModeOptions options);

    // The name of a mouse mode as Lua writes it, such as `confinedHidden`.
    [[nodiscard]] static std::string_view mouseModeName(MouseMode value) noexcept;

    [[nodiscard]] virtual math::Vec2 getFramebufferSize() const noexcept = 0;
    [[nodiscard]] virtual float getPixelDensity() const noexcept = 0;
    [[nodiscard]] virtual bool isFullscreen() const noexcept = 0;

    // Sets the fullscreen of the app: leaves fullscreen, or covers the display of the window at the mode that the desktop runs in. The callback runs exactly once on the frame thread, during the call or at a later frame, with `Granted` once the window is fullscreen or left it, or `Denied` or `Unsupported` with the sentence that says why, such as a browser that goes fullscreen only shortly after an input of the person. A newer change replaces one that the window has not finished, which answers `Denied`, as does a change that the window closes before. An empty callback means that the caller does not want the answer, which then reaches nobody. The end of the owner drops the answer alone, and the window keeps what it was asked for. While a request of another owner decides fullscreen, the window keeps the value of the request and answers `Denied`, and takes the value of the app once no request lasts.
    void setFullscreen(bool value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Covers the display with the id, or the display of the window while the id is empty, at the mode that the desktop runs in, or exclusively in a mode of the display, which the display runs in while the window holds it. Desktops move the window to the display first, browsers go fullscreen on the screen where the person let the page see every screen, and the other platforms keep the window on its display in the mode that the system picks. Throws `std::invalid_argument` for a display that is not connected or a mode that the display does not list. It answers like `setFullscreen`, with `Unsupported` where the platform cannot go fullscreen there.
    void enterFullscreen(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Adds a request of fullscreen on or off, at the mode that the desktop runs in, which answers like `setFullscreen` once the window applied what the requests combine to.
    core::Connection addFullscreen(bool value, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback);
    [[nodiscard]] virtual bool isResizable() const noexcept = 0;
    virtual void setResizable(bool value) = 0;
    virtual void setTitle(std::string_view value) = 0;

    // The cursor over the window, and the cursor that the app sets, which shows while no request of a cursor lasts.
    [[nodiscard]] Cursor getCursor() const noexcept;
    void setCursor(Cursor value);
    core::Connection addCursor(Cursor value, const core::Lifetime& owner);

    // The mode of the mouse over the window, which changes once the platform granted a request of `setMouseMode`.
    [[nodiscard]] MouseMode getMouseMode() const noexcept;

    // Whether the locked mouse reports its raw movement, which the granted request of `setMouseMode` with the option `raw` gives.
    [[nodiscard]] bool isMouseRaw() const noexcept;

    // Puts the mouse in the mode and answers like `setFullscreen`, while a request that the platform grants after a newer one leaves the mode to the newer one. Every platform grants `Normal`. Desktops grant every mode, and a mode that holds the pointer lets it go while the window has no focus and holds it again once the window gets it back. Browsers hide the pointer over the canvas, lock it only during a click or a key of the person and keep no pointer inside the page, iPads and Mac Catalyst windows hide the pointer and lock it where the system lets the app, such as an app that fills the screen, and phones, TVs and headsets have no pointer that an app controls, so the modes that they cannot keep answer `Unsupported`. The option `raw` asks a locked mouse for the counts of the device without the acceleration of the system, which desktops, Android, iPads and the browsers with the option `unadjustedMovement` of the Pointer Lock API give, and the platforms without it answer `Unsupported`. Throws `std::invalid_argument` as `requireMouseModeOptions` does. While a request of another owner decides the mode, the window answers `Denied` and takes the mode of the app once no request lasts.
    void setMouseMode(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Adds a request of a mouse mode, which answers like `setMouseMode` once the window applied what the requests combine to.
    core::Connection addMouseMode(MouseMode value, MouseModeOptions options, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback);
    virtual void setKeyboardVisible(bool value) = 0;
    virtual void requestQuit() = 0;

    // Whether a quit closes the app, which desktops, Android and the headless platform do, while iPhones, iPads, TVs, Mac Catalyst windows and web pages close only through the system or the browser.
    [[nodiscard]] virtual bool canQuit() const noexcept = 0;

    // Returns `Landscape` or `Portrait`. Desktop windows always count as landscape.
    [[nodiscard]] virtual Orientation getOrientation() const = 0;

    // Keeps the screen in the given orientations, or lets it turn freely again with `Any`, and answers like `setFullscreen`: with `Granted` once the window turned to an orientation of the lock, which iPhones and Android do, and at once for `Any`, and with `Unsupported` and the sentence that says why where the system keeps the orientation of the window itself, as iPadOS does for the windows that it turns and resizes, where the window does not turn, as on desktops, Mac Catalyst, TVs and headsets, and where a browser refuses the lock, which it does outside a fullscreen page. Every app starts with the lock of the `orientation` of its `haylen.json`. While a request of another owner decides the lock, the window answers `Denied` and takes the lock of the app once no request lasts.
    void lockOrientation(Orientation value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Adds a request of an orientation lock, which answers like `lockOrientation` once the window applied what the requests combine to.
    core::Connection addOrientationLock(Orientation value, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback);

    // The fold of a foldable or dual-screen device across the window where the platform reports one, which Android does through Jetpack WindowManager, the foldable iPhone through UIKit from iOS 27.1 and browsers through the Viewport Segments and Device Posture APIs, and none elsewhere.
    [[nodiscard]] virtual std::optional<Fold> getFold() const = 0;

    // Writes into `cutouts` the parts of the window that cutouts of the screen hide, such as the camera housing of a notch, a dynamic island or the hole of a camera, in framebuffer pixels: the regions of UIKit on iPhones from iOS 27.1, the cutouts of Android and the housing of the camera of a notched Mac. Other platforms report none, and the vector keeps its storage.
    virtual void getCutouts(std::vector<math::Rect2D>& cutouts) const = 0;

    // The insets of the framebuffer that the system keeps for its bars, its rounded corners and its cutouts, in pixels.
    [[nodiscard]] virtual math::Insets getSafeAreaInsets() const noexcept = 0;

    // Whether the screen of the window is round, as the screen of many watches is, which Android reports, while the screens of the other platforms are rectangles.
    [[nodiscard]] virtual bool isRound() const noexcept = 0;

    // The ambient mode of the screen of a watch, which Android reports on Wear OS, while the screens of the other platforms have none.
    [[nodiscard]] virtual Ambient getAmbient() const noexcept = 0;

    // The height in pixels of the status bar of a phone or tablet that shows over the top of the window, or 0.
    [[nodiscard]] virtual float getStatusBarHeight() const noexcept = 0;

    // Whether the window draws its frames now, which it does not while the system hides it, such as an app in the background.
    [[nodiscard]] virtual bool isTakingFrames() const noexcept = 0;

    // Shows or hides the status bar where the platform has one, which iPhones, iPads and Android do, and keeps reporting the value that was set elsewhere.
    [[nodiscard]] StatusBar getStatusBar() const noexcept;
    void setStatusBar(StatusBar value);
    core::Connection addStatusBar(StatusBar value, const core::Lifetime& owner);

    // Shows or hides the navigation bar of Android, which holds back, home and the recent apps or the handle of the gestures, and keeps reporting the value that was set elsewhere. A hidden bar shows over the app for a while after a swipe from its edge.
    [[nodiscard]] bool isNavigationBarVisible() const noexcept;
    void setNavigationBarVisible(bool value);
    core::Connection addNavigationBar(bool visible, const core::Lifetime& owner);

    // Lets the system gestures at the edges of the screen act at once or defers them to a second swipe, and hides the home indicator until a touch, where the platform has such gestures, which iPhones, iPads and Android do, and keeps reporting the value that was set elsewhere. On iPhones, iPads, Mac Catalyst, the Apple TV and Apple Vision Pro, deferring them also asks the system to leave the buttons of gamepads that it uses for gestures of its own to the app.
    [[nodiscard]] virtual SystemGestures getSystemGestures() const noexcept = 0;
    virtual void setSystemGestures(SystemGestures value) = 0;

    // Keeps the screen on and its saver away while the app shows, or leaves them to the settings of the system, and answers like `setFullscreen`, with `Denied` where a browser refuses its wake lock, such as for a page that hides. Game controllers keep neither the idle timer of iOS and tvOS nor the screen saver of desktops from running, so an app that players drive with them or that plays without input keeps the screen on.
    [[nodiscard]] virtual bool isScreenKeptOn() const noexcept = 0;
    void setKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner = {});

    // Adds a request that keeps the screen on, which answers like `setKeepScreenOn` once the window applied it.
    core::Connection addKeepScreenOn(const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback);

    // The frames per second the app aims for, or nothing for a frame at every refresh of the display, at the highest rate the display shows. Displays that change their refresh, such as those of iPhones, iPads and Android devices, slow down to the rate, and every platform plays a frame every few refreshes when the display refreshes faster, so the frames average the rate. A rate above the refresh of the display plays every refresh while vsync is on, and caps the frames of a window without vsync, which keeps a simple app from spending a whole core. Throws `std::invalid_argument` as `requireFrameRate` does. The rate that the window runs at is the fastest that the app or a request of `addFrameRate` asks for, where every refresh is the fastest, while a dedicated server returns the ticks that it plays in each second, whatever the app asks for once the command line of the server names them.
    [[nodiscard]] std::optional<int> getFrameRate() const noexcept;
    void setFrameRate(std::optional<int> value);
    core::Connection addFrameRate(std::optional<int> value, const core::Lifetime& owner);

    // Whether the frames of the window and its outputs wait for the refresh of the display before they show. Without the wait a frame shows sooner, and may tear where the display allows it, and the app plays as many frames as it can unless `setFrameRate` caps them. A system that always waits keeps its frames at the refresh, as the page of the window in the reference lists.
    [[nodiscard]] virtual bool isVsync() const noexcept = 0;
    virtual void setVsync(bool value) = 0;

    // The most framebuffer pixels that the app draws in each point of the window, or nothing for every pixel of the display. On a denser display the framebuffer shrinks to the cap and the system or the GPU device stretches it over the window, which trades sharpness for fill rate, while the window keeps its size and every size in points and design units stays the same. Throws `std::invalid_argument` as `requireMaxPixelDensity` does.
    [[nodiscard]] virtual std::optional<float> getMaxPixelDensity() const noexcept = 0;
    virtual void setMaxPixelDensity(std::optional<float> value) = 0;

    [[nodiscard]] virtual TextInput& getTextInput() noexcept = 0;

    // Whether the player can point at the screen with a mouse or a touch screen, which a TV remote cannot.
    [[nodiscard]] virtual bool hasPointerDevice() const noexcept = 0;

    // Whether a held key of the keyboard repeats as key-down events whose `repeat` is set, at the delay and the rate of the settings of the system, which desktops, browsers and Android do. The hardware keyboards of iPhones, iPads, Mac Catalyst windows, TVs and headsets report presses and releases alone, so the UI repeats a held key there itself.
    [[nodiscard]] virtual bool hasKeyRepeats() const noexcept = 0;

    // Whether the screens of the system go back as a finger drags them from the edge where the interface starts, as on iPhones and iPads, which the stacks of the navigation then do too. Android keeps that gesture for its own back.
    [[nodiscard]] virtual bool hasEdgeBack() const noexcept = 0;

    // Whether the desktop shows through the transparent pixels of the window. Only a window that opened able to be transparent, which `window.transparent` in `haylen.json` decides, can turn transparent again after it turned opaque, and turning such a window transparent otherwise throws `std::logic_error`. An opaque window shows alpha 1 everywhere, whatever the app draws.
    [[nodiscard]] virtual bool canBeTransparent() const noexcept = 0;
    [[nodiscard]] virtual bool isTransparent() const noexcept = 0;
    virtual void setTransparent(bool value) = 0;

    // Desktop windows can drop their title bar and border, float above other windows, stay out of the taskbar and the Dock, and refuse the focus, so that clicking them never activates the app or takes the keyboard. Platforms whose window fills the screen keep reporting the values that were set.
    [[nodiscard]] virtual bool isDecorated() const noexcept = 0;
    virtual void setDecorated(bool value) = 0;
    [[nodiscard]] virtual bool isAlwaysOnTop() const noexcept = 0;
    virtual void setAlwaysOnTop(bool value) = 0;
    [[nodiscard]] virtual bool isShownInTaskbar() const noexcept = 0;
    virtual void setShowInTaskbar(bool value) = 0;
    [[nodiscard]] virtual bool isFocusable() const noexcept = 0;
    virtual void setFocusable(bool value) = 0;

    // The content area of the window in desktop points, with y down from the top left corner of the primary monitor. Platforms whose window fills the screen report the screen and ignore changes. Throws `std::invalid_argument` for a number that is not finite.
    [[nodiscard]] virtual math::Rect2D getFrame() const = 0;
    virtual void setFrame(const math::Rect2D& value) = 0;

    // Lets clicks pass through the whole window, or through all of it outside the regions, polygons in framebuffer pixels where the app keeps the mouse.
    [[nodiscard]] virtual Passthrough getMousePassthrough() const noexcept = 0;
    virtual void setMousePassthrough(Passthrough mode, std::span<const math::Polygon2D::Outline> regions) = 0;

    // Moves the window with the mouse for as long as the button that just went down stays down, so the player drags the app by its content.
    virtual void startDrag() = 0;

  protected:
    // Throws `std::invalid_argument` for a display or a mode that `enterFullscreen` cannot take, before the window keeps it as the value of the app.
    virtual void requireFullscreenTarget(const Fullscreen& value) const = 0;

    // What the window applies on the platform once it combined the values of the app and the requests, where the functions that answer always receive a callback.
    virtual void applyFullscreen(bool value, std::function<void(SystemAnswer answer)> callback) = 0;
    virtual void applyFullscreenTarget(const Fullscreen& value, std::function<void(SystemAnswer answer)> callback) = 0;
    virtual void applyMouseMode(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback) = 0;
    virtual void applyKeepScreenOn(bool value, std::function<void(SystemAnswer answer)> callback) = 0;
    virtual void applyOrientationLock(Orientation value, std::function<void(SystemAnswer answer)> callback) = 0;
    virtual void applyStatusBar(StatusBar value) = 0;
    virtual void applyNavigationBar(bool visible) = 0;
    virtual void applyCursor(Cursor value) = 0;
    virtual void applyFrameRate(std::optional<int> value) = 0;

    // The frames per second that the window plays for the rate that the app and the requests ask for, which is that rate unless the platform paces the frames itself.
    [[nodiscard]] virtual std::optional<int> pickFrameRate(std::optional<int> asked) const noexcept;

  private:
    enum class Resource : std::uint8_t {
        Fullscreen,
        MouseMode,
        Cursor,
        OrientationLock,
        StatusBar,
        NavigationBar,
        KeepScreenOn,
        FrameRate,
    };

    // The value that the app or a request asks of one resource, in the field of that resource.
    struct Wanted {
        bool fullscreen = false;
        MouseMode mouseMode = MouseMode::Normal;
        MouseModeOptions mouseOptions{};
        Cursor cursor = Cursor::Default;
        Orientation orientation = Orientation::Any;
        StatusBar statusBar = StatusBar::Hidden;
        bool navigationBar = false;
        bool keepScreenOn = false;
        std::optional<int> frameRate{};
    };

    // One request of an owner, which ends once with its owner or its connection.
    class Request final : public core::Connection::Link {
      public:
        Request(Window& target, Resource kind, const Wanted& value) noexcept : window(target), resource(kind), wanted(value) {}

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return !ended;
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }

        Window& window;
        Resource resource;
        Wanted wanted;
        core::Connection ending;
        bool granted = false;
        bool ended = false;
    };

    [[nodiscard]] static std::function<void(SystemAnswer answer)> answerTo(std::function<void(SystemAnswer answer)> callback);

    // The answer of a value of the app or a request that a newer request of another owner decides.
    [[nodiscard]] static SystemAnswer heldBy(Resource resource);

    // Returns the newest request of the resource that lasts, or null.
    [[nodiscard]] const Request* findNewest(Resource resource) const noexcept;

    // Adds a request and applies what the resource combines to, which answers the callback.
    core::Connection add(Resource resource, const Wanted& value, const core::Lifetime& owner, std::function<void(SystemAnswer answer)> callback);

    // Ends a request once and applies what the requests that remain and the app combine to.
    void end(Request& request) noexcept;

    // Applies what the app and the requests of the resource combine to, and answers the callback once the platform applied it.
    void apply(Resource resource, std::function<void(SystemAnswer answer)> callback);
    void applyMouse(MouseMode value, MouseModeOptions options, std::function<void(SystemAnswer answer)> callback);

    Wanted app;
    std::optional<Fullscreen> appFullscreenTarget;
    std::vector<std::shared_ptr<Request>> requests;
    MouseMode mouseMode = MouseMode::Normal;
    bool mouseRaw = false;
    std::uint64_t mouseModeRequest = 0;
    std::uint64_t mouseModeGranted = 0;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::Window::StatusBar> : EnumTable<haylen::platform::Window::StatusBar> {
    static constexpr std::array<Entry, 4> kNames{{{"hidden", Value::Hidden}, {"auto", Value::Auto}, {"light", Value::Light}, {"dark", Value::Dark}}};
};

template <> struct EnumNames<haylen::platform::Window::SystemGestures> : EnumTable<haylen::platform::Window::SystemGestures> {
    static constexpr std::array<Entry, 3> kNames{{{"system", Value::System}, {"deferred", Value::Deferred}, {"autoHideIndicator", Value::AutoHideIndicator}}};
};

template <> struct EnumNames<haylen::platform::Window::Redraw> : EnumTable<haylen::platform::Window::Redraw> {
    static constexpr std::array<Entry, 2> kNames{{{"always", Value::Always}, {"onChange", Value::OnChange}}};
};

template <> struct EnumNames<haylen::platform::Window::DynamicRange> : EnumTable<haylen::platform::Window::DynamicRange> {
    static constexpr std::array<Entry, 2> kNames{{{"standard", Value::Standard}, {"extended", Value::Extended}}};
};

template <> struct EnumNames<haylen::platform::Window::ColorSpace> : EnumTable<haylen::platform::Window::ColorSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"srgb", Value::Srgb}, {"displayP3", Value::DisplayP3}}};
};

template <> struct EnumNames<haylen::platform::Window::Cursor> : EnumTable<haylen::platform::Window::Cursor> {
    static constexpr std::array<Entry, 11> kNames{{
        {"default", Value::Default},
        {"arrow", Value::Arrow},
        {"iBeam", Value::IBeam},
        {"crosshair", Value::Crosshair},
        {"pointingHand", Value::PointingHand},
        {"resizeHorizontal", Value::ResizeHorizontal},
        {"resizeVertical", Value::ResizeVertical},
        {"resizeDiagonalDown", Value::ResizeDiagonalDown},
        {"resizeDiagonalUp", Value::ResizeDiagonalUp},
        {"resizeAll", Value::ResizeAll},
        {"notAllowed", Value::NotAllowed},
    }};
};

template <> struct EnumNames<haylen::platform::Window::MouseMode> : EnumTable<haylen::platform::Window::MouseMode> {
    static constexpr std::array<Entry, 5> kNames{{
        {"normal", Value::Normal},
        {"hidden", Value::Hidden},
        {"locked", Value::Locked},
        {"confined", Value::Confined},
        {"confinedHidden", Value::ConfinedHidden},
    }};
};

template <> struct EnumNames<platform::Window::Passthrough> : EnumTable<platform::Window::Passthrough> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"whole", Value::Whole}, {"regions", Value::Regions}}};
};

} // namespace haylen::core
