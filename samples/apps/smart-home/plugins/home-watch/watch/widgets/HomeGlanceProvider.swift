import WidgetKit

// Gives the system the entry of the glance that the watch app kept. The watch app asks for a new timeline whenever the glance changes, so the timeline holds one entry and never runs out.
struct HomeGlanceProvider: TimelineProvider {
    func placeholder(in context: Context) -> HomeGlanceEntry {
        HomeGlanceEntry(date: .now, glance: .sample)
    }

    func getSnapshot(in context: Context, completion: @escaping (HomeGlanceEntry) -> Void) {
        completion(HomeGlanceEntry(date: .now, glance: context.isPreview ? .sample : HomeGlance.kept()))
    }

    func getTimeline(in context: Context, completion: @escaping (Timeline<HomeGlanceEntry>) -> Void) {
        completion(Timeline(entries: [HomeGlanceEntry(date: .now, glance: HomeGlance.kept())], policy: .never))
    }
}
