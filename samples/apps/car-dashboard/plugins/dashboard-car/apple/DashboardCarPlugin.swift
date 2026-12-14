import Foundation

// Native part of the plugin `dashboard-car` on iOS, whose methods hand the car display of CarPlay the trips and the guidance of the app.
@objc(DashboardCarPlugin)
final class DashboardCarPlugin: NSObject, HaylenPlugin {
    func load(with context: HaylenPluginContext) {
        DashboardCarNavigator.shared.context = context

        context.register("setTrips") { (params: DashboardCarNavigator.Trips) async throws -> DashboardCarNavigator.Status in
            DashboardCarNavigator.shared.setTrips(params.trips)
            return DashboardCarNavigator.shared.status
        }
        context.register("startGuidance") { (params: DashboardCarNavigator.Guidance) async throws -> DashboardCarNavigator.Status in
            try DashboardCarNavigator.shared.start(params)
            return DashboardCarNavigator.shared.status
        }
        context.register("updateGuidance") { (params: DashboardCarNavigator.Progress) async throws -> DashboardCarNavigator.Status in
            DashboardCarNavigator.shared.update(params)
            return DashboardCarNavigator.shared.status
        }
        context.register("endGuidance") { (params: DashboardCarNavigator.Ending) async throws -> DashboardCarNavigator.Status in
            DashboardCarNavigator.shared.end(arrived: params.arrived)
            return DashboardCarNavigator.shared.status
        }
        // The images cross as bytes, which the Objective-C API of the context hands over as `Data` in its dictionaries, since the helpers for Codable values carry JSON alone.
        context.registerHandler("setButtonImages") { params, reply in
            do throws(HaylenFailure) {
                try DashboardCarNavigator.shared.setButtonImages(params)
                reply(true, ["connected": DashboardCarNavigator.shared.status.connected])
            } catch {
                reply(false, ["message": error.message, "code": error.code ?? "invalidParams"])
            }
        }
    }
}
