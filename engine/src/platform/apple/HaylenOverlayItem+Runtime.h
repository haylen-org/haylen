#pragma once

#import "haylen/platform/apple/HaylenOverlayItem.h"

NS_ASSUME_NONNULL_BEGIN

@class HaylenOverlayLayer;

// What the overlay layer keeps for each view it places: the view, its placement, the key of its reservation, the constraints that place it and the layer that holds it.
@interface HaylenOverlayItem ()

#if TARGET_OS_OSX
@property(nonatomic) NSView* view;
#else
@property(nonatomic) UIView* view;
#endif
@property(nonatomic, copy) HaylenPlacement* placement;
@property(nonatomic, copy) NSString* key;
@property(nonatomic, copy) NSArray<NSLayoutConstraint*>* constraints;
@property(nonatomic, weak, nullable) HaylenOverlayLayer* layer;

#if TARGET_OS_OSX
- (instancetype)initWithView:(NSView*)view placement:(HaylenPlacement*)placement key:(NSString*)key;
#else
- (instancetype)initWithView:(UIView*)view placement:(HaylenPlacement*)placement key:(NSString*)key;
#endif

@end

NS_ASSUME_NONNULL_END
