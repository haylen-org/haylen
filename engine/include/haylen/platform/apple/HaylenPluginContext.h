#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#import "haylen/platform/apple/HaylenAudioStream.h"
#import "haylen/platform/apple/HaylenBackgroundTask.h"
#import "haylen/platform/apple/HaylenBridge.h"
#import "haylen/platform/apple/HaylenDisplay.h"
#import "haylen/platform/apple/HaylenEngineHold.h"
#import "haylen/platform/apple/HaylenOverlay.h"
#import "haylen/platform/apple/HaylenRequirements.h"
#import "haylen/platform/apple/HaylenScreen.h"
#import "haylen/platform/apple/HaylenVideoStream.h"

NS_ASSUME_NONNULL_BEGIN

// What the runtime gives the native part of a plugin, once per plugin: its id, its parameters from `haylen.json` with the defaults of `plugin.json`, its overlay, the requirements it checks in the project of the app and the app's window. Methods, events, screens and streams take the id of the plugin in front of their names, so `registerHandler:@"show"` answers `<id>.show`. Registering, emitting, covering, checking requirements and opening streams work from any thread, while the window, the view controller and the overlay belong to the main thread.
NS_SWIFT_SENDABLE
@interface HaylenPluginContext : NSObject

@property(nonatomic, readonly, copy) NSString* identifier;
@property(nonatomic, readonly, copy) NSDictionary<NSString*, id>* parameters;
@property(nonatomic, readonly) HaylenOverlay* overlay;
@property(nonatomic, readonly) HaylenRequirements* requirements;
#if TARGET_OS_OSX
@property(nonatomic, readonly, nullable) NSWindow* window NS_SWIFT_UI_ACTOR;
#else
// The topmost view controller that the window of the app presents, which is the root view controller while nothing is presented over the app.
@property(nonatomic, readonly, nullable) UIViewController* viewController NS_SWIFT_UI_ACTOR;
@property(nonatomic, readonly, nullable) UIWindowScene* windowScene NS_SWIFT_UI_ACTOR;
#endif

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

- (void)registerHandler:(NSString*)method handler:(HaylenHandler)handler;
- (void)registerCancellableHandler:(NSString*)method handler:(HaylenCancellableHandler)handler;

// Opens the screen `<id>.<name>` that the app asks for with `handle:openScreen(name, params, options)`, as `HaylenScreen` describes.
- (void)registerScreen:(NSString*)name handler:(HaylenScreenHandler)handler;

// Opens the video stream `name` of the plugin, which the app draws through `handle:videoStream(name)`, with its format and a size, 0 by 0 until the first frame, or returns the stream that is open already. Returns `nil` and logs why for an empty name, a negative size or a stream that is open with another format.
- (nullable HaylenVideoStream*)openVideoStream:(NSString*)name width:(NSInteger)width height:(NSInteger)height format:(HaylenVideoStreamFormat)format NS_SWIFT_NAME(openVideoStream(_:width:height:format:));

// Opens the audio stream `name` of the plugin, which the app plays through `handle:audioStream(name)`, with its sample rate, its channels, its format and room for `capacity` frames, or returns the stream that is open already. Returns `nil` and logs why for an empty name, a rate, channel count or capacity below 1, or a stream that is open with another rate, channel count or format.
- (nullable HaylenAudioStream*)openAudioStream:(NSString*)name sampleRate:(NSInteger)sampleRate channels:(NSInteger)channels format:(HaylenAudioStreamFormat)format capacity:(NSInteger)capacity NS_SWIFT_NAME(openAudioStream(_:sampleRate:channels:format:capacity:));

#if !TARGET_OS_OSX
// Keeps the engine of the process running for the reason, such as `car`, until the hold ends, also while no scene shows the window of the app, and starts the app without a window when no scene of its window started it yet, such as for the car display of CarPlay. The app reads the reason of the hold that started it with `haylen.launchReason()`. A hold never keeps the process, which the system ends whenever its rules say. Returns `nil` and logs why for an empty reason.
- (nullable HaylenEngineHold*)holdEngine:(NSString*)reason NS_SWIFT_NAME(holdEngine(_:));

// Starts the task `name` that the system woke the app for in the background, such as the identifier of a `BGTaskRequest`, with the seconds that the system gives it, and holds the engine for it, which starts the app without a window when none runs, so the app runs `source/background.lua` where it has it and hears `backgroundTaskStarted`. The block runs on the main thread once the app finished the task or its seconds passed, with `NO` for work that failed or ran too long, and tells the system, such as with `setTaskCompleted:` of the `BGTask`. Returns `nil` and logs why for an empty name or seconds that are not positive.
- (nullable HaylenBackgroundTask*)startBackgroundTask:(NSString*)name seconds:(double)seconds finish:(void (^)(BOOL succeeded))finish NS_SWIFT_NAME(startBackgroundTask(_:seconds:finish:));

// Adds the display `<id>.<name>` of the plugin with the title that people read, which shows the app over the whole view, such as the window of the car display of CarPlay, under the other subviews of the view. The engine lists it among its displays until the plugin removes it, also while the app starts again. Returns `nil` and logs why for an empty name or a name that a display of the plugin has.
- (nullable HaylenDisplay*)addDisplay:(NSString*)name title:(NSString*)title view:(UIView*)view NS_SWIFT_NAME(addDisplay(_:title:view:)) NS_SWIFT_UI_ACTOR;
#endif

// A retained event waits for the first listener of its name, such as the link that opened the app, which arrives before the app listens. The batched events of a name that arrive in one frame reach the app as one list in order, such as the readings of a sensor. NSData values anywhere inside a payload cross as byte buffers.
- (void)emit:(NSString*)event payload:(nullable id)payload;
- (void)emitRetained:(NSString*)event payload:(nullable id)payload;
- (void)emit:(NSString*)event payload:(nullable id)payload retain:(BOOL)retain batched:(BOOL)batched;

// Native UI that covers the app, such as a full screen ad or a sign-in sheet, covers it while it shows, which halts and mutes the app. Covers are counted, and the covers of a plugin end when the window of the app goes away.
- (void)coverApp;
- (void)uncoverApp;

@end

NS_ASSUME_NONNULL_END
