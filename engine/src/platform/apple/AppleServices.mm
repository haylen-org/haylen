#import "platform/apple/AppleServices.hpp"

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>
#endif

#include <algorithm>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "content/FolderStoreFiles.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/io/Package.hpp"
#include "io/CompositePackage.hpp"
#include "platform/AccessibilityService.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/DesktopService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/OutputsService.hpp"
#include "platform/Player.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemFontsService.hpp"
#include "platform/SystemService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/UserDataService.hpp"
#include "platform/VideoDecodersService.hpp"
#import "platform/apple/AppleAccessibility.hpp"
#import "platform/apple/AppleAccessibilitySettings.hpp"
#import "platform/apple/AppleBackgroundAudio.hpp"
#import "platform/apple/AppleBattery.hpp"
#import "platform/apple/AppleBridge.hpp"
#import "platform/apple/AppleCutouts.hpp"
#import "platform/apple/AppleDesktop.hpp"
#import "platform/apple/AppleDisplays.hpp"
#import "platform/apple/AppleFold.hpp"
#import "platform/apple/AppleFonts.hpp"
#import "platform/apple/AppleGamepads.hpp"
#import "platform/apple/AppleLanguages.hpp"
#import "platform/apple/AppleMemory.hpp"
#import "platform/apple/AppleNetwork.hpp"
#import "platform/apple/AppleOrientation.hpp"
#import "platform/apple/ApplePlugins.hpp"
#import "platform/apple/ApplePowerSaving.hpp"
#import "platform/apple/AppleScreens.hpp"
#import "platform/apple/AppleStatusBar.hpp"
#import "platform/apple/AppleSystem.hpp"
#import "platform/apple/AppleSystemGestures.hpp"
#import "platform/apple/AppleTextInput.hpp"
#import "platform/apple/AppleThermalState.hpp"
#import "platform/apple/AppleTimeZone.hpp"
#import "platform/apple/AppleTurnScreen.hpp"
#import "platform/apple/AppleVideoDecoder.hpp"
#import "platform/apple/AppleWindowSize.hpp"
#import "platform/apple/CatalystWindow.hpp"
#include "platform/sdl/Clipboard.hpp"
#include "platform/sdl/Layer.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/WindowService.hpp"
#import "platform/sdl/apple/AppleApplication.hpp"
#if !TARGET_OS_OSX
#include "haylen/core/Kernel.hpp"
#include "platform/BackgroundHoldsService.hpp"
#import "platform/apple/AppleBackgroundTime.hpp"
#import "platform/apple/AppleGamepads.hpp"
#endif
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import "platform/apple/AppleOutputs.hpp"
#endif
#if !TARGET_OS_TV
#import "platform/apple/ApplePasteboard.hpp"
#endif
#if TARGET_OS_IOS
#import "platform/apple/ApplePointer.hpp"
#endif
#if !TARGET_OS_OSX
#import "platform/apple/AppleSplash.hpp"
#endif

namespace haylen::platform {

// Only a Mac has a desktop of windows, which `AppleDesktop` follows. AppKit repeats a held key, while UIKit apps read their hardware keyboard through GameController, which reports presses and releases alone.
void AppleServices::provide(RuntimePlugin& runtime) {
    CrashReportsService::install(runtime);
    // clang-format off
    const auto system = std::make_shared<SystemService>(kName, &AppleSystem::getInfo, [] { return TARGET_OS_TV == 0; }, [] { return TARGET_OS_OSX != 0; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(&AppleServices::getUserDataDirectory, nullptr, nullptr);
    const auto plugins = std::make_shared<ApplePlugins>();
    runtime.addCapability(plugins);
    const auto accessibility = std::make_shared<AppleAccessibility>();
    const auto application = std::make_shared<sdl::AppleApplication>(accessibility, plugins);
    runtime.addCapability(application);
    runtime.addCapability(std::make_shared<sdl::Layer>(sdl::Layer{.parts = application->getRuntimeParts()}));
    const auto nativeCalls = std::make_shared<NativeCallsService>([plugins] { return plugins->getIds(); }, &AppleServices::dispatch, &AppleBridge::cancel, &ApplePlugins::reportError);
    const auto appleScreens = std::make_shared<AppleScreens>();
    runtime.addCapability(appleScreens);
    const auto screens = std::make_shared<ScreensService>([appleScreens](const ScreenRequest& request) { appleScreens->open(request); }, [appleScreens](std::uint64_t id) { appleScreens->cancel(id); });
#if TARGET_OS_OSX
    const auto displays = std::make_shared<SystemDisplaysService>(&AppleDesktop::getDisplays, &AppleDesktop::getWindowDisplayId, &AppleDesktop::getFrame);
#else
    // UIKit tells nothing of an external display whose scene it does not connect, so an iPhone or an iPad without `window.externalDisplays` of `haylen.json` cannot tell that one is there, and lists every display that it knows.
    const auto appleDisplays = std::make_shared<AppleDisplays>();
    runtime.addCapability(appleDisplays);
    const auto displays = std::make_shared<SystemDisplaysService>([appleDisplays] { return appleDisplays->getDisplays(); }, [appleDisplays] { return appleDisplays->getWindowDisplayId(); }, &AppleServices::getWindowFrame);
#endif
    const auto deviceScreen = std::make_shared<DeviceScreenService>(describeScreen(runtime));
    // The pasteboards of Apple platforms may ask the person before the app reads them, while the clipboard that an Apple TV keeps inside the app answers during the call.
#if TARGET_OS_TV
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &sdl::Clipboard::read});
#else
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &ApplePasteboard::read});
#endif
    runtime.provide(port::Provision::of(clipboard));
    const auto appleTextInput = std::make_shared<AppleTextInput>();
    runtime.provide(port::Provision::of(std::make_shared<TextInputService>([appleTextInput]() -> TextInput& { return *appleTextInput; })));
    runtime.provide(port::Provision::of(deviceScreen));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    const auto fonts = std::make_shared<AppleFonts>();
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>([fonts](char32_t codePoint) { return fonts->find(codePoint); }, [fonts](const SystemFont& font) { return fonts->read(font); })));
    runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&AppleServices::openVideo)));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(
        [accessibility] { return accessibility->isTreeWanted(); },
        [accessibility](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { accessibility->showTree(elements, changes); },
        [accessibility](std::string_view text, bool interrupt) { accessibility->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Said)));
    // clang-format on
#if TARGET_OS_OSX
    runtime.provide(port::Provision::of(std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &sdl::Runtime::pollGamepads, .motion = &sdl::Runtime::setGamepadMotion, .rumble = &sdl::Runtime::rumbleGamepad})));
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = &AppleDesktop::setStyle});
    runtime.addCapability(window);
    runtime.provide(port::Provision::of(window));
    const auto appleDesktop = std::make_shared<AppleDesktop>();
    // clang-format off
    const auto desktop = std::make_shared<DesktopService>(DesktopService::Functions{
        .style = [window](const WindowStyle& value) { window->setStyle(value); },
        .background = &AppleDesktop::setBackground,
        .frame = &AppleDesktop::setFrame,
        .passthrough = [appleDesktop](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { appleDesktop->setPassthrough(mode, regions); },
        .drag = [appleDesktop] { appleDesktop->startDrag(); },
        .watch = [appleDesktop] { appleDesktop->watch(); },
        .update = [appleDesktop] { appleDesktop->update(); },
        .nativeWindow = &AppleDesktop::getNativeWindow});
    // clang-format on
    runtime.provide(port::Provision::of(desktop));
    runtime.provide(port::Provision::of(std::make_shared<OutputsService>(OutputsService::Functions{.open = &sdl::Runtime::openOutput, .close = &sdl::Runtime::closeOutput, .report = &sdl::Runtime::getOutputReport})));
#else
    // UIKit keeps a launch screen over the window until the app drew, and its apps never end themselves. Only an iPad, and an iPad app on a Mac, has a pointer that the app may lock, which UIKit settles once the scene of the app may keep it.
    const auto splash = std::make_shared<AppleSplash>();
    runtime.addCapability(splash);
#if TARGET_OS_IOS
    const auto pointer = std::make_shared<ApplePointer>();
    sdl::WindowService::Parts parts{.refuseMouseMode = &AppleServices::refuseMouseMode, .awaitMouseLock = [pointer](sdl::WindowService::Answer answer) { pointer->awaitLock(std::move(answer)); }, .refreshPointer = &ApplePointer::refreshStyle, .endSplashScreen = [splash](float seconds) { splash->end(seconds); }, .canQuit = false};
#else
    sdl::WindowService::Parts parts{.refuseMouseMode = &AppleServices::refuseMouseMode, .endSplashScreen = [splash](float seconds) { splash->end(seconds); }, .canQuit = false};
#endif
    const auto window = std::make_shared<sdl::WindowService>(std::move(parts));
    runtime.addCapability(window);
    runtime.provide(port::Provision::of(window));
    // UIKit apps read their controllers through GameController, which reads the Siri Remote as a controller of its own while UIKit keeps its presses for the focus, and SDL reads them through GameController there too, so it would add nothing.
    const auto gamepads = std::make_shared<AppleGamepads>();
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<GamepadsService>(GamepadsService::Functions{
        .poll = [gamepads](std::span<input::GamepadState> states) { gamepads->poll(states); },
        .motion = [gamepads](input::GamepadMotion::Sensors sensors) { gamepads->setMotion(sensors); },
        .rumble = [gamepads](std::size_t slot, float low, float high, float seconds) { gamepads->rumble(slot, low, high, seconds); }})));
    // clang-format on
    const auto backgroundAudio = std::make_shared<AppleBackgroundAudio>();
    runtime.addCapability(backgroundAudio);
    runtime.provide(port::Provision::of(backgroundAudio));
    // UIKit suspends an app soon after it goes to the background, so what the app started there, such as the writes of its storage, holds the time that UIKit gives it to finish.
    const auto backgroundTime = std::make_shared<AppleBackgroundTime>();
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<BackgroundHoldsService>(BackgroundHoldsService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); },
        .begin = [backgroundTime](std::function<void()> expired) { return backgroundTime->begin(std::move(expired)); },
        .end = [backgroundTime] { backgroundTime->end(); },
        .post = &AppleServices::postToFrameThread})));
    // clang-format on
#endif
#if TARGET_OS_VISION
    runtime.provide(port::Provision::of(std::make_shared<AppleWindowSize>()));
#endif
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    // UIKit shows the outputs of iPhones and iPads in the scenes of their external displays, while Mac Catalyst, tvOS and visionOS show an app on the display of its window alone.
    const auto outputs = std::make_shared<AppleOutputs>(appleDisplays);
    runtime.addCapability(outputs);
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<OutputsService>(OutputsService::Functions{
        .open = [outputs](std::uint32_t number, std::string_view display, const Output::Options&) { return outputs->open(number, display, describeOutputSurface()); },
        .close = [outputs](std::uint32_t number) { outputs->close(number); },
        .report = [outputs](std::uint32_t number) { return outputs->getReport(number); },
        .externalDisplays = [outputs](bool value) { outputs->setAccessory(value); }})));
    // clang-format on

    // The system of an iPad turns and resizes the window of every app with the device and the person, whatever orientations the app takes, while an iPhone gives the window the orientations of the app.
    if (UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad) {
        runtime.provide(port::Provision::of(std::make_shared<AppleTurnScreen>()));
    }
#endif
    runtime.addObserver(std::make_unique<AppleNetwork>());
    runtime.addObserver(std::make_unique<AppleBattery>());
    runtime.addObserver(std::make_unique<ApplePowerSaving>());
    runtime.addObserver(std::make_unique<AppleThermalState>());
    runtime.addObserver(std::make_unique<AppleTimeZone>());
    runtime.addObserver(std::make_unique<AppleAccessibilitySettings>());
    runtime.addObserver(std::make_unique<AppleLanguages>());
    runtime.addObserver(std::make_unique<AppleMemory>());
    runtime.setPhases({.launch = &AppleServices::launchPlatform, .end = &AppleServices::endProcess});
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
// The surface of an output takes the samples and the vertical sync of the window of the app.
gpu::Surface AppleServices::describeOutputSurface() {
    const sdl::Window& window = sdl::Runtime::find()->getWindow();
    return {.sampleCount = window.getSampleCount(), .vsync = window.isVsync()};
}
#endif

void AppleServices::launchPlatform() {
#if !TARGET_OS_OSX
    [NSNotificationCenter.defaultCenter addObserverForName:AVAudioSessionMediaServicesWereResetNotification object:nil queue:nil usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { Player::postEvent({.type = Event::Type::AudioServicesReset}); }); }];
#endif
#if TARGET_OS_MACCATALYST
    CatalystWindow::observe();
#endif
}

void AppleServices::endProcess() {
    AppleBridge::clearHandlers();
}

std::shared_ptr<io::Package> AppleServices::openBundledPackage() {
    // Bundles keep the package in their resources, and a plain executable keeps it next to itself, which is where the main bundle points too.
    NSString* resources = NSBundle.mainBundle.resourcePath;
    const std::filesystem::path folder = std::filesystem::path(resources.UTF8String) / "app";
    if (std::filesystem::is_directory(folder)) {
        std::shared_ptr<io::Package> files = io::Package::openDirectory(folder);
#if TARGET_OS_OSX
        // The shards of the packs that a store installs on their own, such as the expansions of a desktop game, land in `packs` next to the app, outside its signed bundle.
        const std::filesystem::path packs = std::filesystem::path(NSBundle.mainBundle.bundlePath.UTF8String).parent_path() / "packs";
        if (std::filesystem::is_directory(packs)) {
            files = std::make_shared<io::CompositePackage>("app", std::vector<std::shared_ptr<const io::Package>>{files, io::Package::openDirectory(packs)});
        }
#endif
        return content::BundledPackage::open(std::move(files), content::Bootstrap::find(), [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return io::Package::open(folder.string() + ".zip");
}

std::filesystem::path AppleServices::getUserDataDirectory(std::string_view identifier) {
#if TARGET_OS_TV
    // Apps on tvOS keep no permanent local files, so caches are the only writable place.
    const NSSearchPathDirectory directory = NSCachesDirectory;
#else
    const NSSearchPathDirectory directory = NSApplicationSupportDirectory;
#endif
    NSString* root = NSSearchPathForDirectoriesInDomains(directory, NSUserDomainMask, YES).firstObject;
    return std::filesystem::path(root.UTF8String) / std::string(identifier);
}

// Downloaded content comes back with a download, so it stays out of backups, and tvOS keeps it among the caches, which the system may clear.
std::filesystem::path AppleServices::getContentStoreDirectory(std::string_view identifier) {
#if TARGET_OS_TV
    const NSSearchPathDirectory directory = NSCachesDirectory;
#else
    const NSSearchPathDirectory directory = NSApplicationSupportDirectory;
#endif
    NSString* root = NSSearchPathForDirectoriesInDomains(directory, NSUserDomainMask, YES).firstObject;
    const std::filesystem::path folder = std::filesystem::path(root.UTF8String) / (std::string(identifier) + "-content");
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:folder.c_str()] isDirectory:YES];
    [url setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
    return folder;
}

// Windows of iPhones, iPads and TVs fill their screen.
#if !TARGET_OS_OSX
// An iPhone has no pointer that the app controls, an iPad and a Mac keep none inside the window of an iPad app, and a TV and a headset show no pointer for the app.
std::optional<std::string> AppleServices::refuseMouseMode(Window::MouseMode value) {
#if TARGET_OS_IOS
    if (value != Window::MouseMode::Normal && !ApplePointer::isControllable()) {
        return std::format("An iPhone has no pointer that an app controls, so the mouse cannot take the mode \"{}\".", Window::mouseModeName(value));
    }

    if (value == Window::MouseMode::Confined || value == Window::MouseMode::ConfinedHidden) {
        return std::format("An iPad or a Mac keeps no pointer inside the window of an iPad app, so the mouse cannot take the mode \"{}\".", Window::mouseModeName(value));
    }

    return std::nullopt;
#else
    if (value != Window::MouseMode::Normal) {
        return std::format("An Apple TV and an Apple Vision Pro have no pointer that an app controls, so the mouse cannot take the mode \"{}\".", Window::mouseModeName(value));
    }

    return std::nullopt;
#endif
}
#endif

#if !TARGET_OS_OSX
math::Rect2D AppleServices::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}
#endif

// Only iPhones and iPads turn their screen, show a status bar, take swipes at the edges of the screen and have a fold and cutouts, while the windows of Macs, Mac Catalyst apps, TVs and headsets count as landscape and do not turn. A Mac reports the housing of its camera, and every other Apple device has neither fold nor cutouts.
DeviceScreenService::Functions AppleServices::describeScreen([[maybe_unused]] RuntimePlugin& runtime) {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    const auto orientation = std::make_shared<AppleOrientation>();
    const auto statusBar = std::make_shared<AppleStatusBar>();
    const auto gestures = std::make_shared<AppleSystemGestures>();
    const auto fold = std::make_shared<AppleFold>();
    const auto cutouts = std::make_shared<AppleCutouts>();
    runtime.addCapability(orientation);
    runtime.addCapability(statusBar);
    runtime.addCapability(gestures);
    runtime.addCapability(fold);
    runtime.addCapability(cutouts);
    // clang-format off
    return {
        .safeArea = &AppleServices::getSafeAreaInsets,
        .orientation = &AppleOrientation::get,
        .lockOrientation = [orientation](Orientation value, std::function<void(SystemAnswer answer)> callback) { orientation->lock(value, std::move(callback)); },
        .statusBar = [statusBar](Window::StatusBar value) { statusBar->set(value); },
        .statusBarHeight = &AppleStatusBar::getHeight,
        .systemGestures = [gestures](Window::SystemGestures value) { gestures->set(value); },
        .fold = [fold] { return fold->get(); },
        .cutouts = [cutouts](std::vector<math::Rect2D>& value) { cutouts->get(value); }};
    // clang-format on
#else
    // clang-format off
    return {
        .safeArea = &AppleServices::getSafeAreaInsets,
        .orientation = [] { return Orientation::Landscape; },
        .lockOrientation = [](Orientation, std::function<void(SystemAnswer answer)> callback) { callback({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform does not turn, so it takes no lock of its orientation."}); },
        .statusBar = [](Window::StatusBar) {},
        .statusBarHeight = [] { return 0.0F; },
        .systemGestures = [](Window::SystemGestures) {},
        .fold = [] { return std::optional<Fold>(); },
#if TARGET_OS_OSX
        .cutouts = &AppleServices::getCutouts};
#else
        .cutouts = [](std::vector<math::Rect2D>& value) { value.clear(); }};
#endif
    // clang-format on
#endif
}

math::Insets AppleServices::getSafeAreaInsets() {
    const float scale = NativeWindow::getScale();
#if TARGET_OS_OSX
    // The camera housing of a notched display covers the top of its screen, which only a fullscreen window or a borderless window placed there reaches, and a fullscreen window that the system keeps below the housing does not.
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    NSScreen* screen = window.screen;
    if (screen == nil || screen.safeAreaInsets.top <= 0.0) {
        return {};
    }

    const NSRect content = [window contentRectForFrameRect:window.frame];
    const CGFloat covered = NSMaxY(content) - (NSMaxY(screen.frame) - screen.safeAreaInsets.top);
    return {.top = static_cast<float>(std::clamp<CGFloat>(covered, 0.0, NSHeight(content))) * scale};
#else
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window == nil) {
        return {};
    }

    UIEdgeInsets insets = window.safeAreaInsets;
    // The controls of a window of iPadOS sit in its top corner, so the safe area starts below them.
    if (@available(iOS 26.0, tvOS 26.0, visionOS 26.0, *)) {
        insets = [window edgeInsetsForLayoutRegion:[UIViewLayoutRegion safeAreaLayoutRegionWithCornerAdaptation:UIViewLayoutRegionAdaptivityAxisVertical]];
    }

    return {.left = static_cast<float>(insets.left) * scale, .top = static_cast<float>(insets.top) * scale, .right = static_cast<float>(insets.right) * scale, .bottom = static_cast<float>(insets.bottom) * scale};
#endif
}

#if TARGET_OS_OSX
// A notched Mac reports the areas beside the housing of its camera, which lies between them along the top of the screen, and a window that reaches the top of the screen has it over its content.
void AppleServices::getCutouts(std::vector<math::Rect2D>& cutouts) {
    cutouts.clear();
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    NSScreen* screen = window.screen;
    if (screen == nil || screen.safeAreaInsets.top <= 0.0) {
        return;
    }

    const NSRect left = screen.auxiliaryTopLeftArea;
    const NSRect right = screen.auxiliaryTopRightArea;
    const NSRect housing = NSMakeRect(NSMaxX(left), NSMaxY(screen.frame) - screen.safeAreaInsets.top, NSMinX(right) - NSMaxX(left), screen.safeAreaInsets.top);
    const NSRect content = [window contentRectForFrameRect:window.frame];
    const NSRect covered = NSIntersectionRect(housing, content);
    if (NSIsEmptyRect(covered)) {
        return;
    }

    const float scale = NativeWindow::getScale();
    const auto x = static_cast<float>(NSMinX(covered) - NSMinX(content));
    const auto y = static_cast<float>(NSMaxY(content) - NSMaxY(covered));
    cutouts.push_back({x * scale, y * scale, static_cast<float>(NSWidth(covered)) * scale, static_cast<float>(NSHeight(covered)) * scale});
}
#endif

// The parameters reach the handler with a VarnDataView of their own for every view, which the decode takes while the bridge still holds the views.
void AppleServices::dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView>) {
    AppleBridge::dispatch(call, method, paramsJson, buffers);
}

void AppleServices::postToFrameThread(std::function<void()> task) {
    dispatch_async(dispatch_get_main_queue(), ^{ BoundaryGuard::run("a task that the main queue runs", [&] { task(); }); });
}

std::unique_ptr<NativeVideoDecoder> AppleServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<AppleVideoDecoder>(std::move(file), path);
}

} // namespace haylen::platform
