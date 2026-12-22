#if os(visionOS) && (HAYLEN_XR_IMMERSIVE_VR || HAYLEN_XR_IMMERSIVE_AR)
import CompositorServices
import Spatial
import SwiftUI
import UIKit

// The immersive spaces of the engine on visionOS, which the windowed UIKit app opens as SwiftUI scenes for the immersive sessions of the engine: one with full immersion for `immersiveVr` and one mixed with the room for `immersiveAr`, each compiled in where `xr.modes` of `haylen.json` names its kind. Each space draws through a compositor layer, whose renderer and spatial events reach the runtime `compositorServices` of the engine through `HaylenImmersiveLayer`.
@objc(HaylenImmersiveSpace)
@MainActor
final class HaylenImmersiveSpace: NSObject, @MainActor UIHostingSceneDelegate {
    // The layer of a space draws two views into textures of their own, in half floats with a depth of 32-bit floats, and keeps the foveation of the compositor wherever the device has it.
    struct Configuration: CompositorLayerConfiguration {
        func makeConfiguration(capabilities: LayerRenderer.Capabilities, configuration: inout LayerRenderer.Configuration) {
            configuration.layout = .dedicated
            configuration.colorFormat = .rgba16Float
            configuration.depthFormat = .depth32Float
            configuration.isFoveationEnabled = capabilities.supportsFoveation
        }
    }

    // The ids of the spatial events that last, by the id that the engine knows each one by.
    private static var events: [SpatialEventCollection.Event.ID: UInt64] = [:]
    private static var nextEvent: UInt64 = 1

    @objc static var modes: [String] {
        var names: [String] = []
        #if HAYLEN_XR_IMMERSIVE_VR
        names.append("immersiveVr")
        #endif
        #if HAYLEN_XR_IMMERSIVE_AR
        names.append("immersiveAr")
        #endif
        return names
    }

    static var rootScene: some Scene {
        #if HAYLEN_XR_IMMERSIVE_VR
        ImmersiveSpace(id: "haylen.immersiveVr") {
            HaylenImmersiveSpace.makeLayer()
        }
        .immersionStyle(selection: .constant(FullImmersionStyle.full), in: .full)
        #endif
        #if HAYLEN_XR_IMMERSIVE_AR
        ImmersiveSpace(id: "haylen.immersiveAr") {
            HaylenImmersiveSpace.makeLayer()
        }
        .immersionStyle(selection: .constant(MixedImmersionStyle.mixed), in: .mixed)
        #endif
    }

    // Asks the system to open the space of an identifier, which calls `failure` with the reason why it did not.
    @objc(openSpace:failure:)
    static func openSpace(_ identifier: String, failure: @escaping (Error) -> Void) {
        guard let request = UISceneSessionActivationRequest(hostingDelegateClass: HaylenImmersiveSpace.self, id: identifier) else {
            failure(NSError(domain: "haylen", code: 1, userInfo: [NSLocalizedDescriptionKey: "The app holds no immersive space \(identifier)."]))
            return
        }

        UIApplication.shared.activateSceneSession(for: request) { error in
            failure(error)
        }
    }

    private static func makeLayer() -> some ImmersiveSpaceContent {
        CompositorLayer(configuration: Configuration()) { @MainActor renderer in
            renderer.onSpatialEvent = { events in
                HaylenImmersiveSpace.follow(events)
            }
            HaylenImmersiveLayer.run(renderer)
        }
    }

    private static func follow(_ collection: SpatialEventCollection) {
        for event in collection {
            let identifier = events[event.id] ?? nextEvent
            if identifier == nextEvent {
                events[event.id] = identifier
                nextEvent += 1
            }

            let active = event.phase == .active
            if !active {
                events[event.id] = nil
            }

            let handedness = event.chirality == .left ? 1 : event.chirality == .right ? 2 : 0
            let ray = event.selectionRay
            let origin = SIMD3<Float>(ray.map { SIMD3<Double>($0.origin.vector) } ?? .zero)
            let direction = SIMD3<Float>(ray.map { SIMD3<Double>($0.direction.vector) } ?? SIMD3<Double>(0, 0, -1))
            let pose = event.inputDevicePose
            let transform = pose.map { HaylenImmersiveSpace.toMatrix($0.pose3D) } ?? matrix_identity_float4x4
            HaylenImmersiveLayer.follow(identifier, active: active, handedness: handedness, hasRay: ray != nil, rayOrigin: origin, rayDirection: direction, hasDevicePose: pose != nil, devicePose: transform)
        }
    }

    private static func toMatrix(_ pose: Pose3D) -> simd_float4x4 {
        var matrix = simd_float4x4(simd_quatf(vector: SIMD4<Float>(pose.rotation.quaternion.vector)))
        matrix.columns.3 = SIMD4<Float>(SIMD3<Float>(pose.position.vector), 1)
        return matrix
    }
}
#endif
