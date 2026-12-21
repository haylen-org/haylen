#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@class HaylenPlacement;

typedef NS_ENUM(NSInteger, HaylenPlacementAnchor) {
    HaylenPlacementAnchorTop,
    HaylenPlacementAnchorBottom,
    HaylenPlacementAnchorLeft,
    HaylenPlacementAnchorRight,
    HaylenPlacementAnchorTopLeft,
    HaylenPlacementAnchorTopRight,
    HaylenPlacementAnchorBottomLeft,
    HaylenPlacementAnchorBottomRight,
    HaylenPlacementAnchorCenter,
} NS_SWIFT_NAME(HaylenPlacement.Anchor);

// Where the overlay places a view: at its anchor, margin points away from the edges the anchor names, inside the safe area unless insideSafeArea is NO, and with the size of the view unless width or height are above zero. A view whose placement reserves takes the edge its anchor names while it is visible, so the UI of the app moves out of its way. A centered view reserves nothing. A new placement sits at the bottom inside the safe area and reserves nothing.
@interface HaylenPlacement : NSObject <NSCopying>

@property(nonatomic) HaylenPlacementAnchor anchor;
@property(nonatomic) CGFloat margin;
@property(nonatomic) BOOL insideSafeArea;
@property(nonatomic) BOOL reserve;
@property(nonatomic) CGFloat width;
@property(nonatomic) CGFloat height;

- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithAnchor:(HaylenPlacementAnchor)anchor;

@end

NS_ASSUME_NONNULL_END
