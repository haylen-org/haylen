import SwiftUI
import WidgetKit

// The widget of the plugin on the Home Screen of an iPhone or an iPad, which shows the note that the app wrote into its app group.
@main
struct NoteWidget: Widget {
    var body: some WidgetConfiguration {
        StaticConfiguration(kind: "com.haylen.plugins.nativedemo.note", provider: NoteTimeline()) { entry in
            NoteWidgetView(entry: entry)
        }
        .configurationDisplayName("Note")
        .description("The note that the app wrote last.")
        .supportedFamilies([.systemSmall, .systemMedium])
    }
}
