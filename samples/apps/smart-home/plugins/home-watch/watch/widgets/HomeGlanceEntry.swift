import WidgetKit

// What the complication shows at a moment, which has no glance until the phone sent the first one.
struct HomeGlanceEntry: TimelineEntry {
    let date: Date
    let glance: HomeGlance?
}
