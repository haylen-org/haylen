import Foundation
import WidgetKit

// Reads the note from the folder of the app group that the Info.plist of the extension names, which the app reaches with `storage.shared`. The timeline asks the system to read the note again after a quarter of an hour.
struct NoteTimeline: TimelineProvider {
    static let groupKey = "NativeDemoAppGroup"
    static let file = "widget/note.txt"
    static let refresh: TimeInterval = 15 * 60

    func placeholder(in context: Context) -> NoteEntry {
        NoteEntry(date: .now, note: nil)
    }

    func getSnapshot(in context: Context, completion: @escaping (NoteEntry) -> Void) {
        completion(currentEntry())
    }

    func getTimeline(in context: Context, completion: @escaping (Timeline<NoteEntry>) -> Void) {
        let entry = currentEntry()
        completion(Timeline(entries: [entry], policy: .after(entry.date.addingTimeInterval(Self.refresh))))
    }

    private func currentEntry() -> NoteEntry {
        NoteEntry(date: .now, note: readNote())
    }

    private func readNote() -> String? {
        guard let group = Bundle.main.object(forInfoDictionaryKey: Self.groupKey) as? String,
              let folder = FileManager.default.containerURL(forSecurityApplicationGroupIdentifier: group) else {
            return nil
        }
        return try? String(contentsOf: folder.appendingPathComponent(Self.file), encoding: .utf8)
    }
}
