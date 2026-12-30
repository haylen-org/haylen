#import "runtime/apple/Services.hpp"

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <AVFoundation/AVFoundation.h>
#import <UIKit/UIKit.h>
#endif

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <span>
#include <string>
#include <utility>

#include "content/FolderStoreFiles.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "io/CompositePackage.hpp"
#include "platform/ClipboardService.hpp"
#include "platform/DesktopService.hpp"
#include "platform/DeviceScreenService.hpp"
#include "platform/GamepadsService.hpp"
#include "platform/MainThreadService.hpp"
#include "platform/NativeCallsService.hpp"
#include "platform/NativeHandlesService.hpp"
#include "platform/NoticesFolder.hpp"
#include "platform/OutputsService.hpp"
#include "platform/ScreensService.hpp"
#include "platform/SystemDisplaysService.hpp"
#include "platform/SystemService.hpp"
#include "platform/SystemVideoDecodersService.hpp"
#include "platform/TextInputService.hpp"
#include "runtime/AccessibilityService.hpp"
#include "runtime/CrashReportsService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/SharedContainerService.hpp"
#include "runtime/SystemFontsService.hpp"
#include "runtime/UserDataService.hpp"
#import "runtime/apple/Accessibility.hpp"
#import "runtime/apple/AccessibilitySettings.hpp"
#import "runtime/apple/AudioRoute.hpp"
#import "runtime/apple/AudioSession.hpp"
#import "runtime/apple/BackgroundAudio.hpp"
#import "runtime/apple/BackgroundTaskFrames.hpp"
#import "runtime/apple/Battery.hpp"
#import "runtime/apple/Bridge.hpp"
#import "runtime/apple/CatalystWindow.hpp"
#import "runtime/apple/Cutouts.hpp"
#import "runtime/apple/Desktop.hpp"
#import "runtime/apple/DisplayFrames.hpp"
#import "runtime/apple/Displays.hpp"
#import "runtime/apple/Fold.hpp"
#import "runtime/apple/Fonts.hpp"
#import "runtime/apple/Formatter.hpp"
#import "runtime/apple/Gamepads.hpp"
#import "runtime/apple/HaylenRequirements+Runtime.h"
#import "runtime/apple/Languages.hpp"
#import "runtime/apple/Memory.hpp"
#import "runtime/apple/NativeViews.hpp"
#import "runtime/apple/Network.hpp"
#import "runtime/apple/Orientation.hpp"
#import "runtime/apple/Plugins.hpp"
#import "runtime/apple/PowerSaving.hpp"
#import "runtime/apple/Screens.hpp"
#import "runtime/apple/StatusBar.hpp"
#import "runtime/apple/Strings.hpp"
#import "runtime/apple/System.hpp"
#import "runtime/apple/SystemGestures.hpp"
#import "runtime/apple/TextInput.hpp"
#import "runtime/apple/ThermalState.hpp"
#import "runtime/apple/TimeZone.hpp"
#import "runtime/apple/TurnScreen.hpp"
#import "runtime/apple/VideoDecoder.hpp"
#import "runtime/apple/WindowSize.hpp"
#import "runtime/apple/xr/Runtime.hpp"
#include "runtime/sdl/Clipboard.hpp"
#include "runtime/sdl/Layer.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/sdl/WindowService.hpp"
#import "runtime/sdl/apple/Application.hpp"
#import "runtime/sdl/apple/RawMouse.hpp"
#if !TARGET_OS_OSX
#include "haylen/core/Kernel.hpp"
#include "platform/BackgroundHoldsService.hpp"
#import "runtime/apple/BackgroundTime.hpp"
#import "runtime/apple/Gamepads.hpp"
#endif
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import "runtime/apple/Outputs.hpp"
#endif
#if !TARGET_OS_TV
#import "runtime/apple/Pasteboard.hpp"
#endif
#if TARGET_OS_IOS
#import "runtime/apple/Pointer.hpp"
#endif
#if !TARGET_OS_OSX
#import "runtime/apple/Splash.hpp"
#endif

namespace haylen::platform::apple {

// Only a Mac has a desktop of windows, which `Desktop` follows. AppKit repeats a held key, while UIKit apps read their hardware keyboard through GameController, which reports presses and releases alone.
void Services::provide(RuntimePlugin& runtime) {
    CrashReportsService::install(runtime);
    // clang-format off
    const auto system = std::make_shared<SystemService>(kName, &System::getInfo, [] { return TARGET_OS_TV == 0; }, [] { return TARGET_OS_OSX != 0; }, [] { return TARGET_OS_IOS != 0 && TARGET_OS_MACCATALYST == 0; });
    // clang-format on
    const auto userData = std::make_shared<UserDataService>(UserDataService::Functions{.directory = &Services::getUserDataDirectory, .cacheDirectory = &Services::getCacheFolder});
    const auto bridge = std::make_shared<Bridge>();
    const auto plugins = std::make_shared<Plugins>(bridge);
    runtime.addCapability(plugins);
    const auto accessibility = std::make_shared<Accessibility>();
    runtime.addCapability(accessibility);
    const auto nativeViews = std::make_shared<NativeViews>();
    runtime.addCapability(nativeViews);
    runtime.provide(port::Provision::of(nativeViews));
    const auto application = std::make_shared<platform::sdl::apple::Application>(accessibility, nativeViews, plugins);
    runtime.addCapability(application);
    runtime.addCapability(std::make_shared<sdl::Layer>(sdl::Layer{.parts = application->getRuntimeParts()}));
    const auto nativeCalls = std::make_shared<NativeCallsService>([plugins] { return plugins->getIds(); }, std::bind_front(&Bridge::dispatch, bridge), std::bind_front(&Bridge::cancel, bridge), std::bind_front(&Bridge::deliver, bridge), nullptr);
    const auto appleScreens = std::make_shared<Screens>();
    runtime.addCapability(appleScreens);
    const auto screens = std::make_shared<ScreensService>([appleScreens](const ScreenRequest& request) { appleScreens->open(request); }, [appleScreens](std::uint64_t id) { appleScreens->cancel(id); });
#if TARGET_OS_OSX
    const auto displays = std::make_shared<SystemDisplaysService>(&Desktop::getDisplays, &Desktop::getWindowDisplayId, &Desktop::getFrame);
#else
    // UIKit tells nothing of an external display whose scene it does not connect, so an iPhone or an iPad without `window.externalDisplays` of `haylen.json` cannot tell that one is there, and lists every display that it knows.
    const auto appleDisplays = std::make_shared<Displays>();
    runtime.addCapability(appleDisplays);
    runtime.addCapability(std::make_shared<DisplayFrames>());
    const auto displays = std::make_shared<SystemDisplaysService>([appleDisplays] { return appleDisplays->getDisplays(); }, [appleDisplays] { return appleDisplays->getWindowDisplayId(); }, &Services::getWindowFrame);
#endif
    const auto deviceScreen = std::make_shared<DeviceScreenService>(describeScreen(runtime));
    // The pasteboards of Apple platforms may ask the person before the app reads them, while the clipboard that an Apple TV keeps inside the app answers during the call.
#if TARGET_OS_TV
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &sdl::Clipboard::read});
#else
    const auto clipboard = std::make_shared<ClipboardService>(ClipboardService::Functions{.write = &sdl::Clipboard::write, .text = &sdl::Clipboard::getText, .read = &Pasteboard::read});
#endif
    runtime.provide(port::Provision::of(clipboard));
    const auto appleTextInput = std::make_shared<TextInput>();
#if TARGET_OS_TV
    runtime.addCapability(appleTextInput);
#endif
    runtime.provide(port::Provision::of(std::make_shared<TextInputService>([appleTextInput]() -> platform::TextInput& { return *appleTextInput; })));
    runtime.provide(port::Provision::of(deviceScreen));
    runtime.provide(port::Provision::of(system));
    runtime.provide(port::Provision::of(userData));
#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
    runtime.provide(port::Provision::of(std::make_shared<SharedContainerService>(&Services::getAppGroupFolder, &Services::getAppGroupAccess)));
#else
    runtime.provide(port::Provision::of(std::make_shared<SharedContainerService>(&Services::getAppGroupFolder)));
#endif
    runtime.provide(port::Provision::of(displays));
    runtime.provide(port::Provision::of(nativeCalls));
    runtime.provide(port::Provision::of(screens));
    const auto fonts = std::make_shared<Fonts>();
    runtime.provide(port::Provision::of(std::make_shared<SystemFontsService>([fonts](char32_t codePoint) { return fonts->find(codePoint); }, [fonts](const SystemFont& font) { return fonts->read(font); })));
    runtime.provide(port::Provision::of(std::make_shared<Formatter>()));
    runtime.provide(port::Provision::of(std::make_shared<SystemVideoDecodersService>(&Services::openVideo)));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<AccessibilityService>(
        [accessibility] { return accessibility->isTreeWanted(); },
        [accessibility](const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { accessibility->showTree(elements, changes); },
        [accessibility](std::string_view text, bool interrupt) { accessibility->announce(text, interrupt); },
        AccessibilityService::LiveRegions::Said,
#if TARGET_OS_OSX
        AccessibilityService::OutputTrees{
            .wanted = [accessibility](std::uint32_t output) { return accessibility->isOutputWanted(output); },
            .show = [accessibility](std::uint32_t output, const std::shared_ptr<const AccessibilityElements>& elements, const AccessibilityElements::Changes& changes) { accessibility->showOutput(output, elements, changes); }})));
#elif TARGET_OS_IOS
        AccessibilityService::OutputTrees{.mirrored = true})));
#else
        AccessibilityService::OutputTrees{})));
#endif
    // clang-format on
#if TARGET_OS_OSX
    runtime.provide(port::Provision::of(std::make_shared<GamepadsService>(GamepadsService::Functions{.poll = &sdl::Runtime::pollGamepads, .motion = &sdl::Runtime::setGamepadMotion, .rumble = &sdl::Runtime::rumbleGamepad})));
    // The relative moves of SDL on macOS keep the acceleration of the system, so GameController reports the raw movement of the mice.
    const auto rawMouse = std::make_shared<sdl::apple::RawMouse>();
    const auto window = std::make_shared<sdl::WindowService>(sdl::WindowService::Parts{.applyStyle = &Desktop::setStyle, .followRawMouse = [rawMouse](bool value) { rawMouse->follow(value); }});
    runtime.addCapability(window);
    runtime.provide(port::Provision::of(window));
    const auto appleDesktop = std::make_shared<Desktop>();
    // clang-format off
    const auto desktop = std::make_shared<DesktopService>(DesktopService::Functions{
        .style = [window](const WindowStyle& value) { window->setStyle(value); },
        .background = &Desktop::setBackground,
        .frame = &Desktop::setFrame,
        .passthrough = [appleDesktop](Window::Passthrough mode, std::span<const math::Polygon2D::Outline> regions) { appleDesktop->setPassthrough(mode, regions); },
        .drag = [appleDesktop] { appleDesktop->startDrag(); },
        .watch = [appleDesktop] { appleDesktop->watch(); },
        .update = [appleDesktop] { appleDesktop->update(); }});
    // clang-format on
    runtime.provide(port::Provision::of(desktop));
    runtime.provide(port::Provision::of(std::make_shared<OutputsService>(OutputsService::Functions{.open = &sdl::Runtime::openOutput, .close = &sdl::Runtime::closeOutput, .report = &sdl::Runtime::getOutputReport})));
#else
    // UIKit keeps a launch screen over the window until the app drew, and its apps never end themselves. Only an iPad, and an iPad app on a Mac, has a pointer that the app may lock, which UIKit settles once the scene of the app may keep it.
    const auto splash = std::make_shared<Splash>();
    runtime.addCapability(splash);
#if TARGET_OS_IOS
    const auto pointer = std::make_shared<Pointer>();
    sdl::WindowService::Parts parts{.refuseMouseMode = &Services::refuseMouseMode, .awaitMouseLock = [pointer](sdl::WindowService::Answer answer) { pointer->awaitLock(std::move(answer)); }, .refreshPointer = &Pointer::refreshStyle, .endSplashScreen = [splash](float seconds) { splash->end(seconds); }, .canQuit = false};
#else
    sdl::WindowService::Parts parts{.refuseMouseMode = &Services::refuseMouseMode, .endSplashScreen = [splash](float seconds) { splash->end(seconds); }, .canQuit = false};
#endif
    const auto window = std::make_shared<sdl::WindowService>(std::move(parts));
    runtime.addCapability(window);
    runtime.provide(port::Provision::of(window));
    // UIKit apps read their controllers through GameController, which reads the Siri Remote as a controller of its own while UIKit keeps its presses for the focus, and SDL reads them through GameController there too, so it would add nothing.
    const auto gamepads = std::make_shared<Gamepads>();
    runtime.addCapability(gamepads);
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<GamepadsService>(GamepadsService::Functions{
        .poll = [gamepads](std::span<input::GamepadState> states) { gamepads->poll(states); },
        .motion = [gamepads](input::GamepadMotion::Sensors sensors) { gamepads->setMotion(sensors); },
        .rumble = [gamepads](std::size_t slot, const Rumble& rumble) { gamepads->rumble(slot, rumble); }})));
    // clang-format on
    runtime.provide(port::Provision::of(std::make_shared<AudioSession>()));
    const auto backgroundAudio = std::make_shared<BackgroundAudio>();
    runtime.addCapability(backgroundAudio);
    runtime.provide(port::Provision::of(backgroundAudio));
    runtime.addCapability(std::make_shared<BackgroundTaskFrames>());
    // UIKit suspends an app soon after it goes to the background, so what the app started there, such as the writes of its storage, holds the time that UIKit gives it to finish.
    const auto backgroundTime = std::make_shared<BackgroundTime>();
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<BackgroundHoldsService>(BackgroundHoldsService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); },
        .begin = [backgroundTime](std::function<void()> expired) { return backgroundTime->begin(std::move(expired)); },
        .end = [backgroundTime] { backgroundTime->end(); },
        .post = &Services::postToFrameThread})));
    // clang-format on
#endif
    runtime.provide(port::Provision::of(std::make_shared<AudioRoute>()));
    runtime.provide(port::Provision::of(std::make_shared<NativeHandlesService>(&Services::getNativeHandles)));
    // clang-format off
    runtime.provide(port::Provision::of(std::make_shared<MainThreadService>(MainThreadService::Functions{
        .lifetimes = []() -> core::LifetimesService& { return Player::getKernel().getLifetimes(); },
        .dispatch = &Services::postToFrameThread,
        .post = &Services::postToFrameThread,
        .frameOnMain = true})));
    // clang-format on
#if TARGET_OS_VISION
    runtime.provide(port::Provision::of(std::make_shared<WindowSize>()));
    // The runtime of XR hears the compositor layers of the immersive spaces and the spatial events of the person, so the process keeps it, and the engine finds it as the runtime of XR of the platform from visionOS 26, whose scenes host the immersive spaces of the app.
    if (@available(visionOS 26.0, *)) {
        const auto xr = std::make_shared<xr::Runtime>();
        runtime.addCapability(xr);
        runtime.provide(port::Provision::of(std::make_shared<xr::Runtime::System>(xr)));
    }
#endif
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    // UIKit shows the outputs of iPhones and iPads in the scenes of their external displays, while Mac Catalyst, tvOS and visionOS show an app on the display of its window alone.
    const auto outputs = std::make_shared<Outputs>(appleDisplays, nativeViews);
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
        runtime.provide(port::Provision::of(std::make_shared<TurnScreen>()));
    }
#endif
    runtime.addObserver(std::make_unique<Network>());
    runtime.addObserver(std::make_unique<Battery>());
    runtime.addObserver(std::make_unique<PowerSaving>());
    runtime.addObserver(std::make_unique<ThermalState>());
    runtime.addObserver(std::make_unique<TimeZone>());
    runtime.addObserver(std::make_unique<AccessibilitySettings>());
    runtime.addObserver(std::make_unique<Languages>());
    runtime.addObserver(std::make_unique<Memory>());
    runtime.setPhases({.launch = &Services::launchPlatform, .end = {}});
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
// The surface of an output takes the samples and the vertical sync of the window of the app.
gpu::Surface Services::describeOutputSurface() {
    const sdl::Window& window = sdl::Runtime::find()->getWindow();
    return {.sampleCount = window.getSampleCount(), .vsync = window.isVsync()};
}
#endif

void Services::launchPlatform() {
#if !TARGET_OS_OSX
    [NSNotificationCenter.defaultCenter addObserverForName:AVAudioSessionMediaServicesWereResetNotification object:nil queue:nil usingBlock:^(NSNotification* notification) { BoundaryGuard::run(notification.name.UTF8String, [] { Player::postEvent({.type = Event::Type::AudioServicesReset}); }); }];
#endif
#if TARGET_OS_MACCATALYST
    CatalystWindow::observe();
#endif
}

std::shared_ptr<io::Package> Services::openBundledPackage() {
    // Bundles keep the package in their resources, and a plain executable keeps it next to itself, which is where the main bundle points too.
    NSString* resources = NSBundle.mainBundle.resourcePath;
    const std::filesystem::path folder = std::filesystem::path(resources.UTF8String) / "app";
    if (std::filesystem::is_directory(folder)) {
        std::shared_ptr<io::Package> files = io::Package::openFolder(folder);
#if TARGET_OS_OSX
        // The shards of the packs that a store installs on their own, such as the expansions of a desktop game, land in `packs` next to the app, outside its signed bundle.
        const std::filesystem::path packs = std::filesystem::path(NSBundle.mainBundle.bundlePath.UTF8String).parent_path() / "packs";
        if (std::filesystem::is_directory(packs)) {
            files = std::make_shared<io::CompositePackage>("app", std::vector<std::shared_ptr<const io::Package>>{files, io::Package::openFolder(packs)});
        }
#endif
        return content::BundledPackage::open(std::move(files), content::Bootstrap::find(), [](std::string_view identifier) { return std::make_unique<content::FolderStoreFiles>(getContentStoreDirectory(identifier)); });
    }

    return io::Package::open(folder.string() + ".zip");
}

// A plain executable, such as the player of the SDK, finds its notices as the desktops do.
std::shared_ptr<io::Package> Services::openNotices() {
    const std::filesystem::path folder = std::filesystem::path(NSBundle.mainBundle.resourcePath.UTF8String) / "licenses";
    return std::filesystem::is_directory(folder) ? io::Package::openFolder(folder) : NoticesFolder::open();
}

core::Engine::AppVariant Services::getAppVariant() {
    const bool clip = [NSBundle.mainBundle objectForInfoDictionaryKey:@"NSAppClip"] != nil;
    return clip ? core::Engine::AppVariant::AppClip : core::Engine::AppVariant::App;
}

std::filesystem::path Services::getUserDataDirectory(std::string_view identifier) {
#if TARGET_OS_TV
    // Apps on tvOS keep no permanent local files, so caches are the only writable place.
    const NSSearchPathDirectory directory = NSCachesDirectory;
#else
    const NSSearchPathDirectory directory = NSApplicationSupportDirectory;
#endif
    NSString* root = NSSearchPathForDirectoriesInDomains(directory, NSUserDomainMask, YES).firstObject;
    return std::filesystem::path(root.UTF8String) / std::string(identifier);
}

// The user data of tvOS lies among the caches too, so the name of this folder tells them apart.
std::filesystem::path Services::getCacheFolder(std::string_view identifier) {
    NSString* root = NSSearchPathForDirectoriesInDomains(NSCachesDirectory, NSUserDomainMask, YES).firstObject;
    return std::filesystem::path(root.UTF8String) / (std::string(identifier) + "-cache");
}

// The container of an application group belongs to the apps and the extensions whose entitlements list the group, and the system answers none for a group that the entitlements of the app leave out.
std::filesystem::path Services::getAppGroupFolder(std::string_view group) {
#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
    const SystemAnswer access = getAppGroupAccess(group);
    if (access.state == SystemAnswer::State::Unsupported) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, access.message);
    }
#endif

    NSString* name = Strings::toNSString(group);
    NSURL* container = [NSFileManager.defaultManager containerURLForSecurityApplicationGroupIdentifier:name];
    if (container == nil) {
        throw core::ContractError(HAYLEN_RESULT_DENIED, "The app group \"" + std::string(group) + "\" is not among the application groups of the entitlements of the app. List it in \"storage.appGroups\" of \"haylen.json\", which adds it to \"com.apple.security.application-groups\", and sign the app with a profile that holds the group.");
    }

#if TARGET_OS_TV
    // An Apple TV lets an app write only into the caches of the container, while a simulator lets it write everywhere.
    container = [container URLByAppendingPathComponent:@"Library/Caches" isDirectory:YES];
#endif
    return std::filesystem::path(container.fileSystemRepresentation);
}

#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
// A Mac answers the folder of every group, also to an app without the group, and then asks the person whether the app may read the data of other apps. So the entitlements of the app tell whether the group is its own, which a build that no team signs leaves out.
SystemAnswer Services::getAppGroupAccess(std::string_view group) {
    static constexpr std::string_view kEntitlement = "com.apple.security.application-groups";
    id groups = [HaylenRequirements valueOfEntitlement:Strings::toNSString(kEntitlement)];
    if ([groups isKindOfClass:NSArray.class] && [groups containsObject:Strings::toNSString(group)]) {
        return {.state = SystemAnswer::State::Granted};
    }

    SystemAnswer answer{.state = SystemAnswer::State::Unsupported, .message = "The app is signed without the app group \"" + std::string(group) + "\", which macOS allows only to an app that a development team signs. Name your team in \"platforms.apple.team\" of \"haylen.json\" and build the app again."};
    answer.missing.push_back({.kind = "entitlement", .name = std::string(kEntitlement), .file = "haylen.json", .snippet = R"({"platforms": {"apple": {"team": "<team id>"}}})"});
    return answer;
}
#endif

// Downloaded content comes back with a download, so it stays out of backups, and tvOS keeps it among the caches, which the system may clear.
std::filesystem::path Services::getContentStoreDirectory(std::string_view identifier) {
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
std::optional<std::string> Services::refuseMouseMode(Window::MouseMode value) {
#if TARGET_OS_IOS
    if (value != Window::MouseMode::Normal && !Pointer::isControllable()) {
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
math::Rect2D Services::getWindowFrame() {
    return {0.0F, 0.0F, NativeWindow::getFramebufferSize().x / NativeWindow::getScale(), NativeWindow::getFramebufferSize().y / NativeWindow::getScale()};
}
#endif

#if !TARGET_OS_OSX
// An app that keeps the first swipe at the edges of the screen for its controls keeps the buttons of its gamepads too.
void Services::setButtonGestures(Window::SystemGestures value) {
    Process::getCurrent().getCapabilities().get<Gamepads>().setSystemGestures(value != Window::SystemGestures::Deferred);
}
#endif

// Only iPhones and iPads turn their screen, show a status bar, take swipes at the edges of the screen and have a fold and cutouts, while the windows of Macs, Mac Catalyst apps, TVs and headsets count as landscape and do not turn. A Mac reports the housing of its camera, and every other Apple device has neither fold nor cutouts. No screen that the engine runs on among Apple devices is round or has an ambient mode that reaches apps.
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
DeviceScreenService::Functions Services::describeScreen(RuntimePlugin& runtime) {
    const auto orientation = std::make_shared<Orientation>();
    const auto statusBar = std::make_shared<StatusBar>();
    const auto gestures = std::make_shared<SystemGestures>();
    const auto fold = std::make_shared<Fold>();
    const auto cutouts = std::make_shared<Cutouts>();
    runtime.addCapability(orientation);
    runtime.addCapability(statusBar);
    runtime.addCapability(gestures);
    runtime.addCapability(fold);
    runtime.addCapability(cutouts);
    // clang-format off
    return {
        .safeArea = &Services::getSafeAreaInsets,
        .orientation = &Orientation::get,
        .lockOrientation = [orientation](platform::Orientation value, std::function<void(SystemAnswer answer)> callback) { orientation->lock(value, std::move(callback)); },
        .statusBar = [statusBar](Window::StatusBar value) { statusBar->set(value); },
        .statusBarHeight = &StatusBar::getHeight,
        .navigationBar = [](bool) {},
        .systemGestures = [gestures](Window::SystemGestures value) {
            gestures->set(value);
            Services::setButtonGestures(value);
        },
        .fold = [fold] { return fold->get(); },
        .cutouts = [cutouts](std::vector<math::Rect2D>& value) { cutouts->get(value); },
        .round = [] { return false; },
        .ambient = [] { return platform::Ambient{}; }};
    // clang-format on
}
#else
DeviceScreenService::Functions Services::describeScreen(RuntimePlugin&) {
    // clang-format off
    return {
        .safeArea = &Services::getSafeAreaInsets,
        .orientation = [] { return platform::Orientation::Landscape; },
        .lockOrientation = [](platform::Orientation, std::function<void(SystemAnswer answer)> callback) { callback({.state = SystemAnswer::State::Unsupported, .message = "The window of this platform does not turn, so it takes no lock of its orientation."}); },
        .statusBar = [](Window::StatusBar) {},
        .statusBarHeight = [] { return 0.0F; },
        .navigationBar = [](bool) {},
#if TARGET_OS_OSX
        .systemGestures = [](Window::SystemGestures) {},
#else
        .systemGestures = &Services::setButtonGestures,
#endif
        .fold = [] { return std::optional<platform::Fold>(); },
#if TARGET_OS_OSX
        .cutouts = &Services::getCutouts,
#else
        .cutouts = [](std::vector<math::Rect2D>& value) { value.clear(); },
#endif
        .round = [] { return false; },
        .ambient = [] { return platform::Ambient{}; }};
    // clang-format on
}
#endif

// The frames of every Apple platform run on the main thread, which owns the window and its views.
NativeHandlesClient::Handles Services::getNativeHandles() {
#if TARGET_OS_OSX
    NSWindow* window = (__bridge NSWindow*)NativeWindow::getHandle();
    if (window == nil) {
        return {.system = NativeHandlesClient::System::None, .frameOnMain = true};
    }

    return {.system = NativeHandlesClient::System::AppKit, .window = reinterpret_cast<std::uint64_t>((__bridge void*)window), .view = reinterpret_cast<std::uint64_t>((__bridge void*)window.contentView), .frameOnMain = true};
#else
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window == nil) {
        return {.system = NativeHandlesClient::System::None, .frameOnMain = true};
    }

    UIViewController* controller = window.rootViewController;
    return {.system = NativeHandlesClient::System::UiKit, .window = reinterpret_cast<std::uint64_t>((__bridge void*)window), .view = reinterpret_cast<std::uint64_t>((__bridge void*)controller.view), .viewController = reinterpret_cast<std::uint64_t>((__bridge void*)controller), .scene = reinterpret_cast<std::uint64_t>((__bridge void*)window.windowScene), .frameOnMain = true};
#endif
}

math::Insets Services::getSafeAreaInsets() {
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
void Services::getCutouts(std::vector<math::Rect2D>& cutouts) {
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

void Services::postToFrameThread(std::function<void()> task) {
    dispatch_async(dispatch_get_main_queue(), ^{ BoundaryGuard::run("a task that the main queue runs", [&] { task(); }); });
}

std::unique_ptr<NativeVideoDecoder> Services::openVideo(std::shared_ptr<io::PackageReader> file, std::string_view path) {
    return std::make_unique<VideoDecoder>(std::move(file), path);
}

} // namespace haylen::platform::apple
