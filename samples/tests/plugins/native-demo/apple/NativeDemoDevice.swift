import CoreLocation
import Foundation
import MapKit

#if os(macOS)
import AppKit
#else
import UIKit
#endif

// The device simulations of the demo on Apple platforms, which stand in for the SDKs of cameras, maps and sharing with the frameworks of the system alone: the camera into the video stream `camera` with photos as JPEG bytes, the microphone into the audio stream `microphone` with its level, the location of Core Location, a MapKit map over the app, the share sheet and other apps through their links. Apple TV has no camera, no microphone for apps and no share sheet, so those calls fail there with the code `unsupported`.
@MainActor
final class NativeDemoDevice: NSObject, CLLocationManagerDelegate {
    struct Empty: Codable {}

    struct Facing: Decodable {
        let facing: String?
    }

    struct CameraStarted: Encodable {
        let width: Int
        let height: Int
        let facing: String
        let language: String
    }

    struct MicrophoneStarted: Encodable {
        let sampleRate: Int
        let channels: Int
        let language: String
    }

    struct Place: Encodable {
        let latitude: Double
        let longitude: Double
        let accuracy: Double
        let language: String
    }

    struct MapRequest: Decodable {
        let anchor: String
        let latitude: Double
        let longitude: Double
    }

    struct MapShown: Encodable {
        let anchor: String
        let latitude: Double
        let longitude: Double
        let drawnWith: String
        let language: String
    }

    struct Share: Decodable {
        let text: String
        let url: String?
    }

    struct Shared: Encodable {
        let shared: Bool?
        let language: String
    }

    struct OpenApp: Decodable {
        let kind: String
    }

    struct Opened: Encodable {
        let opened: Bool
        let language: String
    }

    private nonisolated static let language = "Swift"

    private let context: HaylenPluginContext
    private let access: NativeDemoAccess
    private let locations = CLLocationManager()
    private var located: [CheckedContinuation<CLLocation, Error>] = []
    private var map: HaylenOverlay.Item?
    #if !os(tvOS)
    private var camera: NativeDemoCamera?
    private var microphone: NativeDemoMicrophone?
    #endif

    init(context: HaylenPluginContext, access: NativeDemoAccess) {
        self.context = context
        self.access = access
        super.init()
        locations.delegate = self
    }

    func register() {
        registerCamera()
        registerMicrophone()
        registerLocation()
        registerSharing()
    }

    // Ends what the app that stops left running.
    func stop() {
        #if !os(tvOS)
        camera?.stop()
        camera = nil
        microphone?.stop()
        microphone = nil
        #endif
        map?.remove()
        map = nil
    }

    private func registerCamera() {
        context.addHandler("startCamera") { [unowned self] (params: Facing) async throws -> CameraStarted in
            #if os(tvOS)
            throw HaylenFailure("Apple TV has no camera.", code: "unsupported")
            #else
            try await self.access.requireCapture(.video)
            // The person may answer after the app gave the call up, such as by stopping.
            try Task.checkCancellation()
            guard let stream = self.context.openVideoStream("camera", options: HaylenVideoStream.Options(format: .BGRA8, width: NativeDemoCamera.width, height: NativeDemoCamera.height)) else {
                throw HaylenFailure("The video stream \"camera\" did not open.", code: "streamFailed")
            }
            self.camera?.stop()
            let camera = try NativeDemoCamera(facing: params.facing, stream: stream)
            self.camera = camera
            return CameraStarted(width: NativeDemoCamera.width, height: NativeDemoCamera.height, facing: camera.facing, language: Self.language)
            #endif
        }

        context.addHandler("stopCamera") { [unowned self] (_: Empty) async throws -> Empty in
            #if !os(tvOS)
            self.camera?.stop()
            self.camera = nil
            #endif
            return Empty()
        }

        // The JPEG bytes cross as `Data` in the dictionary of the reply, since the helpers for Codable values carry JSON alone.
        context.addHandler("takePhoto") { [unowned self] _, reply in
            #if os(tvOS)
            reply(false, ["message": "Apple TV has no camera.", "code": "unsupported"])
            #else
            guard let camera = self.camera else {
                reply(false, ["message": "The camera is off. Call \"startCamera\" first.", "code": "cameraOff"])
                return nil
            }
            guard let photo = camera.photo() else {
                reply(false, ["message": "The camera has no frame yet.", "code": "noFrame"])
                return nil
            }
            reply(true, ["jpeg": photo.jpeg, "width": photo.width, "height": photo.height, "language": Self.language])
            #endif

            return nil
        }
    }

    private func registerMicrophone() {
        context.addHandler("startMicrophone") { [unowned self] (_: Empty) async throws -> MicrophoneStarted in
            #if os(tvOS)
            throw HaylenFailure("Apple TV gives apps no microphone.", code: "unsupported")
            #else
            try await self.access.requireCapture(.audio)
            // The person may answer after the app gave the call up, such as by stopping.
            try Task.checkCancellation()
            self.microphone?.stop()
            let context = self.context
            let microphone = try NativeDemoMicrophone(context: context) { level in
                context.emit("microphoneLevel", payload: ["level": level, "language": Self.language], options: [])
            }
            self.microphone = microphone
            return MicrophoneStarted(sampleRate: microphone.sampleRate, channels: 1, language: Self.language)
            #endif
        }

        context.addHandler("stopMicrophone") { [unowned self] (_: Empty) async throws -> Empty in
            #if !os(tvOS)
            self.microphone?.stop()
            self.microphone = nil
            #endif
            return Empty()
        }
    }

    // The location asks the person for the location while the app is in use, then asks for one fix of Core Location.
    private func registerLocation() {
        context.addHandler("location") { [unowned self] (_: Empty) async throws -> Place in
            try await self.access.requireLocation()
            let location = try await withCheckedThrowingContinuation { continuation in
                self.located.append(continuation)
                self.locations.requestLocation()
            }
            return Place(latitude: location.coordinate.latitude, longitude: location.coordinate.longitude, accuracy: location.horizontalAccuracy, language: Self.language)
        }

        context.addHandler("showMap") { [unowned self] (params: MapRequest) async throws -> MapShown in
            guard let anchor = ["top": HaylenPlacement.Anchor.top, "bottom": .bottom][params.anchor] else {
                throw HaylenFailure("The anchor of the map is \"top\" or \"bottom\", not \"\(params.anchor)\".", code: "invalidAnchor")
            }
            let placement = HaylenPlacement(anchor: anchor)
            placement.width = 360
            placement.height = 220
            placement.margin = 16
            let view = MKMapView()
            let center = CLLocationCoordinate2D(latitude: params.latitude, longitude: params.longitude)
            view.setRegion(MKCoordinateRegion(center: center, latitudinalMeters: 2000, longitudinalMeters: 2000), animated: false)
            let pin = MKPointAnnotation()
            pin.coordinate = center
            pin.title = "Native Demo"
            view.addAnnotation(pin)
            self.map?.remove()
            self.map = self.context.overlay.add(view, placement: placement)
            return MapShown(anchor: params.anchor, latitude: params.latitude, longitude: params.longitude, drawnWith: "MapKit", language: Self.language)
        }

        context.addHandler("removeMap") { [unowned self] (_: Empty) async throws -> Empty in
            self.map?.remove()
            self.map = nil
            return Empty()
        }
    }

    private func registerSharing() {
        context.addHandler("share") { [unowned self] (params: Share) async throws -> Shared in
            let items: [Any] = [params.text] + (params.url.flatMap { URL(string: $0) }.map { [$0] } ?? [])
            #if os(tvOS)
            throw HaylenFailure("Apple TV has no share sheet.", code: "unsupported")
            #elseif os(macOS)
            guard let view = self.context.window?.contentView else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let cover = self.context.coverApp()
            defer { cover.release() }
            return Shared(shared: await NativeDemoSharing.share(items, from: view), language: Self.language)
            #else
            guard let presenter = self.context.viewController else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let cover = self.context.coverApp()
            defer { cover.release() }
            let shared: Bool = await withCheckedContinuation { continuation in
                let sheet = UIActivityViewController(activityItems: items, applicationActivities: nil)
                sheet.completionWithItemsHandler = { _, completed, _, _ in
                    continuation.resume(returning: completed)
                }
                // An iPad and Mac Catalyst show the sheet as a popover, which needs a place to point at.
                sheet.popoverPresentationController?.sourceView = presenter.view
                sheet.popoverPresentationController?.sourceRect = CGRect(x: presenter.view.bounds.midX, y: presenter.view.bounds.midY, width: 0, height: 0)
                presenter.present(sheet, animated: true)
            }
            return Shared(shared: shared, language: Self.language)
            #endif
        }

        // The settings of the app, the maps of the system at a place and a new message of the mail app open through their links.
        context.addHandler("openApp") { (params: OpenApp) async throws -> Opened in
            #if os(macOS)
            let links = ["settings": "x-apple.systempreferences:", "maps": "maps://?ll=-22.9519,-43.2105", "mail": "mailto:demo@example.com?subject=Native%20Demo"]
            #else
            let links = ["settings": UIApplication.openSettingsURLString, "maps": "maps://?ll=-22.9519,-43.2105", "mail": "mailto:demo@example.com?subject=Native%20Demo"]
            #endif
            guard let link = links[params.kind], let url = URL(string: link) else {
                throw HaylenFailure("The app to open is \"settings\", \"maps\" or \"mail\", not \"\(params.kind)\".", code: "invalidApp")
            }
            #if os(macOS)
            return Opened(opened: NSWorkspace.shared.open(url), language: Self.language)
            #else
            return Opened(opened: await UIApplication.shared.open(url), language: Self.language)
            #endif
        }
    }

    nonisolated func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {
        guard let location = locations.last else {
            return
        }
        Task { @MainActor in
            self.finishLocation(.success(location))
        }
    }

    nonisolated func locationManager(_ manager: CLLocationManager, didFailWithError error: Error) {
        let failure = HaylenFailure("The location is unknown: \(error.localizedDescription)", code: "locationUnknown")
        Task { @MainActor in
            self.finishLocation(.failure(failure))
        }
    }

    private func finishLocation(_ result: Result<CLLocation, Error>) {
        let waiting = located
        located.removeAll()
        for continuation in waiting {
            continuation.resume(with: result)
        }
    }
}
