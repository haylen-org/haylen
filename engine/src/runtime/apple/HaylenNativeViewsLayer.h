#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include <cstdint>

NS_ASSUME_NONNULL_BEGIN

@class HaylenNativeViewHost;

// The view over the content of the window that holds the hosts of the native views and the views of their overlays, in the order of their layers from the bottom, with coordinates in points from the top left of the window. It lets every touch and click through to the app where no view takes it, and keeps its children out of the elements that screen readers find in it, since each host joins the element of its node instead.
#if TARGET_OS_OSX
@interface HaylenNativeViewsLayer : NSView
#else
@interface HaylenNativeViewsLayer : UIView
#endif

// The view of the app under the native views, which takes the drags that a `cooperative` view hands over and the focus that a view gives back.
#if TARGET_OS_OSX
@property(nonatomic, readonly, weak, nullable) NSView* content;

- (void)attachToView:(NSView*)host;
#else
@property(nonatomic, readonly, weak, nullable) UIView* content;

- (void)attachToView:(UIView*)host;
#endif

// Whether the layer lies in the window of an output, whose render target takes every pixel of the window, while the layer of the window of the app takes the pixels of its drawable.
@property(nonatomic) BOOL output;

// The framebuffer pixels in a point of the window, which the frames of the views take.
- (CGFloat)pixelsPerPoint;

- (void)addHost:(HaylenNativeViewHost*)host;
- (void)removeHost:(HaylenNativeViewHost*)host;
- (nullable HaylenNativeViewHost*)findHost:(std::uint64_t)identifier;

// The hosts of the layer, in no order, as a copy, so the caller may remove them while it walks them.
- (NSArray<HaylenNativeViewHost*>*)allHosts;

// Places a host or the view of an overlay among the other children by its order, moving it only when the order changed.
#if TARGET_OS_OSX
- (void)placeChild:(NSView*)child order:(std::uint64_t)order;
- (void)removeChild:(NSView*)child;
#else
- (void)placeChild:(UIView*)child order:(std::uint64_t)order;
- (void)removeChild:(UIView*)child;
#endif

@end

NS_ASSUME_NONNULL_END
