#if os(macOS)
import AppKit

// The share picker of AppKit, shown next to the middle of the view of the app, which tells whether the person picked a service to share with.
@MainActor
final class NativeDemoSharing: NSObject, NSSharingServicePickerDelegate {
    private var finished: ((Bool) -> Void)?
    private var picker: NSSharingServicePicker?

    static func share(_ items: [Any], from view: NSView) async -> Bool {
        let sharing = NativeDemoSharing()
        return await withCheckedContinuation { continuation in
            sharing.finished = { continuation.resume(returning: $0) }
            let picker = NSSharingServicePicker(items: items)
            picker.delegate = sharing
            sharing.picker = picker
            picker.show(relativeTo: NSRect(x: view.bounds.midX, y: view.bounds.midY, width: 1, height: 1), of: view, preferredEdge: .minY)
        }
    }

    nonisolated func sharingServicePicker(_ sharingServicePicker: NSSharingServicePicker, didChoose service: NSSharingService?) {
        let chosen = service != nil
        Task { @MainActor in
            self.finished?(chosen)
            self.finished = nil
            self.picker = nil
        }
    }
}
#endif
