#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

// The application and scene delegate of SDL, which SDL declares inside its implementation, so the runtime declares it again to derive from it.
@interface SDLUIKitSceneDelegate : NSObject <UIApplicationDelegate, UIWindowSceneDelegate>
@end

// The application and scene delegate that UIKit creates for the runtime on iOS, iPadOS, Mac Catalyst, tvOS and visionOS. It lets SDL run the app in the scene that holds its window, or without a window for a hold of the engine that a plugin makes before that scene connects, such as in the scene of the car display of CarPlay, whose window the scene that connects later takes, loads the native plugins while the app launches and hands every event of the app, its scene and its remote notifications to the plugins. Only the scene that holds the window of the app reaches SDL, while the windows of screens, the external displays and the scenes of the roles that plugins declare, such as the car display of CarPlay, connect with delegates of their own, and other windows of the app go away.
@interface HaylenSceneDelegate : SDLUIKitSceneDelegate

// Places the window that SDL opened as the app started: the scene of the window that started the app hands it to the plugins, a scene of the window that connected meanwhile takes it, and without one the app runs without a window for the hold that started it.
+ (void)placeWindow:(UIWindow*)window;

@end
#endif
