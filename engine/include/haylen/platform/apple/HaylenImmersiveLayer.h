#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_VISION

#import <CompositorServices/CompositorServices.h>
#import <Foundation/Foundation.h>
#import <simd/simd.h>

NS_ASSUME_NONNULL_BEGIN

// The immersive space of an app on visionOS, which the Swift scene `HaylenImmersiveSpace` of the Swift helpers of the SDK opens for an immersive session of the engine and hands the layer renderer of its compositor layer and the pinches and touches of the person. Everything runs on the main thread.
API_AVAILABLE(visionos(26.0)) NS_SWIFT_UI_ACTOR @interface HaylenImmersiveLayer : NSObject

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

// Hands the session that opened the space the layer renderer of its compositor layer, which the session draws its frames into.
+ (void)runLayerRenderer:(cp_layer_renderer_t)renderer NS_SWIFT_NAME(run(_:));

// Hands the session a spatial event of the space in its coordinates, in meters from the floor under the person as the space opened: its id while it lasts, whether the person still pinches or touches, the hand that acts, 0 for none, 1 for the left and 2 for the right, the ray that the eyes aimed the pinch along as it started, and the pose of the pinch or of the finger.
+ (void)followSpatialEvent:(uint64_t)identifier active:(BOOL)active handedness:(NSInteger)handedness hasRay:(BOOL)hasRay rayOrigin:(simd_float3)rayOrigin rayDirection:(simd_float3)rayDirection hasDevicePose:(BOOL)hasDevicePose devicePose:(simd_float4x4)devicePose NS_SWIFT_NAME(follow(_:active:handedness:hasRay:rayOrigin:rayDirection:hasDevicePose:devicePose:));

@end

NS_ASSUME_NONNULL_END

#endif
