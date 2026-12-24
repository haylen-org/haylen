#import "haylen/platform/apple/HaylenImmersiveLayer.h"

#include <stdexcept>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/xr/Runtime.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::Process;
using haylen::platform::apple::xr::Runtime;
using haylen::platform::apple::xr::Session;

@implementation HaylenImmersiveLayer

+ (void)runLayerRenderer:(cp_layer_renderer_t)renderer {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getCapabilities().get<Runtime>().attach(renderer); });
}

+ (void)followSpatialEvent:(uint64_t)identifier active:(BOOL)active handedness:(NSInteger)handedness hasRay:(BOOL)hasRay rayOrigin:(simd_float3)rayOrigin rayDirection:(simd_float3)rayDirection hasDevicePose:(BOOL)hasDevicePose devicePose:(simd_float4x4)devicePose {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        if (handedness < 0 || handedness > 2) {
            throw std::invalid_argument("The hand of a spatial event of an immersive space is 0 for none, 1 for the left and 2 for the right.");
        }

        Session::SpatialEvent event{.id = identifier, .active = active == YES, .handedness = static_cast<haylen::xr::SessionClient::Handedness>(handedness), .rayDirection = rayDirection};
        if (hasRay == YES) {
            event.rayOrigin = rayOrigin;
        }

        if (hasDevicePose == YES) {
            event.devicePose = devicePose;
        }

        Process::getCurrent().getCapabilities().get<Runtime>().receive(event);
    });
    // clang-format on
}

@end
