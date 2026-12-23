import SwiftUI

// The watch app of Haylen Home, which lists the rooms of the home and turns their devices on and off through the app of the phone.
@main
struct HomeWatchApp: App {
    @State private var link = HomeWatchLink()
    @Environment(\.scenePhase) private var phase

    var body: some Scene {
        WindowGroup {
            HomeRoomsView(link: link)
        }
        .onChange(of: phase) {
            if phase == .active {
                link.refresh()
            }
        }
        .backgroundTask(.watchConnectivity) {
            await link.receivePending()
        }
    }
}
