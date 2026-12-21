#import "platform/apple/AppleServices.hpp"

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>
#endif

#include <algorithm>
#include <format>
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
#include "platform/SystemStateService.hpp"
#include "platform/TextInputService.hpp"
#include "platform/UserDataService.hpp"
#include "platform/VideoDecodersService.hpp"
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
#import "platform/apple/AppleNetwork.hpp"
#import "platform/apple/AppleOrientation.hpp"
#import "platform/apple/ApplePlugins.hpp"
#import "platform/apple/ApplePowerSaving.hpp"
#import "platform/apple/AppleScreens.hpp"
#import "platform/apple/AppleStatusBar.hpp"
#import "platform/apple/AppleStrings.hpp"
#import "platform/apple/AppleSystem.hpp"
#import "platform/apple/AppleSystemGestures.hpp"
#import "platform/apple/AppleTextInput.hpp"
#import "platform/apple/AppleThermalState.hpp"
#import "platform/apple/AppleTimeZone.hpp"
#import "platform/apple/AppleTurnScreen.hpp"
#import "platform/apple/AppleVideoDecoder.hpp"
#import "platform/apple/AppleWindowSize.hpp"
#import "platform/apple/CatalystWindow.hpp"
#import "platform/apple/HaylenAccessibilityView.h"
#include "platform/sdl/Clipboard.hpp"
#include "platform/sdl/Runtime.hpp"
#include "platform/sdl/WindowService.hpp"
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
    const auto nativeCalls = std::make_shared<NativeCallsService>(&ApplePlugins::getIds, &AppleServices::dispatch, &AppleBridge::cancel, &ApplePlugins::reportError);
    const auto screens = std::make_shared<ScreensService>(&AppleScreens::open, &AppleScreens::cancel);
    // UIKit tells nothing of an external display whose scene it does not connect, so an iPhone or an iPad without `window.externalDisplays` of `haylen.json` cannot tell that one is there, and lists every display that it knows.
    const auto displays = std::make_shared<SystemDisplaysService>(&AppleServices::getDisplays, &AppleServices::getWindowDisplayId, &AppleServices::getWindowFrame);
    const auto deviceScreen = std::make_shared<DeviceScreenService>(DeviceScreenService::Functions{.safeArea = &AppleServices::getSafeAreaInsets, .orientation = &AppleServices::getOrientation, .lockOrientation = &AppleServices::lockOrientation, .statusBar = &AppleServices::setStatusBar, .statusBarHeight = &AppleServices::getStatusBarHeight, .systemGestures = &AppleServices::setSystemGestures, .fold = &AppleServices::getFold, .cutouts = &AppleServices::getCutouts});
    // The pasteboards of Apple platforms may ask the person before the app reads them, while the clipboard that an Apple TV keeps inside the app answers during the call.
#if TARGET_OS_TV
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &sdl::Clipboard::read});
#else
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &ApplePasteboard::read});
#endif
    runtime.provide(port::Provision::of(clipboard));
    runtime.provide(port::Provision::of(std::make_shared<TextInputService>(&AppleTextInput::getShared)));
    runtime.provide(port::Provision::of(deviceScreen));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>(&AppleFonts::find, &AppleFonts::read)));
    runtime.provide(port::Provision::of(std::make_shared<VideoDecodersService>(&AppleServices::openVideo)));
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(&AppleServices::isTreeWanted, &AppleServices::showTree, &AppleServices::announce, AccessibilityService::LiveRegions::Said)));
#if TARGET_OS_OSX
    runtime.provide(port::Provision::of(std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &sdl::Runtime::pollGamepads, .motion = &sdl::Runtime::setGamepadMotion, .rumble = &sdl::Runtime::rumbleGamepad})));
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = &AppleDesktop::setStyle});
    runtime.provide(port::Provision::of(window));
    const auto desktop = std::make_shared<DesktopService>(DesktopService::Functions{.style = [window](const WindowStyle& value) { window->setStyle(value); }, .background = &AppleDesktop::setBackground, .frame = &AppleDesktop::setFrame, .passthrough = &AppleDesktop::setPassthrough, .drag = &AppleDesktop::startDrag, .watch = &AppleDesktop::watch, .update = &AppleDesktop::update, .nativeWindow = &AppleDesktop::getNativeWindow});
    runtime.provide(port::Provision::of(desktop));
    runtime.provide(port::Provision::of(std::make_shared<OutputsService>(OutputsService::Functions{.open = &sdl::Runtime::openOutput, .close = &sdl::Runtime::closeOutput, .report = &sdl::Runtime::getOutputReport})));
#else
    // UIKit keeps a launch screen over the window until the app drew, and its apps never end themselves. Only an iPad, and an iPad app on a Mac, has a pointer that the app may lock, which UIKit settles once the scene of the app may keep it.
#if TARGET_OS_IOS
    sdl::WindowService::Parts parts{.refuseMouseMode = &AppleServices::refuseMouseMode, .awaitMouseLock = &ApplePointer::awaitLock, .refreshPointer = &ApplePointer::refreshStyle, .endSplashScreen = &AppleSplash::end, .canQuit = false};
#else
    sdl::WindowService::Parts parts{.refuseMouseMode = &AppleServices::refuseMouseMode, .endSplashScreen = &AppleSplash::end, .canQuit = false};
#endif
    runtime.provide(port::Provision::of(std::make_shared<sdl::WindowService>(std::move(parts))));
    // UIKit apps read their controllers through GameController, which reads the Siri Remote as a controller of its own while UIKit keeps its presses for the focus, and SDL reads them through GameController there too, so it would add nothing.
    runtime.provide(port::Provision::of(std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &AppleGamepads::poll, .motion = &AppleGamepads::setMotion, .rumble = &AppleGamepads::rumble})));
    runtime.provide(port::Provision::of(std::make_shared<AppleBackgroundAudio>()));
    // UIKit suspends an app soon after it goes to the background, so what the app started there, such as the writes of its storage, holds the time that UIKit gives it to finish.
    runtime.provide(port::Provision::of(std::make_shared<BackgroundHoldsService>(BackgroundHoldsService::Functions{.lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); }, .begin = &AppleBackgroundTime::begin, .end = &AppleBackgroundTime::end, .post = &AppleServices::postToFrameThread})));
#endif
#if TARGET_OS_VISION
    runtime.provide(port::Provision::of(std::make_shared<AppleWindowSize>()));
#endif
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    // UIKit shows the outputs of iPhones and iPads in the scenes of their external displays, while Mac Catalyst, tvOS and visionOS show an app on the display of its window alone.
    runtime.provide(port::Provision::of(std::make_shared<OutputsService>(OutputsService::Functions{.open = &AppleServices::openOutput, .close = &AppleOutputs::close, .report = &AppleOutputs::getReport, .externalDisplays = &AppleOutputs::setAccessory})));

    // The system of an iPad turns and resizes the window of every app with the device and the person, whatever orientations the app takes, while an iPhone gives the window the orientations of the app.
    if (UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad) {
        runtime.provide(port::Provision::of(std::make_shared<AppleTurnScreen>()));
    }
#endif
    runtime.setPhases({.launch = &AppleServices::launchPlatform, .end = &AppleServices::endProcess});
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
// The surface of an output takes the samples and the vertical sync of the window of the app.
std::string AppleServices::openOutput(std::uint32_t number, std::string_view display, const Output::Options&) {
    const sdl::Window& window = sdl::Runtime::find()->getWindow();
    return AppleOutputs::open(number, display, {.sampleCount = window.getSampleCount(), .vsync = window.isVsync()});
}
#endif

void AppleServices::launchPlatform() {
    AppleNetwork::observe();
    AppleBattery::observe();
    ApplePowerSaving::observe();
    AppleThermalState::observe();
    AppleTimeZone::observe();
    AppleAccessibilitySettings::observe();
    AppleLanguages::observe();
#if TARGET_OS_OSX
    // AppKit sends apps no memory warnings, so the runtime follows the memory pressure of the system with its level.
    static dispatch_source_t pressure = dispatch_source_create(DISPATCH_SOURCE_TYPE_MEMORYPRESSURE, 0, DISPATCH_MEMORYPRESSURE_WARN | DISPATCH_MEMORYPRESSURE_CRITICAL, dispatch_get_main_queue());
    dispatch_source_set_event_handler(pressure, ^{ BoundaryGuard::run("DISPATCH_SOURCE_TYPE_MEMORYPRESSURE", [] { SystemStateService::reportMemoryWarning((dispatch_source_get_data(pressure) & DISPATCH_MEMORYPRESSURE_CRITICAL) != 0 ? Event::MemoryLevel::Critical : Event::MemoryLevel::Warning); }); });
    dispatch_resume(pressure);
#else
    // The memory warnings of UIKit tell no level.
    [NSNotificationCenter.defaultCenter addObserverForName:UIApplicationDidReceiveMemoryWarningNotification object:nil queue:nil usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { SystemStateService::reportMemoryWarning(Event::MemoryLevel::Warning); }); }];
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

math::Rect AppleServices::getWindowFrame() {
#if TARGET_OS_OSX
    return AppleDesktop::getFrame();
#else
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
#endif
}

std::vector<Display> AppleServices::getDisplays() {
#if TARGET_OS_OSX
    return AppleDesktop::getDisplays();
#else
    return AppleDisplays::getDisplays();
#endif
}

std::string AppleServices::getWindowDisplayId() {
#if TARGET_OS_OSX
    return AppleDesktop::getWindowDisplayId();
#else
    return AppleDisplays::getWindowDisplayId();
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

// Only iPhones and iPads turn their screen, while Macs, Mac Catalyst windows and TVs count as landscape.
Orientation AppleServices::getOrientation() {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    return AppleOrientation::get();
#else
    return Orientation::Landscape;
#endif
}

// The window of a Mac Catalyst app, of a TV and of a headset does not turn with the device.
void AppleServices::lockOrientation([[maybe_unused]] Orientation value, std::function<void(SystemAnswer answer)> callback) {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    AppleOrientation::lock(value, std::move(callback));
#else
    callback({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform does not turn, so it takes no lock of its orientation."});
#endif
}

// Only iPhones and iPads show a status bar, while Macs, Mac Catalyst windows and TVs have none over the app.
void AppleServices::setStatusBar([[maybe_unused]] Window::StatusBar value) {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    AppleStatusBar::set(value);
#endif
}

// Only iPhones and iPads take swipes at the edges of the screen and show a home indicator, while Macs, Mac Catalyst windows, TVs and Apple Vision Pro have neither.
void AppleServices::setSystemGestures([[maybe_unused]] Window::SystemGestures value) {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    AppleSystemGestures::set(value);
#endif
}

float AppleServices::getStatusBarHeight() {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    return AppleStatusBar::getHeight();
#else
    return 0.0F;
#endif
}

// A foldable iPhone reports its fold from iOS 27.1 on, and every other Apple device has none.
std::optional<Fold> AppleServices::getFold() {
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    return AppleFold::get();
#else
    return std::nullopt;
#endif
}

// A notched Mac reports the areas beside the housing of its camera, which lies between them along the top of the screen, and a window that reaches the top of the screen has it over its content. iPhones report the regions that elements of the screen occlude, which `AppleCutouts` follows.
void AppleServices::getCutouts(std::vector<math::Rect>& cutouts) {
    cutouts.clear();
#if TARGET_OS_OSX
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
#elif TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    AppleCutouts::get(cutouts);
#endif
}

// The parameters reach the handler with a VarnDataView of their own for every view, which the decode takes while the bridge still holds the views.
void AppleServices::dispatch(std::uint64_t call, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView>) {
    AppleBridge::dispatch(call, method, paramsJson, buffers);
}

bool AppleServices::isTreeWanted() noexcept {
    return HaylenAccessibilityView.shared.wanted;
}

void AppleServices::showTree(const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) {
    [HaylenAccessibilityView.shared updateElements:elements changes:changes];
}

void AppleServices::announce(std::string_view text, bool interrupt) {
    [HaylenAccessibilityView.shared announce:AppleStrings::toNSString(text) interrupt:interrupt];
}

void AppleServices::postToFrameThread(std::function<void()> task) {
    dispatch_async(dispatch_get_main_queue(), ^{ BoundaryGuard::run("a task that the main queue runs", [&] { task(); }); });
}

std::unique_ptr<NativeVideoDecoder> AppleServices::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<AppleVideoDecoder>(std::move(file), path);
}

} // namespace haylen::platform
