import SwiftUI
import WidgetKit

// The complication in each of its places on the face: the lights that are on, with the scene and the doors where there is room for them.
struct HomeGlanceView: View {
    static let orange = Color(red: 1.0, green: 0.686, blue: 0.357)

    let entry: HomeGlanceEntry
    @Environment(\.widgetFamily) private var family

    var body: some View {
        content
            .containerBackground(.clear, for: .widget)
    }

    @ViewBuilder private var content: some View {
        if let glance = entry.glance {
            switch family {
            case .accessoryInline:
                Label("\(glance.lightsOn) lights on", systemImage: "lightbulb")
            case .accessoryRectangular:
                VStack(alignment: .leading) {
                    Label(glance.scene, systemImage: "house")
                        .font(.headline)
                        .widgetAccentable()
                    Text("\(glance.lightsOn) of \(glance.lights) lights on")
                    Text("\(glance.doorsLocked) of \(glance.doors) doors locked")
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            case .accessoryCorner:
                Image(systemName: "lightbulb")
                    .font(.title)
                    .widgetAccentable()
                    .widgetLabel("\(glance.lightsOn) lights on")
            default:
                Gauge(value: Double(glance.lightsOn), in: 0...Double(max(glance.lights, 1))) {
                    Image(systemName: "lightbulb")
                } currentValueLabel: {
                    Text("\(glance.lightsOn)")
                }
                .gaugeStyle(.accessoryCircular)
                .tint(HomeGlanceView.orange)
                .accessibilityLabel("\(glance.lightsOn) of \(glance.lights) lights on")
            }
        } else {
            Image(systemName: "house")
                .accessibilityLabel("Open Haylen Home")
        }
    }
}
