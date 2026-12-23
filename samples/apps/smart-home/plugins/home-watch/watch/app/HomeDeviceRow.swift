import SwiftUI

// A device of a room: its symbol in the color of its kind, its name with what it does now and the switch that turns it on or off.
struct HomeDeviceRow: View {
    let room: HomeState.Room
    let device: HomeState.Device
    let link: HomeWatchLink

    var body: some View {
        Toggle(isOn: Binding(get: { device.on }, set: { link.turn(device, on: $0) })) {
            HStack(spacing: 8) {
                Image(systemName: symbol)
                    .foregroundStyle(device.on ? color : HomePalette.muted)
                    .frame(width: 24)
                VStack(alignment: .leading, spacing: 0) {
                    Text(device.name)
                    Text(waits ? "Asking the phone" : device.state)
                        .font(.footnote)
                        .foregroundStyle(HomePalette.muted)
                }
            }
        }
        .tint(color)
        .disabled(waits)
        .listItemTint(HomePalette.raised)
        .accessibilityLabel("\(room.name) \(device.name.lowercased())")
        .accessibilityIdentifier(device.id)
    }

    private var waits: Bool {
        link.isWaiting(for: device)
    }

    private var symbol: String {
        switch device.kind {
        case "blinds": "blinds.vertical.open"
        case "washer": "washer"
        default: "lightbulb"
        }
    }

    private var color: Color {
        switch device.kind {
        case "blinds": HomePalette.teal
        case "washer": HomePalette.coral
        default: HomePalette.orange
        }
    }
}
