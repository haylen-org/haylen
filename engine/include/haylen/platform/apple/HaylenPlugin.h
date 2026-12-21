#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#import "haylen/platform/apple/HaylenOverlayItem.h"
#import "haylen/platform/apple/HaylenPlacement.h"
#import "haylen/platform/apple/HaylenPluginContext.h"

NS_ASSUME_NONNULL_BEGIN

// The native part of a plugin on Apple platforms. The runtime creates one instance of the class of every plugin that the bundled package lists for this platform with init, in load order, and starts it while the app launches, before launching ends, so SDKs can set up there. It then hands each plugin the events of the app and its scene on the main thread, and stops the plugins in the reverse order when the system tells the app that it terminates. Every method that takes a completion handler must call it once.
NS_SWIFT_UI_ACTOR
@protocol HaylenPlugin <NSObject>

- (void)startWithContext:(HaylenPluginContext*)context NS_SWIFT_NAME(start(with:));

@optional

// Runs once when the app terminates, which the system does not tell an app that it ends in the background.
- (void)stop;

#if TARGET_OS_OSX
- (void)applicationWillFinishLaunching:(NSNotification*)notification;
- (void)applicationDidFinishLaunching:(NSNotification*)notification;
- (void)application:(NSApplication*)application openURLs:(NSArray<NSURL*>*)urls;
- (void)application:(NSApplication*)application didRegisterForRemoteNotificationsWithDeviceToken:(NSData*)deviceToken;
- (void)application:(NSApplication*)application didFailToRegisterForRemoteNotificationsWithError:(NSError*)error;
- (void)application:(NSApplication*)application didReceiveRemoteNotification:(NSDictionary<NSString*, id>*)userInfo;
#else
- (void)application:(UIApplication*)application willFinishLaunchingWithOptions:(nullable NSDictionary<UIApplicationLaunchOptionsKey, id>*)launchOptions;
- (void)application:(UIApplication*)application didFinishLaunchingWithOptions:(nullable NSDictionary<UIApplicationLaunchOptionsKey, id>*)launchOptions;

// The runtime hands the links, the user activities and the shortcut item that open the app to the methods that receive them while it runs, right after this one.
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)connectionOptions;
- (void)scene:(UIScene*)scene openURLContexts:(NSSet<UIOpenURLContext*>*)URLContexts;
- (void)scene:(UIScene*)scene continueUserActivity:(NSUserActivity*)userActivity;
- (void)windowScene:(UIWindowScene*)windowScene performActionForShortcutItem:(UIApplicationShortcutItem*)shortcutItem completionHandler:(void (^)(BOOL succeeded))completionHandler API_UNAVAILABLE(tvos);
- (void)sceneDidBecomeActive:(UIScene*)scene;
- (void)sceneWillResignActive:(UIScene*)scene;
- (void)sceneWillEnterForeground:(UIScene*)scene;
- (void)sceneDidEnterBackground:(UIScene*)scene;

- (void)application:(UIApplication*)application didRegisterForRemoteNotificationsWithDeviceToken:(NSData*)deviceToken;
- (void)application:(UIApplication*)application didFailToRegisterForRemoteNotificationsWithError:(NSError*)error;
- (void)application:(UIApplication*)application didReceiveRemoteNotification:(NSDictionary*)userInfo fetchCompletionHandler:(void (^)(UIBackgroundFetchResult result))completionHandler;
- (void)application:(UIApplication*)application handleEventsForBackgroundURLSession:(NSString*)identifier completionHandler:(void (^)(void))completionHandler;
#endif

// Receives every error that stops the app, the one its error screen shows, as {message, file, line, traceback, frames} with frames of {source, line, function, kind}.
- (void)appDidFailWithError:(NSDictionary<NSString*, id>*)error NS_SWIFT_NAME(appDidFail(with:));

@end

NS_ASSUME_NONNULL_END
