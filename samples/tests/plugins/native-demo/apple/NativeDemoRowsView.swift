import Foundation

#if os(iOS) || os(visionOS)
import UIKit

// The view `rows` of the demo, a long list in a scroll view of UIKit, which shows only in the `layered` mode. Once a fling of a finger rests, the view sends the event `rested` with the way that the finger and the fling moved the list in heights of the view, and the seconds that it took from half to nine tenths of that way, which depend on no moment in which the finger lifted.
@MainActor
final class NativeDemoRowsView: NSObject, HaylenView, UIScrollViewDelegate {
    private static let rows = 400
    // The parts of the way whose times tell the pace of a fling, since the last pixels crawl for as long as the system lets them.
    private static let from = 0.5
    private static let to = 0.9

    private struct Sample {
        let time: TimeInterval
        let way: Double
    }

    private let request: HaylenViewRequest
    private let scroll = UIScrollView()
    private var samples: [Sample] = []
    // Where the list stood as the finger began to drag it.
    private var start: CGFloat = 0
    // Whether the finger lifted and the list went on by itself.
    private var flung = false

    private init(request: HaylenViewRequest) {
        self.request = request
        super.init()
        scroll.backgroundColor = .systemBackground
        scroll.contentInsetAdjustmentBehavior = .never
        scroll.delegate = self
        fill()
    }

    static func make(_ request: HaylenViewRequest) -> (any HaylenView)? {
        guard request.mode == "layered" else {
            request.fail("The view \"rows\" shows only in the layered mode, since the system scrolls it in the window.")
            return nil
        }
        return NativeDemoRowsView(request: request)
    }

    var view: UIView {
        scroll
    }

    private func fill() {
        let column = UIStackView()
        column.axis = .vertical
        column.spacing = 24
        column.translatesAutoresizingMaskIntoConstraints = false
        for index in 1...Self.rows {
            let label = UILabel()
            label.text = "System voyage \(index)"
            label.font = .preferredFont(forTextStyle: .body)
            column.addArrangedSubview(label)
        }
        scroll.addSubview(column)

        let content = scroll.contentLayoutGuide
        NSLayoutConstraint.activate([
            column.topAnchor.constraint(equalTo: content.topAnchor, constant: 16),
            column.bottomAnchor.constraint(equalTo: content.bottomAnchor, constant: -16),
            column.leadingAnchor.constraint(equalTo: content.leadingAnchor, constant: 16),
            column.trailingAnchor.constraint(equalTo: content.trailingAnchor, constant: -16),
            column.widthAnchor.constraint(equalTo: scroll.frameLayoutGuide.widthAnchor, constant: -32),
        ])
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
