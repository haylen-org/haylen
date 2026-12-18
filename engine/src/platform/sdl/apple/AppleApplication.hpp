#pragma once

#include <TargetConditionals.h>

#include "haylen/core/AppConfig.hpp"
#include "platform/sdl/Runtime.hpp"

#if !TARGET_OS_OSX
#include "platform/SurfaceCheck.hpp"
#endif

namespace haylen::platform::sdl {

// The application of Apple platforms around the window that SDL opens. On macOS the runtime creates the application with the application delegate of Haylen before SDL starts, so SDL leaves the application, its delegate and its menus to the runtime. On iOS, iPadOS, Mac Catalyst, tvOS and visionOS, UIKit creates the application and scene delegate of Haylen, which derives from the one of SDL, so SDL runs the app inside the scene while the plugins receive every event of the application and its scenes.
class AppleApplication final {
  public:
    // The parts of the runtime of SDL on Apple platforms: the application and its window, the frame pacer, which wakes the main callbacks from the run loop of AppKit or UIKit, and the input that the application reads on its own.
    [[nodiscard]] static Runtime::Parts getRuntimeParts();

#if !TARGET_OS_OSX
    // Marks the start of the app and tells whether this caller starts it, which the scene of the window that connects first asks before SDL starts the app there.
    [[nodiscard]] static bool takeStart() noexcept;
#endif

  private:
    static void prepare();
    static void startPacing(Runtime& runtime);
    static void prepareWindow(const core::AppConfig& config);
    static void finishLaunching(Runtime& runtime);

#if TARGET_OS_OSX
    // Whether the native field that edits a text field of the UI holds the keyboard, whose keys then belong to that field alone.
    [[nodiscard]] static bool isTextFieldFocused() noexcept;
#else
    // Follows each frame: the remote of an Apple TV, and the surface of the window in debug builds.
    static void followFrame();

    // Checks that the view of the window covers the window and that its drawable has the pixels of the bounds of the view, which debug builds do every frame.
    static void checkSurface();

    // Starts the app without a window for a hold of the engine that comes before any scene of the window, on the main thread.
    static void wake();
    static void startForHold();

    static inline bool started = false;

    // The check of debug builds that the view and the drawable of the window cover the window at every frame.
    static inline SurfaceCheck surfaceCheck;
#endif
};

} // namespace haylen::platform::sdl
