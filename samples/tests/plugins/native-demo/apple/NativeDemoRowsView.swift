import Foundation

#if os(iOS) || os(visionOS)
import UIKit

// The view `rows` of the demo, a long list in a table of UIKit, which makes only the rows on the screen and shows only in the `layered` mode. It has no ground of its own, so what the GUI draws behind it shows through, and it takes the color of its text from the parameter `textColor`. Once a fling of a finger rests, the view sends the event `rested` with the way that the finger and the fling moved the list in heights of the view, and the seconds that it took from half to nine tenths of that way, which depend on no moment in which the finger lifted.
@MainActor
final class NativeDemoRowsView: NSObject, HaylenView, UITableViewDataSource, UITableViewDelegate {
    private static let rows = 400
    private static let row = "row"
    private static let space: CGFloat = 24
    // The parts of the way whose times tell the pace of a fling, since the last pixels crawl for as long as the system lets them.
    private static let from = 0.5
    private static let to = 0.9

    private struct Sample {
        let time: TimeInterval
        let way: Double
    }

    private let request: HaylenViewRequest
    private let table = UITableView()
    private let textColor: UIColor
    private var samples: [Sample] = []
    // Where the list stood as the finger began to drag it.
    private var start: CGFloat = 0
    // Whether the finger lifted and the list went on by itself.
    private var flung = false

    private init(request: HaylenViewRequest) {
        self.request = request
        textColor = Self.color(request.params["textColor"] as? String)
        super.init()
        table.backgroundColor = .clear
        table.contentInsetAdjustmentBehavior = .never
        table.separatorStyle = .none
        table.allowsSelection = false
        table.rowHeight = (UIFont.preferredFont(forTextStyle: .body).lineHeight + Self.space).rounded(.up)
        table.register(UITableViewCell.self, forCellReuseIdentifier: Self.row)
        table.dataSource = self
        table.delegate = self
    }

    static func make(_ request: HaylenViewRequest) -> (any HaylenView)? {
        guard request.mode == "layered" else {
            request.fail("The view \"rows\" shows only in the layered mode, since the system scrolls it in the window.")
            return nil
        }
        return NativeDemoRowsView(request: request)
    }

    // The color of a text `#AARRGGBB`, which a color of the GUI writes, or the color of a label of the system without one.
    private static func color(_ text: String?) -> UIColor {
        guard let text, text.count == 9, let value = UInt32(text.dropFirst(), radix: 16) else {
            return .label
        }
        let part = { (shift: UInt32) in CGFloat((value >> shift) & 0xFF) / 255 }
        return UIColor(red: part(16), green: part(8), blue: part(0), alpha: part(24))
    }

    var view: UIView {
        table
    }

    func tableView(_ tableView: UITableView, numberOfRowsInSection section: Int) -> Int {
        Self.rows
    }

    func tableView(_ tableView: UITableView, cellForRowAt indexPath: IndexPath) -> UITableViewCell {
        let cell = tableView.dequeueReusableCell(withIdentifier: Self.row, for: indexPath)
        var content = cell.defaultContentConfiguration()
        content.text = "System voyage \(indexPath.row + 1)"
        content.textProperties.color = textColor
        content.directionalLayoutMargins = NSDirectionalEdgeInsets(top: 0, leading: 16, bottom: 0, trailing: 16)
        cell.contentConfiguration = content
        cell.backgroundConfiguration = .clear()
        return cell
    }

    func scrollViewWillBeginDragging(_ scrollView: UIScrollView) {
        samples = []
        start = scrollView.contentOffset.y
        flung = false
        add(scrollView)
    }

    func scrollViewDidEndDragging(_ scrollView: UIScrollView, willDecelerate decelerate: Bool) {
        flung = decelerate
    }

    func scrollViewDidScroll(_ scrollView: UIScrollView) {
        if !samples.isEmpty {
            add(scrollView)
        }
    }

    func scrollViewDidEndDecelerating(_ scrollView: UIScrollView) {
        guard flung, let distance = samples.last?.way, distance > 0, scrollView.bounds.height > 0 else {
            return
        }
        let seconds = reach(distance * Self.to) - reach(distance * Self.from)
        samples = []
        request.emit("rested", data: ["heights": distance / Double(scrollView.bounds.height), "seconds": seconds])
    }

    // The time at which the list reached a way, on the line between the two samples around it.
    private func reach(_ way: Double) -> TimeInterval {
        let index = samples.firstIndex { $0.way >= way } ?? samples.count - 1
        let before = samples[index - 1]
        let after = samples[index]
        return before.time + (after.time - before.time) * (way - before.way) / (after.way - before.way)
    }

    private func add(_ scrollView: UIScrollView) {
        samples.append(Sample(time: CACurrentMediaTime(), way: Double(abs(scrollView.contentOffset.y - start))))
    }
}
#else
// The view `rows` of the demo, which fails on the Mac and on Apple TV, where no finger flings a list.
@MainActor
enum NativeDemoRowsView {
    static func make(_ request: HaylenViewRequest) -> (any HaylenView)? {
        request.fail("No finger flings a list on this system, so the view \"rows\" shows only on iPhone, iPad, Mac Catalyst, Apple Vision Pro and Android.")
        return nil
    }
}
#endif
