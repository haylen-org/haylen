import CarPlay
import UIKit

// The library of the app on the car display of CarPlay. The folders at the root of the library become the tabs, each a list that the app fills, a folder opens a list of its items, and a song asks the app to play it and shows the Now Playing screen of the system. The app hands over the items of each folder when the plugin asks for them, which it does once for each folder, so a car that connects again shows them at once.
@MainActor
final class MusicCarLibrary: NSObject {
    static let shared = MusicCarLibrary()
    static let root = "root"

    var context: HaylenPluginContext?

    private var controller: CPInterfaceController?
    private var items: [String: [MusicCarItem]] = [:]
    private var waiting: [String: [([MusicCarItem]) -> Void]] = [:]
    // The lists that show the items of a folder, which follow the items that the app hands over again.
    private let lists = NSMapTable<NSString, CPListTemplate>.strongToWeakObjects()
    // The rows of songs with the ids of their items, which show the indicator of what plays.
    private let songs = NSMapTable<CPListItem, NSString>.weakToStrongObjects()
    private var playing = ""

    // CarPlay asks the app for its root template as soon as the car connects, so a list that waits for the library shows until the app hands the tabs over, such as while the app starts without the phone.
    func connect(_ interfaceController: CPInterfaceController) {
        controller = interfaceController
        let waitingList = CPListTemplate(title: Self.appName, sections: [])
        waitingList.emptyViewTitleVariants = ["Loading your music"]
        interfaceController.setRootTemplate(waitingList, animated: false, completion: nil)
        load(Self.root) { [weak self] tabs in
            self?.showTabs(tabs)
        }
    }

    func disconnect() {
        controller = nil
    }

    // Keeps the items of a folder, answers whoever waits for them and updates the lists that show them.
    func setItems(_ list: [MusicCarItem], of parent: String) {
        items[parent] = list
        if let template = lists.object(forKey: parent as NSString) {
            fill(template, with: list)
        }

        for answer in waiting.removeValue(forKey: parent) ?? [] {
            answer(list)
        }
    }

    // Shows the indicator of what plays on the row of its song, in every list that holds it.
    func markPlaying(_ item: String) {
        playing = item
        let rows = songs.keyEnumerator().allObjects.compactMap { $0 as? CPListItem }
        for row in rows {
            row.isPlaying = songs.object(forKey: row) as String? == item
        }
    }

    private func load(_ parent: String, answer: @escaping ([MusicCarItem]) -> Void) {
        if let known = items[parent] {
            answer(known)
            return
        }

        let asked = waiting[parent] != nil
        waiting[parent, default: []].append(answer)
        if !asked {
            context?.emit("browse", payload: ["parent": parent], options: [])
        }
    }

    // CarPlay shows a limited number of tabs, which the root of the library keeps within.
    private func showTabs(_ tabs: [MusicCarItem]) {
        let templates = tabs.prefix(CPTabBarTemplate.maximumTabCount).map { tab in
            let template = CPListTemplate(title: tab.title, sections: [])
            template.tabTitle = tab.title
            template.tabImage = tab.artwork
            template.emptyViewTitleVariants = ["Loading \(tab.title.lowercased())"]
            show(tab.id, in: template)
            return template
        }
        controller?.setRootTemplate(CPTabBarTemplate(templates: templates), animated: false, completion: nil)
    }

    private func show(_ parent: String, in template: CPListTemplate) {
        lists.setObject(template, forKey: parent as NSString)
        load(parent) { [weak self, weak template] list in
            if let self, let template {
                self.fill(template, with: list)
            }
        }
    }

    // A list holds at most the items that CarPlay allows in one list, which the car sets.
    private func fill(_ template: CPListTemplate, with list: [MusicCarItem]) {
        let rows = list.prefix(Int(CPListTemplate.maximumItemCount)).map(row(of:))
        template.updateSections([CPListSection(items: rows)])
    }

    private func row(of item: MusicCarItem) -> CPListItem {
        let row = CPListItem(text: item.title, detailText: item.subtitle.isEmpty ? nil : item.subtitle, image: item.artwork)
        if item.folder {
            row.accessoryType = .disclosureIndicator
        } else {
            row.playingIndicatorLocation = .trailing
            row.isPlaying = item.id == playing
            songs.setObject(item.id as NSString, forKey: row)
        }

        row.handler = { [weak self] _, completion in
            guard let self else {
                completion()
                return
            }
            if item.folder {
                self.open(item, completion: completion)
            } else {
                self.play(item, completion: completion)
            }
        }
        return row
    }

    // CarPlay shows a spinner on the row until the list of the folder arrives and the completion runs.
    private func open(_ folder: MusicCarItem, completion: @escaping () -> Void) {
        let template = CPListTemplate(title: folder.title, sections: [])
        load(folder.id) { [weak self] list in
            guard let self, let controller = self.controller else {
                completion()
                return
            }
            self.lists.setObject(template, forKey: folder.id as NSString)
            self.fill(template, with: list)
            controller.pushTemplate(template, animated: true) { _, _ in completion() }
        }
    }

    // The song plays through the app, and the Now Playing screen of the system shows what plays with its controls, which reach the app as commands.
    private func play(_ song: MusicCarItem, completion: @escaping () -> Void) {
        context?.emit("command", payload: ["command": "playItem", "item": song.id], options: [])
        guard let controller else {
            completion()
            return
        }

        let nowPlaying = CPNowPlayingTemplate.shared
        if controller.topTemplate === nowPlaying || controller.templates.contains(where: { $0 === nowPlaying }) {
            completion()
            return
        }
        controller.pushTemplate(nowPlaying, animated: true) { _, _ in completion() }
    }

    private static var appName: String {
        Bundle.main.object(forInfoDictionaryKey: "CFBundleDisplayName") as? String ?? Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? ""
    }
}
