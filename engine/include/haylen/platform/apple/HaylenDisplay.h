#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

// The phase of the gesture that a pan or a scroll of a display belongs to.
typedef NS_ENUM(NSInteger, HaylenScrollPhase) {
    HaylenScrollPhaseNone,
    HaylenScrollPhaseBegan,
    HaylenScrollPhaseChanged,
    HaylenScrollPhaseEnded,
    HaylenScrollPhaseMomentum,
} NS_SWIFT_NAME(HaylenDisplay.ScrollPhase);

// A display that a plugin shows the app on, such as the car display of CarPlay, which the engine lists among its displays with the id `<plugin>.<name>` and the app opens an output on. The display draws into a view of its own that covers the view that the plugin hands it, and follows the size and the scale of that view. Its input reaches the input of the engine with the id of the display. Everything runs on the main thread.
NS_SWIFT_UI_ACTOR
@interface HaylenDisplay : NSObject

@property(nonatomic, readonly, copy) NSString* identifier NS_SWIFT_NAME(id);

// The part of the view that nothing covers, in its points, such as the map of a car display without the panels that the system draws over it. It is the whole view until the plugin sets it.
@property(nonatomic) CGRect workArea;

// Whether the display shows light or dark colors, such as the night mode of a car, or `UIUserInterfaceStyleUnspecified` where the plugin does not tell.
@property(nonatomic) UIUserInterfaceStyle appearance;

// Whether the display shows the app now. The output of the app hides while it is `NO`, and the app keeps running its frames while it is `YES`, also while the window of the app is in the background. A new display shows the app.
@property(nonatomic, getter=isForeground) BOOL foreground;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Hands the engine a pan or a scroll of the display, such as a pan of a map by a finger or a knob, in points with positive values for scrolling up and to the left, as the content follows a finger that moves down and to the right.
- (void)postScroll:(CGPoint)translation phase:(HaylenScrollPhase)phase NS_SWIFT_NAME(postScroll(_:phase:));

// Hands the engine a key of the display that went down or up, named as the scripts name keys, such as `up`, `left` or `enter`, which a knob or the buttons of a car press. Logs a name that is no key.
- (void)postKey:(NSString*)key pressed:(BOOL)pressed NS_SWIFT_NAME(postKey(_:pressed:));

// Removes the display and its view, which ends the output of the app on it.
- (void)remove;

@end

NS_ASSUME_NONNULL_END

#endif
