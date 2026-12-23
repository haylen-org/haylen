import SwiftUI
import WidgetKit

// The complication of Haylen Home, which also joins the Smart Stack of the watch.
@main
struct HomeGlanceWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "home-glance", provider: HomeGlanceProvider()) { entry in
            HomeGlanceView(entry: entry)
        }
        .configurationDisplayName("Haylen Home")
        .description("Shows the scene, the lights that are on and the doors that are locked.")
        .supportedFamilies([.accessoryCircular, .accessoryCorner, .accessoryInline, .accessoryRectangular])
    }
}
