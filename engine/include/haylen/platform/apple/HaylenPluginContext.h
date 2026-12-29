#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#import "haylen/platform/apple/HaylenAudioStream.h"
#import "haylen/platform/apple/HaylenAudioStreamOptions.h"
#import "haylen/platform/apple/HaylenBackgroundTask.h"
#import "haylen/platform/apple/HaylenConnection.h"
#import "haylen/platform/apple/HaylenCover.h"
#import "haylen/platform/apple/HaylenDisplay.h"
#import "haylen/platform/apple/HaylenEmitOptions.h"
#import "haylen/platform/apple/HaylenEngineHold.h"
#import "haylen/platform/apple/HaylenHandler.h"
#import "haylen/platform/apple/HaylenListener.h"
#import "haylen/platform/apple/HaylenOverlay.h"
#import "haylen/platform/apple/HaylenRequirements.h"
#import "haylen/platform/apple/HaylenScreen.h"
#import "haylen/platform/apple/HaylenVideoStream.h"
#import "haylen/platform/apple/HaylenVideoStreamOptions.h"
#import "haylen/platform/apple/HaylenViews.h"

NS_ASSUME_NONNULL_BEGIN

// What the runtime gives the native part of a plugin, once per plugin: its id, its parameters from `haylen.json` with the defaults of `plugin.json`, its overlay, its native views, the requirements it checks in the project of the app and the app's window. Methods, events, screens and streams take the id of the plugin in front of their names, so `addHandler("show")` answers `<id>.show`. Adding handlers and screens, emitting, covering, checking requirements and opening streams work from any thread, while the window, the view controller, the overlay and the native views belong to the main thread.
NS_SWIFT_SENDABLE
@interface HaylenPluginContext : NSObject

@property(nonatomic, readonly, copy) NSString* identifier NS_SWIFT_NAME(id);
@property(nonatomic, readonly, copy) NSDictionary<NSString*, id>* parameters;
@property(nonatomic, readonly) HaylenOverlay* overlay;
@property(nonatomic, readonly) HaylenRequirements* requirements;

// The native views of the plugin, which the `nativeView` nodes of the GUIs show.
@property(nonatomic, readonly) HaylenViews* views NS_SWIFT_UI_ACTOR;
#if TARGET_OS_OSX
@property(nonatomic, readonly, nullable) NSWindow* window NS_SWIFT_UI_ACTOR;
#else
// The window of the app, whose root view controller holds the ornaments that a plugin shows around the window on visionOS.
@property(nonatomic, readonly, nullable) UIWindow* window NS_SWIFT_UI_ACTOR;
// The topmost view controller that the window of the app presents, which is the root view controller while nothing is presented over the app.
@property(nonatomic, readonly, nullable) UIViewController* viewController NS_SWIFT_UI_ACTOR;
@property(nonatomic, readonly, nullable) UIWindowScene* windowScene NS_SWIFT_UI_ACTOR;
#endif

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Answers `<id>.<method>` with the handler until the connection ends or a later handler of the method replaces it.
- (HaylenConnection*)addHandler:(NSString*)method handler:(HaylenHandler)handler NS_SWIFT_NAME(addHandler(_:handler:));

// Opens the screen `<id>.<name>` that the app asks for with `handle:openScreenAsync(name, params, options)`, as `HaylenScreen` describes, until the connection ends or a later opener of the screen replaces it.
- (HaylenConnection*)addScreen:(NSString*)name opener:(HaylenScreenOpener)opener NS_SWIFT_NAME(addScreen(_:opener:));

// Opens the video stream `name` of the plugin, which the app draws through `handle:videoStream(name)`, or returns the stream that is open already. Returns `nil` and logs why for an empty name, a negative size or a stream that is open with another format.
- (nullable HaylenVideoStream*)openVideoStream:(NSString*)name options:(HaylenVideoStreamOptions*)options NS_SWIFT_NAME(openVideoStream(_:options:));

// Opens the audio stream `name` of the plugin, which the app plays through `handle:audioStream(name)`, or returns the stream that is open already. Returns `nil` and logs why for an empty name, a rate, channel count or capacity below 1, or a stream that is open with another rate, channel count or format.
- (nullable HaylenAudioStream*)openAudioStream:(NSString*)name options:(HaylenAudioStreamOptions*)options NS_SWIFT_NAME(openAudioStream(_:options:));

#if !TARGET_OS_OSX
// Keeps the engine of the process running for the reason, such as `car`, until the hold ends, also while no scene shows the window of the app, and starts the app without a window when no scene of its window started it yet, such as for the car display of CarPlay. The app reads the reason of the hold that started it with `haylen.launchReason()`. A hold never keeps the process, which the system ends whenever its rules say. Returns `nil` and logs why for an empty reason.
- (nullable HaylenEngineHold*)holdEngine:(NSString*)reason NS_SWIFT_NAME(holdEngine(_:));

// Starts the task `name` that the system woke the app for in the background, such as the identifier of a `BGTaskRequest`, with the seconds that the system gives it, and holds the engine for it, which starts the app without a window when none runs, so the app runs `source/background.lua` where it has it and hears `backgroundTaskStarted`. The block runs on the main thread once the app finished the task or its seconds passed, with `NO` for work that failed or ran too long, and tells the system, such as with `setTaskCompleted:` of the `BGTask`. Returns `nil` and logs why for an empty name or seconds that are not positive.
- (nullable HaylenBackgroundTask*)startBackgroundTask:(NSString*)name seconds:(double)seconds finish:(void (^)(BOOL succeeded))finish NS_SWIFT_NAME(startBackgroundTask(_:seconds:finish:));

// Adds the display `<id>.<name>` of the plugin with the title that people read, which shows the app over the whole view, such as the window of the car display of CarPlay, under the other subviews of the view. The engine lists it among its displays until the plugin removes it, also while the app starts again. Returns `nil` and logs why for an empty name or the name of a display that the plugin did not remove yet.
- (nullable HaylenDisplay*)addDisplay:(NSString*)name title:(NSString*)title view:(UIView*)view NS_SWIFT_NAME(addDisplay(_:title:view:)) NS_SWIFT_UI_ACTOR;
#endif

// Hears the event of the engine that scripts hear by the name, such as `appStarted`, `appBackground` or `appErrorRaised`, until the connection ends. The name takes no id of a plugin in front of it, and a name that no event of the engine or of its plugins takes is logged once the app started.
- (HaylenConnection*)on:(NSString*)event handler:(HaylenListener)handler NS_SWIFT_NAME(on(_:handler:));

// Sends the event `<id>.<event>` to the app as the options say. NSData values anywhere inside a payload cross as byte buffers and VarnDataView values as data views.
- (void)emit:(NSString*)event payload:(nullable id)payload options:(HaylenEmitOptions)options NS_SWIFT_NAME(emit(_:payload:options:));

// Covers the app for native UI of the plugin that shows over it, such as a full screen ad or a sign-in sheet, which halts and mutes the app until every cover ended. The cover ends with its `releaseCover`, when the plugin lets it go and when the window of the app goes away.
- (HaylenCover*)coverApp NS_WARN_UNUSED_RESULT;

@end

NS_ASSUME_NONNULL_END
