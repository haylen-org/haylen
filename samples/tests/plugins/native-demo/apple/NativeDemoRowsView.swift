import Foundation

#if os(iOS) || os(visionOS)
import UIKit

// The view `rows` of the demo, a long list in a scroll view of UIKit, which shows only in the `layered` mode. Once a fling of a finger rests, the view sends the event `rested` with the way it went in heights of the view and the seconds that the first nine tenths of that way took.
@MainActor
final class NativeDemoRowsView: NSObject, HaylenView, UIScrollViewDelegate {
    private static let rows = 400
    private static let part = 0.9

    private struct Sample {
        let time: TimeInterval
        let offset: CGFloat
    }

    private let request: HaylenViewRequest
    private let scroll = UIScrollView()
    private var samples: [Sample] = []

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
    }

    func scrollViewDidEndDragging(_ scrollView: UIScrollView, willDecelerate decelerate: Bool) {
        if decelerate {
            add(scrollView)
        }
    }

    func scrollViewDidScroll(_ scrollView: UIScrollView) {
        if !samples.isEmpty {
            add(scrollView)
        }
    }

    func scrollViewDidEndDecelerating(_ scrollView: UIScrollView) {
        guard let first = samples.first, let last = samples.last, scrollView.bounds.height > 0 else {
            return
        }
        let distance = abs(last.offset - first.offset)
        let reached = samples.first { abs($0.offset - first.offset) >= distance * Self.part } ?? last
        samples = []
        request.send("rested", data: ["heights": distance / scrollView.bounds.height, "seconds": reached.time - first.time])
    }

    private func add(_ scrollView: UIScrollView) {
        samples.append(Sample(time: CACurrentMediaTime(), offset: scrollView.contentOffset.y))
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
