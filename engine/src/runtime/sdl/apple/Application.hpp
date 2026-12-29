#pragma once

#include <TargetConditionals.h>

#include <cstdint>
#include <memory>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#import "runtime/apple/Accessibility.hpp"
#import "runtime/apple/HaylenMetalLayerView.h"
#import "runtime/apple/NativeViews.hpp"
#import "runtime/apple/Plugins.hpp"
#include "runtime/sdl/Runtime.hpp"
#import "runtime/sdl/apple/HaylenFramePacer.h"

#if TARGET_OS_OSX
#import "runtime/sdl/apple/HaylenAppDelegate.h"
#else
#include "runtime/SurfaceCheck.hpp"
#endif
#if TARGET_OS_TV
#import "runtime/sdl/apple/ControllerInput.hpp"
#elif !TARGET_OS_OSX
#import "runtime/apple/HaylenFileDrop.h"
#endif

@class HaylenSceneDelegate;

namespace haylen::platform::sdl::apple {

// The application of Apple platforms around the window that SDL opens, which the runtime of the process keeps among its capabilities for the delegates that AppKit and UIKit make. On macOS the runtime creates the application with the application delegate of Haylen before SDL starts, so SDL leaves the application, its delegate and its menus to the runtime. On iOS, iPadOS, Mac Catalyst, tvOS and visionOS, UIKit creates the application and scene delegate of Haylen, which derives from the one of SDL, so SDL runs the app inside the scene while the plugins receive every event of the application and its scenes.
class Application final {
  public:
    Application(std::shared_ptr<platform::apple::Accessibility> accessibility, std::shared_ptr<platform::apple::NativeViews> nativeViews, std::shared_ptr<platform::apple::Plugins> plugins);

    // The parts of the runtime of SDL on Apple platforms: the application and its window, the frame pacer, which wakes the main callbacks from the run loop of AppKit or UIKit, and the input that the application reads on its own.
    [[nodiscard]] Runtime::Parts getRuntimeParts();

    // Lays the native views of the GUIs, the elements of screen readers and the overlay of the plugins over the view of the app, in that order from the bottom, once the window of the app exists.
#if TARGET_OS_OSX
    void coverContent(NSView* content);
#else
    void coverContent(UIView* content);
#endif

    // Moves the frames onto the screen that the window shows on now, as the window joins or leaves a scene.
    void followScreen();

#if !TARGET_OS_OSX
    // Marks the start of the app and tells whether this caller starts it, which the scene of the window that connects first asks before SDL starts the app there.
    [[nodiscard]] bool takeStart() noexcept;

    // Keeps the scene of the window that connected while the app that a hold started had not opened its window yet, which takes the window once it opens.
    void awaitWindow(HaylenSceneDelegate* scene);

    // The scene that waits for the window, which it takes, or nil.
    [[nodiscard]] HaylenSceneDelegate* takeWaitingScene();
#endif

  private:
    void prepare();
    void hearPlayer(const core::EmbeddingClient::Report& report);
    void startPacing(Runtime& runtime);
    void prepareWindow(const core::AppConfig& config);
    void finishLaunching(Runtime& runtime);

    // Lays a new Metal layer under everything else that covers the app, over the one of the view of SDL, which shows nothing from then on, or returns null while the layer of the window still has its drawables.
    [[nodiscard]] void* renewMetalLayer(SDL_MetalView view);

    std::shared_ptr<platform::apple::Accessibility> accessibility;
    std::shared_ptr<platform::apple::NativeViews> nativeViews;
    std::shared_ptr<platform::apple::Plugins> plugins;

    // The view of the layer that took the place of the one of SDL.
    HaylenMetalLayerView* renewed = nil;

    // The source of the frames, which lives as long as the process, since the scenes of UIKit follow it before and after the runtime plays.
    HaylenFramePacer* pacer = [HaylenFramePacer new];

#if TARGET_OS_OSX || TARGET_OS_TV
    // Whether the native field that edits a text field of the UI holds the keyboard, whose keys then belong to that field alone. On the Apple TV the keyboard of the system takes the presses of the remote and of the controllers, which UIKit also hands the view of the app.
    [[nodiscard]] static bool isTextFieldFocused();
#endif

#if TARGET_OS_OSX
    // Lays the native views of the GUIs on an output and the elements of screen readers over the content of the window of the output, in that order from the bottom, and lets them go with the window.
    void followOutputWindow(std::uint32_t output, NSWindow* window);
    void releaseOutputWindow(std::uint32_t output);

    // The delegate of the application, which AppKit holds only weakly.
    HaylenAppDelegate* delegate = nil;
#else
    // Follows each frame: the headroom of the screen of the window, the remote of an Apple TV, and the surface of the window in debug builds.
    void followFrame();

    // Checks that the view of the window covers the window and that its drawable has the pixels of the bounds of the view, which debug builds do every frame.
    void checkSurface();

    // Starts the app without a window for a hold of the engine that comes before any scene of the window, on the main thread.
    void wake();
    void startForHold();

    bool started = false;

    // The check of debug builds that the view and the drawable of the window cover the window at every frame.
    SurfaceCheck surfaceCheck;

    NSHashTable<HaylenSceneDelegate*>* waiting = [NSHashTable weakObjectsHashTable];
#endif
#if TARGET_OS_TV
    ControllerInput controllerInput;
#elif !TARGET_OS_OSX
    // Takes the files that fall on the view of the app, whose interaction holds it only weakly.
    HaylenFileDrop* fileDrop = [HaylenFileDrop new];
#endif
};

} // namespace haylen::platform::sdl::apple
