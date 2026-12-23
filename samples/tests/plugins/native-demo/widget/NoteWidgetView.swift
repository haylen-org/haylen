import SwiftUI
import WidgetKit

struct NoteWidgetView: View {
    let entry: NoteEntry

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Label("Note", systemImage: "note.text")
                .font(.caption)
                .foregroundStyle(.secondary)
            Text(entry.note ?? "Open the app to write a note.")
                .font(.headline)
            Spacer(minLength: 0)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .leading)
        .containerBackground(.background, for: .widget)
    }
}
