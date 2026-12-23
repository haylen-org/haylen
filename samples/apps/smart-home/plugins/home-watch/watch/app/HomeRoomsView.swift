import SwiftUI

// The one screen of the watch app: the scene of the home and a section for each room with its devices.
struct HomeRoomsView: View {
    let link: HomeWatchLink

    var body: some View {
        NavigationStack {
            List {
                if let problem = link.problem {
                    Label(problem, systemImage: "iphone.slash")
                        .font(.footnote)
                        .foregroundStyle(HomePalette.orange)
                        .accessibilityIdentifier("problem")
                }
                if let home = link.home {
                    Label(home.scene, systemImage: "house")
                        .foregroundStyle(HomePalette.sky)
                        .accessibilityIdentifier("scene")
                    ForEach(home.rooms) { room in
                        Section(room.name) {
                            ForEach(room.devices) { device in
                                HomeDeviceRow(room: room, device: device, link: link)
                            }
                        }
                    }
                } else if link.problem == nil {
                    Text("Asking the phone for the state of the home")
                        .foregroundStyle(HomePalette.muted)
                }
            }
            .navigationTitle("Home")
        }
    }
}
