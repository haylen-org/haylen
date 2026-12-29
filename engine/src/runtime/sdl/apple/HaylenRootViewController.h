#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>
#if TARGET_OS_TV
#import <GameController/GameController.h>
#endif

// The view controller that SDL makes the root of the window, which SDL declares inside its implementation, so the runtime declares it again to derive from it.
#if TARGET_OS_TV
@interface SDL_uikitviewcontroller : GCEventViewController
@end
#else
@interface SDL_uikitviewcontroller : UIViewController
@end
#endif

// The view controller of the window of the app, which names the element of the control that holds the focus of the GUI as the preferred focus of the window. Outside Mac Catalyst and tvOS it also follows every layout of the window and, on iPhones and iPads, answers UIKit with the status bar, the system gestures and the orientations that the app asks for. The runtime turns the view controller that SDL created into this class once the window opened, which adds no state to it.
@interface HaylenRootViewController : SDL_uikitviewcontroller
@end
#endif
