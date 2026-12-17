import Foundation

// Native part of the plugin `rides-car` on iOS, whose methods hand the car display of CarPlay the trips and the guidance of the app.
@objc(RidesCarPlugin)
final class RidesCarPlugin: NSObject, HaylenPlugin {
    func load(with context: HaylenPluginContext) {
        RidesCarNavigator.shared.context = context

        context.register("setTrips") { (params: RidesCarNavigator.Trips) async throws -> RidesCarNavigator.Status in
            RidesCarNavigator.shared.setTrips(params.trips)
            return RidesCarNavigator.shared.status
        }
        context.register("startGuidance") { (params: RidesCarNavigator.Guidance) async throws -> RidesCarNavigator.Status in
            try RidesCarNavigator.shared.start(params)
            return RidesCarNavigator.shared.status
        }
        context.register("updateGuidance") { (params: RidesCarNavigator.Progress) async throws -> RidesCarNavigator.Status in
            RidesCarNavigator.shared.update(params)
            return RidesCarNavigator.shared.status
        }
        context.register("endGuidance") { (params: RidesCarNavigator.Ending) async throws -> RidesCarNavigator.Status in
            RidesCarNavigator.shared.end(arrived: params.arrived)
            return RidesCarNavigator.shared.status
        }
        // The images cross as bytes, which the Objective-C API of the context hands over as `Data` in its dictionaries, since the helpers for Codable values carry JSON alone.
        context.registerHandler("setButtonImages") { params, reply in
            do throws(HaylenFailure) {
                try RidesCarNavigator.shared.setButtonImages(params)
                reply(true, ["connected": RidesCarNavigator.shared.status.connected])
            } catch {
                reply(false, ["message": error.message, "code": error.code ?? "invalidParams"])
            }
        }
    }
}
