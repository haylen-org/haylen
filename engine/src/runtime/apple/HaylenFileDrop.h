#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX && !TARGET_OS_TV
#import <UIKit/UIKit.h>

// Takes the files that the person drags from another app and drops on the view of the app, through UIKit, which hands each one over as a copy that lives only while it is read. The app gets copies of its own in the folder `dropped` of its temporary folder, those of one drop together. SDL reads no drags on these platforms, and a view of a plugin over the app that takes the drop keeps it.
@interface HaylenFileDrop : NSObject <UIDropInteractionDelegate>

// Lets files fall on the view, which holds its interaction, while the caller keeps this object, since UIKit holds the delegate of an interaction weakly.
- (void)attachToView:(UIView*)view;

@end
#endif
