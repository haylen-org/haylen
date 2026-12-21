#pragma once

#import <Foundation/Foundation.h>

#import "haylen/platform/apple/HaylenOverlay.h"
#import "haylen/platform/apple/HaylenPlacement.h"

NS_ASSUME_NONNULL_BEGIN

// A view that the overlay places. Its bounds are its frame over the app in points from the top left corner, and removing it gives back the edge it reserved.
NS_SWIFT_UI_ACTOR
NS_SWIFT_NAME(HaylenOverlay.Item)
@interface HaylenOverlayItem : NSObject

@property(nonatomic, getter=isVisible) BOOL visible;
@property(nonatomic, readonly) CGRect bounds;

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

- (void)updatePlacement:(HaylenPlacement*)placement NS_SWIFT_NAME(update(_:));
- (void)remove;

@end

NS_ASSUME_NONNULL_END
