#import "runtime/sdl/apple/HaylenSceneDelegate.h"

#if !TARGET_OS_OSX
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/BackgroundAudio.hpp"
#import "runtime/apple/BackgroundTaskFrames.hpp"
#import "runtime/apple/DisplayFrames.hpp"
#import "runtime/apple/HaylenDisplaySceneDelegate.h"
#import "runtime/apple/HaylenScreenSceneDelegate.h"
#import "runtime/apple/Orientation.hpp"
#import "runtime/apple/Plugins.hpp"
#import "runtime/apple/Screens.hpp"
#include "runtime/sdl/Runtime.hpp"
#import "runtime/sdl/apple/Application.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#endif
using haylen::platform::BoundaryGuard;
using haylen::platform::Event;
using haylen::platform::NativeWindow;
using haylen::platform::Player;
using haylen::platform::Process;

@implementation HaylenSceneDelegate {
    // Whether the scene of this delegate holds the window of the app. UIKit creates a delegate for every scene besides the one of the application.
    BOOL holdsApp;

    // The connection of the scene, which the plugins hear once the window of the app is in it.
    UIScene* connectedScene;
    UISceneSession* connectedSession;
    UISceneConnectionOptions* connectionOptions;
}

// The plugins of the process run their platform phase and the native plugins load before launching ends, so their SDKs set up in time.
- (BOOL)application:(UIApplication*)application willFinishLaunchingWithOptions:(NSDictionary<UIApplicationLaunchOptionsKey, id>*)launchOptions {
    // clang-format off
    BoundaryGuard::run(__func__, [] {
        if (Player::launchProcess(haylen::core::Kernel::Phase::Platform)) {
            Process::getCurrent().getCapabilities().get<haylen::platform::apple::Plugins>().load();
        }
    });
    // clang-format on

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin application:application willFinishLaunchingWithOptions:launchOptions];
    }

    return YES;
}

- (BOOL)application:(UIApplication*)application didFinishLaunchingWithOptions:(NSDictionary<UIApplicationLaunchOptionsKey, id>*)launchOptions {
    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin application:application didFinishLaunchingWithOptions:launchOptions];
    }

    return YES;
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
// UIKit reads which questions the application delegate answers once, as the app launches, so the delegate answers this one from the start with the orientations that the Info.plist lists, those of `haylen.json` on an iPhone and every orientation on an iPad, and with those of the lock once the app locks the orientation.
- (UIInterfaceOrientationMask)application:(UIApplication*)application supportedInterfaceOrientationsForWindow:(UIWindow*)window {
    return BoundaryGuard::run(__func__, UIInterfaceOrientationMaskAll, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::Orientation>().getSupported(); });
}
#endif

// UIKit asks for the configuration of every scene by its role. The window of the app, the windows of screens and the scenes of external displays connect with the delegates of the engine, and the scenes of the roles that the plugins declare, such as the car display of CarPlay, with the classes of their plugin, so only the scene of the window of the app ever reaches SDL. The immersive spaces of visionOS connect with the SwiftUI scene of the engine that opens them. A role that neither declares connects a scene without a delegate, which the log reports.
- (UISceneConfiguration*)application:(UIApplication*)application configurationForConnectingSceneSession:(UISceneSession*)connectingSceneSession options:(UISceneConnectionOptions*)options {
    const UISceneSessionRole role = connectingSceneSession.role;
#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
    if ([role isEqualToString:UIWindowSceneSessionRoleExternalDisplayNonInteractive]) {
        UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:@"HaylenDisplay" sessionRole:role];
        configuration.delegateClass = HaylenDisplaySceneDelegate.class;
        return configuration;
    }
#endif
    if ([role isEqualToString:UIWindowSceneSessionRoleApplication]) {
        return [self configurationForWindowOfRole:role options:options];
    }
#if TARGET_OS_VISION
    // The immersive spaces of the engine connect with the SwiftUI scene that opens them for the immersive sessions of the app.
    const Class immersive = NSClassFromString(@"HaylenImmersiveSpace");
    if ([role isEqualToString:UISceneSessionRoleImmersiveSpaceApplication] && immersive != nil) {
        UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:@"HaylenImmersiveSpace" sessionRole:role];
        configuration.delegateClass = immersive;
        return configuration;
    }
#endif

    UISceneConfiguration* declared = BoundaryGuard::run(__func__, nil, [&] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::Plugins>().getScenes().configure(role); });
    if (declared != nil) {
        return declared;
    }

    BoundaryGuard::run(__func__, [&] { haylen::core::Log::error("The system connected a scene of the role \"{}\", which neither the engine nor a plugin of the app runs, so the scene stays empty. A plugin runs the scenes of a role with an \"apple.scene\" contribution in its \"plugin.json\".", role.UTF8String); });
    return [[UISceneConfiguration alloc] initWithName:nil sessionRole:role];
}

// A window of the app holds the app, unless the activity of a screen asks for it.
- (UISceneConfiguration*)configurationForWindowOfRole:(UISceneSessionRole)role options:(UISceneConnectionOptions*)options {
#if !TARGET_OS_TV
    for (NSUserActivity* activity in options.userActivities) {
        if ([activity.activityType isEqualToString:haylen::platform::apple::Screens::kWindowActivity]) {
            UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:@"HaylenScreen" sessionRole:role];
            configuration.delegateClass = HaylenScreenSceneDelegate.class;
            return configuration;
        }
    }
#endif
    UISceneConfiguration* configuration = [[UISceneConfiguration alloc] initWithName:@"Haylen" sessionRole:role];
    configuration.delegateClass = HaylenSceneDelegate.class;
    return configuration;
}

// Only the scenes of the role of the window of the app connect with this delegate, so a scene of another role, such as the car display of CarPlay that connects before the window, never becomes the window of the app. SDL starts the app while the first of them connects, unless a hold of the engine started it before, so the window of the app with the cover of the launch screen is in the first frame of the scene, and the plugins hear the connection once the window is in the scene. The app draws in one window, so a scene that connects while the window of the app has a scene, such as a second window that the person opens on an iPad, goes away at once. The window outlives a scene of the app that disconnected, such as the Mac Catalyst window that the person closed while the process goes on, and the window of an app that a hold started lies in no scene, so the next scene of the app takes the window over with the app as it was.
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)options {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    if (window.windowScene != nil) {
        [UIApplication.sharedApplication requestSceneSessionDestruction:session options:nil errorHandler:nil];
        return;
    }

    holdsApp = YES;
    connectedScene = scene;
    connectedSession = session;
    connectionOptions = options;

    const bool starts = BoundaryGuard::run(__func__, false, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::sdl::apple::Application>().takeStart(); });
    if (starts) {
        [super scene:scene willConnectToSession:session options:options];
        return;
    }

    // The app that a hold started opens its window in a moment, which then takes this scene.
    if (window == nil) {
        BoundaryGuard::run(__func__, [&] { Process::getCurrent().getCapabilities().get<haylen::platform::sdl::apple::Application>().awaitWindow(self); });
        return;
    }

    [self takeWindow:window];
}

+ (void)placeWindow:(UIWindow*)window {
    if (window.windowScene != nil) {
        [static_cast<HaylenSceneDelegate*>(window.windowScene.delegate) connectPlugins];
        return;
    }

    HaylenSceneDelegate* waiting = BoundaryGuard::run(__func__, static_cast<HaylenSceneDelegate*>(nil), [] { return Process::getCurrent().getCapabilities().get<haylen::platform::sdl::apple::Application>().takeWaitingScene(); });
    if (waiting != nil) {
        [waiting takeWindow:window];
        return;
    }

    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::sdl::apple::Application>().followScreen(); });
    BoundaryGuard::run(__func__, [] { Player::handleEvent({.type = Event::Type::WindowDetached}); });
    [self runInBackground];

    // Without a window nothing may pace the frames yet, so the app starts in a frame of its own once the runtime started, and runs `source/main.lua` there.
    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
      if (haylen::platform::sdl::Runtime* runtime = haylen::platform::sdl::Runtime::find()) {
          BoundaryGuard::run("the first frame of an app without a window", [&] { runtime->playBackgroundFrame(); });
      }
    });
    // clang-format on
}

// The window joins the app that runs, which hears that it has a window again.
- (void)takeWindow:(UIWindow*)window {
    window.windowScene = static_cast<UIWindowScene*>(connectedScene);
    [window makeKeyAndVisible];
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        haylen::platform::sdl::apple::Application& application = Process::getCurrent().getCapabilities().get<haylen::platform::sdl::apple::Application>();
        application.followScreen();
        application.coverContent(window.rootViewController.view);
    });
    // clang-format on
    [self connectPlugins];
    BoundaryGuard::run(__func__, [] { Player::handleEvent({.type = Event::Type::WindowAttached}); });
}

// UIKit hands the links, the user activities and the shortcut item that open the app only to the connection options, so the plugins then receive them as they would while the app runs.
- (void)connectPlugins {
    UIScene* scene = connectedScene;
    UISceneConnectionOptions* options = connectionOptions;
    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(@selector(scene:willConnectToSession:options:))) {
        [plugin scene:scene willConnectToSession:connectedSession options:options];
    }

    connectedScene = nil;
    connectedSession = nil;
    connectionOptions = nil;

    if (options.URLContexts.count > 0) {
        [self scene:scene openURLContexts:options.URLContexts];
    }

    for (NSUserActivity* activity in options.userActivities) {
        [self scene:scene continueUserActivity:activity];
    }
#if !TARGET_OS_TV
    if (options.shortcutItem != nil) {
        [self windowScene:static_cast<UIWindowScene*>(scene) performActionForShortcutItem:options.shortcutItem completionHandler:^(BOOL){}];
    }
#endif
}

// The app goes on without a window once the scene of its window disconnects. On a Mac the scene disconnects as the person closes the window, and UIKit keeps the process running without it, so the app quits there as a Mac app of one window does, hearing `appQuitRequested` first as the close button of macOS tells it, unless a hold of the engine keeps it.
- (void)sceneDidDisconnect:(UIScene*)scene {
    if (!holdsApp) {
        return;
    }

    // clang-format off
    BoundaryGuard::run(__func__, [] {
        haylen::platform::apple::Plugins& plugins = Process::getCurrent().getCapabilities().get<haylen::platform::apple::Plugins>();
        [plugins.getOverlay() detach];
        plugins.closeCovers();
        Process::getCurrent().getCapabilities().get<haylen::platform::sdl::apple::Application>().followScreen();
    });
    // clang-format on
#if TARGET_OS_MACCATALYST
    if (!Player::getKernel().getEngineHolds().isHeld()) {
        if (haylen::platform::sdl::Runtime* runtime = haylen::platform::sdl::Runtime::find()) {
            BoundaryGuard::run(__func__, [&] { runtime->requestQuit(); });
        }

        return;
    }
#endif
    BoundaryGuard::run(__func__, [] { Player::handleEvent({.type = Event::Type::WindowDetached}); });
}

// SDL turns the links that open the app into dropped files, which the engine does not read, so the scene delegate reports each link as `linkOpened`, and the plugins receive them in their delegate. A file of a type that the app declares comes as the `file` URL of the copy that UIKit puts in the folder `Documents/Inbox` of the app, which reaches the app as `fileOpened`.
- (void)scene:(UIScene*)scene openURLContexts:(NSSet<UIOpenURLContext*>*)URLContexts {
    for (UIOpenURLContext* context in URLContexts) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLink(context.URL.absoluteString.UTF8String); });
    }

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin scene:scene openURLContexts:URLContexts];
    }
}

// A universal link arrives as an activity that browses its web page.
- (void)scene:(UIScene*)scene continueUserActivity:(NSUserActivity*)userActivity {
    if ([userActivity.activityType isEqualToString:NSUserActivityTypeBrowsingWeb] && userActivity.webpageURL != nil) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLink(userActivity.webpageURL.absoluteString.UTF8String); });
    }

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin scene:scene continueUserActivity:userActivity];
    }
}

#if !TARGET_OS_TV
// The action counts as handled when any plugin handled it.
- (void)windowScene:(UIWindowScene*)windowScene performActionForShortcutItem:(UIApplicationShortcutItem*)shortcutItem completionHandler:(void (^)(BOOL))completionHandler {
    // clang-format off
    haylen::platform::apple::Plugins::join(_cmd, ^(NSUInteger handled) { completionHandler(handled != 0); }, ^(id<HaylenPlugin> plugin, haylen::platform::apple::Plugins::Answer answer) {
        [plugin windowScene:windowScene performActionForShortcutItem:shortcutItem completionHandler:^(BOOL succeeded) { answer(succeeded ? 1 : 0); }];
    });
    // clang-format on
}
#endif

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
// An iPhone that turns from one landscape to the other keeps the size of its window and its safe area, so UIKit lays nothing out again, while the cutout of the screen changes its side. The view controller of the window reads the regions of its view in the layout that this turn asks for.
- (void)windowScene:(UIWindowScene*)windowScene didUpdateEffectiveGeometry:(UIWindowSceneGeometry*)previousEffectiveGeometry API_AVAILABLE(ios(26.0)) {
    if (!holdsApp) {
        return;
    }

    [super windowScene:windowScene didUpdateEffectiveGeometry:previousEffectiveGeometry];

    if (windowScene.effectiveGeometry.interfaceOrientation != previousEffectiveGeometry.interfaceOrientation) {
        UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
        [window.rootViewController.view setNeedsLayout];
    }
}
#endif

- (void)sceneDidBecomeActive:(UIScene*)scene {
    if (!holdsApp) {
        return;
    }

    [super sceneDidBecomeActive:scene];

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin sceneDidBecomeActive:scene];
    }
}

- (void)sceneWillResignActive:(UIScene*)scene {
    if (!holdsApp) {
        return;
    }

    [super sceneWillResignActive:scene];

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin sceneWillResignActive:scene];
    }
}

- (void)sceneWillEnterForeground:(UIScene*)scene {
    if (!holdsApp) {
        return;
    }

    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::BackgroundAudio>().enterForeground(); });
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::BackgroundTaskFrames>().enterForeground(); });
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().setWindowHidden(false, nil); });
    [super sceneWillEnterForeground:scene];

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin sceneWillEnterForeground:scene];
    }
}

// The frames of an app go on in the background after the app heard that it went there, as `runInBackground` tells.
- (void)sceneDidEnterBackground:(UIScene*)scene {
    if (!holdsApp) {
        return;
    }

    [super sceneDidEnterBackground:scene];
    [HaylenSceneDelegate runInBackground];

    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin sceneDidEnterBackground:scene];
    }
}

// The frames of an app in the background, also one without a window, go on at the refreshes of a display of a plugin that shows it, or from a timer for an app that plays audio there or runs a background task of the system.
+ (void)runInBackground {
    // clang-format off
    BoundaryGuard::run(__func__, [] {
        Process::getCurrent().getCapabilities().get<haylen::platform::apple::DisplayFrames>().setWindowHidden(true, ^{
          if (haylen::platform::sdl::Runtime* runtime = haylen::platform::sdl::Runtime::find()) {
              BoundaryGuard::run("a frame of a display of a plugin", [&] { runtime->playBackgroundFrame(); });
          }
        });
    });
    // clang-format on
    // clang-format off
    BoundaryGuard::run(__func__, [] {
        Process::getCurrent().getCapabilities().get<haylen::platform::apple::BackgroundAudio>().enterBackground(^{
          if (haylen::platform::sdl::Runtime* runtime = haylen::platform::sdl::Runtime::find()) {
              BoundaryGuard::run("a frame in the background", [&] { runtime->playBackgroundFrame(); });
          }
        });
    });
    // clang-format on
    // clang-format off
    BoundaryGuard::run(__func__, [] {
        Process::getCurrent().getCapabilities().get<haylen::platform::apple::BackgroundTaskFrames>().enterBackground(^{
          if (haylen::platform::sdl::Runtime* runtime = haylen::platform::sdl::Runtime::find()) {
              BoundaryGuard::run("a frame of a background task", [&] { runtime->playBackgroundFrame(); });
          }
        });
    });
    // clang-format on
}

- (void)application:(UIApplication*)application didRegisterForRemoteNotificationsWithDeviceToken:(NSData*)deviceToken {
    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin application:application didRegisterForRemoteNotificationsWithDeviceToken:deviceToken];
    }
}

- (void)application:(UIApplication*)application didFailToRegisterForRemoteNotificationsWithError:(NSError*)error {
    for (id<HaylenPlugin> plugin in haylen::platform::apple::Plugins::answering(_cmd)) {
        [plugin application:application didFailToRegisterForRemoteNotificationsWithError:error];
    }
}

// UIKit warns about a delegate that receives the fetches of remote notifications in an app without the background mode for them, so the delegate takes those fetches only when the `Info.plist` of the app declares `remote-notification` in `UIBackgroundModes`.
- (BOOL)respondsToSelector:(SEL)selector {
    if (selector == @selector(application:didReceiveRemoteNotification:fetchCompletionHandler:)) {
        return HaylenSceneDelegate.fetchesRemoteNotifications;
    }

    return [super respondsToSelector:selector];
}

+ (BOOL)fetchesRemoteNotifications {
    static const BOOL declared = [[NSBundle.mainBundle objectForInfoDictionaryKey:@"UIBackgroundModes"] containsObject:@"remote-notification"];
    return declared;
}

// Each plugin answers with its result as a bit, and new data outweighs a failure, which outweighs no data.
- (void)application:(UIApplication*)application didReceiveRemoteNotification:(NSDictionary*)userInfo fetchCompletionHandler:(void (^)(UIBackgroundFetchResult))completionHandler {
    // clang-format off
    haylen::platform::apple::Plugins::Done done = ^(NSUInteger results) {
        if ((results & (1UL << UIBackgroundFetchResultNewData)) != 0) {
            completionHandler(UIBackgroundFetchResultNewData);
        } else if ((results & (1UL << UIBackgroundFetchResultFailed)) != 0) {
            completionHandler(UIBackgroundFetchResultFailed);
        } else {
            completionHandler(UIBackgroundFetchResultNoData);
        }
    };
    haylen::platform::apple::Plugins::join(_cmd, done, ^(id<HaylenPlugin> plugin, haylen::platform::apple::Plugins::Answer answer) {
        [plugin application:application didReceiveRemoteNotification:userInfo fetchCompletionHandler:^(UIBackgroundFetchResult result) { answer(1UL << result); }];
    });
    // clang-format on
}

- (void)application:(UIApplication*)application handleEventsForBackgroundURLSession:(NSString*)identifier completionHandler:(void (^)(void))completionHandler {
    // clang-format off
    haylen::platform::apple::Plugins::join(_cmd, ^(NSUInteger) { completionHandler(); }, ^(id<HaylenPlugin> plugin, haylen::platform::apple::Plugins::Answer answer) {
        [plugin application:application handleEventsForBackgroundURLSession:identifier completionHandler:^{ answer(0); }];
    });
    // clang-format on
}

@end
#endif
