#pragma once

#include <jni.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Ambient.hpp"
#include "haylen/platform/Fold.hpp"
#include "haylen/platform/Orientation.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The activity of the app, `dev.haylen.HaylenActivity`, with what its Java side reports: the safe area, the status bar, the orientation and the fold of the screen, set on the UI thread, whether the device is a TV, and whether the app has drawn, which the splash screen reads. It also hands the activity the orientation, the bars, the gestures, the screen that stays on and whether the app takes back, and reads what launched it. The state outlives each activity, since the process outlives them.
class Activity final {
  public:
    explicit Activity(std::shared_ptr<Jni> value);

    // Keeps the insets of the safe area and the height in window pixels of the status bar while it shows, which the activity reports together.
    void setSafeArea(const math::Insets& insets, float statusBar);
    [[nodiscard]] math::Insets getSafeAreaInsets();
    [[nodiscard]] float getStatusBarHeight() const noexcept;

    // Turn the window pixels that the Java side reports into framebuffer pixels, which are fewer when the app turns high DPI off. They run on the frame thread, which owns the size of the framebuffer.
    [[nodiscard]] static math::Insets toFramebuffer(const math::Insets& value) noexcept;
    [[nodiscard]] static math::Rect2D toFramebuffer(const math::Rect2D& value) noexcept;

    // The pixels of the display per density-independent pixel, which the activity reports when it starts and whenever the configuration changes.
    void setDensity(float value) noexcept;
    [[nodiscard]] float getDensity() const noexcept;

    void setOrientation(Orientation value) noexcept;
    [[nodiscard]] Orientation getOrientation() const noexcept;

    // What Jetpack WindowManager reports of the fold of a foldable device across the window: whether there is one, its bounds and how it holds.
    struct FoldReport {
        bool present = false;
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;
        bool vertical = false;
        bool halfOpened = false;
        bool separating = false;
        bool occluding = false;
    };

    // Keeps the fold that Jetpack WindowManager reports on the UI thread whenever the layout of the window changes.
    void receiveFold(const FoldReport& report);
    [[nodiscard]] std::optional<Fold> getFold();

    // The cutouts of the screen over the window, in pixels of the window, which the activity reports with its insets as the left, top, right and bottom edges of each cutout in turn.
    void setCutouts(std::span<const std::int32_t> edges);
    void getCutouts(std::vector<math::Rect2D>& value);

    // Whether Android leaves the shape of the window free, as it does on a large screen for an app that targets API level 36 or later and is no game, and whether the window fills the display, which `HaylenTurnScreen` reports whenever the layout or the configuration of the activity changes.
    void setWindowShape(bool free, bool filling) noexcept;
    [[nodiscard]] bool isWindowShapeFree() const noexcept;
    [[nodiscard]] bool isWindowFillingScreen() const noexcept;

    // Hands the app the copies of the files that fell on the window, from the thread that copied them, with the point in pixels of the window.
    static void receiveFileDrop(std::vector<std::string> paths, math::Vec2 position);

    // A TV has no touch screen, so the player drives the app with a remote or a gamepad.
    void setTelevision(bool value) noexcept;
    [[nodiscard]] bool isTelevision() const noexcept;

    // Whether the screen is round, as the screen of many watches is, which the configuration of the activity tells.
    void setScreenRound(bool value) noexcept;
    [[nodiscard]] bool isScreenRound() const noexcept;

    // The ambient mode of the screen of a watch, which the observer of the ambient mode of Wear OS reports.
    void setAmbient(const Ambient& value);
    [[nodiscard]] Ambient getAmbient();

    // Lets the splash screen of the activity fade out over the seconds once the app has drawn a frame, so nothing black shows between the two.
    void endSplashScreen(float fadeOutSeconds) noexcept;
    [[nodiscard]] float getSplashFadeOut() const noexcept;

    // Keeps the splash screen of a new activity until the app draws in it, since the process outlives its activities.
    void holdSplashScreen() noexcept;
    [[nodiscard]] bool isFramePresented() const noexcept;

    // Takes 0 for landscape, 1 for portrait and 2 for any orientation.
    void lockOrientation(int value);

    // Takes the value of `Window::StatusBar`: 0 hides the status bar, and 1, 2 and 3 show it with the content of the theme of the system, light content or dark content.
    void setStatusBar(int value);

    // Shows the navigation bar, or hides it until a swipe from its edge shows it for a while.
    void setNavigationBarVisible(bool value);

    // Takes the value of `Window::SystemGestures`: 1 keeps the back gesture off the lower part of the side edges, and 0 and 2 leave the edges to the system.
    void setSystemGestures(int value);

    // Keeps the screen of the device on while the activity shows, or leaves it to the system.
    void keepScreenOn(bool value);

    // Tells the activity whether the app takes the back button, which on Android 13 and later decides whether back reaches the app or leaves it with the back animation of the system.
    void captureBack(bool value);

    // The WebSocket address of the development server that the intent of a debuggable app names, which `haylen app run` launches it with, or an empty text.
    [[nodiscard]] std::string getDevelopmentServer();

    // The launch arguments of the app that the intent of the activity holds in the extra `dev.haylen.arguments`, such as the test that a UI test opens.
    [[nodiscard]] std::vector<std::string> getLaunchArguments();

    // The graphics API that the extra `dev.haylen.graphicsApi` of the intent of the activity names, which the window tries first, or an empty text.
    [[nodiscard]] std::string getGraphicsApi();

    // Whether the system destroys the activity only to make it again at once, such as for a new configuration.
    [[nodiscard]] bool isRelaunching(jobject activity);

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method lockOrientationMethod;
    Jni::Method setStatusBarMethod;
    Jni::Method setNavigationBarVisibleMethod;
    Jni::Method setSystemGesturesMethod;
    Jni::Method keepScreenOnMethod;
    Jni::Method captureBackMethod;
    Jni::Method developmentServerMethod;
    Jni::Method launchArgumentsMethod;
    Jni::Method graphicsApiMethod;
    Jni::Method relaunchingMethod;

    std::mutex mutex;
    math::Insets safeAreaInsets;
    std::optional<Fold> fold;
    std::vector<math::Rect2D> cutouts;
    Ambient ambient;
    std::atomic<bool> framePresented = false;
    std::atomic<float> splashFadeOut = 0.0F;
    std::atomic<bool> television = false;
    std::atomic<bool> screenRound = false;
    std::atomic<bool> windowShapeFree = false;
    std::atomic<bool> windowFillingScreen = true;
    std::atomic<float> density = 1.0F;
    std::atomic<float> statusBarHeight = 0.0F;
    std::atomic<Orientation> orientation = Orientation::Landscape;
};

} // namespace haylen::platform::android
