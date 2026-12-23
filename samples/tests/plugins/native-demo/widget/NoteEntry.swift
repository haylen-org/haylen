import WidgetKit

struct NoteEntry: TimelineEntry {
    let date: Date
    // The note of the app, or nil before the app wrote one.
    let note: String?
}
