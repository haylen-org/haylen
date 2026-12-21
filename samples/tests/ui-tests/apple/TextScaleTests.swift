import XCTest

#if os(iOS)
import UIKit

// GUI-040: the text of the UI takes the sizes that iOS gives text of each text style at every content size, which grows each style by a table of its own, up to the largest size of accessibility. The test project measures the lines of its labels and prints the size each one draws at, and the test compares each size with the size that UIKit gives text of that size in the text style of its family.
final class TextScaleTests: TestProjectCase {
    // A size of the line of the check: its family, the size it draws at, the size that one pixel of its line stands for and the size that iOS gives text of its size in the text style of the family.
    struct Measure {
        let family: String
        let drawn: Double
        let pixel: Double
        let system: Double
    }

    // The content size categories of the test by the names of "xcrun simctl ui": the smallest, the default, the largest of the standard sizes and the largest of the sizes of accessibility.
    static let sizes: [(name: String, category: UIContentSizeCategory)] = [
        ("extra-small", .extraSmall),
        ("large", .large),
        ("extra-extra-extra-large", .extraExtraExtraLarge),
        ("accessibility-extra-extra-extra-large", .accessibilityExtraExtraExtraLarge),
    ]
    // The text style that the engine scales each family of the line by.
    static let styles: [String: UIFont.TextStyle] = ["body": .body, "title": .title3, "caption": .caption1]
    // A size of the line of the check, such as "title of 22.00 points draws at 25.30 points within 0.33 points", where the last size is what one pixel of the line of the label stands for.
    static let measure = /(\w+) of ([0-9.]+) points draws at ([0-9.]+) points within ([0-9.]+) points/
    // How far a size may lie from the size of the system, as a share of it, besides the size that one pixel of the line stands for.
    static let tolerance = 0.01
    // The display scale of the traits that the test reads the metrics of the text styles with.
    static let metricsDisplayScale = 1000.0
    static let textCheck = "The text follows the text size of the system"

    override var code: String {
        "GUI-040"
    }

    func testTheTextOfTheUiTakesTheSizesOfTheSystem() throws {
        for size in Self.sizes {
            try setContentSize(size.name)
            var line = ""
            waitUntil("At the content size \"\(size.name)\" the check reads \"\(line)\", where iOS draws \(describe(measures(of: line, at: size.category))).") {
                let card = check(Self.textCheck)
                line = card.exists ? card.label : ""
                return line.hasPrefix("Pass: ") && matchesSystem(measures(of: line, at: size.category))
            }
            try saveScreenshot("text-scale-\(size.name)")
        }
    }

    // The size that UIKit gives text of a size in a text style at a content size, which the metrics of the style scale for that content size, as every custom size of an app takes. The font that "scaledFont(for:)" makes rounds its size to whole points even at the default content size, and the value that the metrics scale rounds to the pixels of the display scale of the traits, a third of a point on the simulator, so the test reads the metrics at a display scale whose pixels lie far below the pixel of the line.
    func systemSize(_ points: Double, style: UIFont.TextStyle, at category: UIContentSizeCategory) -> Double {
        let traits = UITraitCollection(traitsFrom: [UITraitCollection(preferredContentSizeCategory: category), UITraitCollection(displayScale: Self.metricsDisplayScale)])
        return UIFontMetrics(forTextStyle: style).scaledValue(for: points, compatibleWith: traits)
    }

    // The sizes of the line of the families that the test knows, each with the size of iOS for its size of the theme.
    func measures(of line: String, at category: UIContentSizeCategory) -> [Measure] {
        var measures: [Measure] = []
        for match in line.matches(of: Self.measure) {
            let (_, name, points, drawn, pixel) = match.output
            let family = name.lowercased()
            guard let style = Self.styles[family], let size = Double(points), let drawnSize = Double(drawn), let pixelSize = Double(pixel) else {
                continue
            }

            measures.append(Measure(family: family, drawn: drawnSize, pixel: pixelSize, system: systemSize(size, style: style, at: category)))
        }
        return measures
    }

    // Whether the line measures every family and every size of it lies within the margin of the size of iOS.
    func matchesSystem(_ measures: [Measure]) -> Bool {
        guard Set(measures.map(\.family)) == Set(Self.styles.keys), measures.count == Self.styles.count else {
            return false
        }

        return measures.allSatisfy { abs($0.drawn - $0.system) <= $0.system * Self.tolerance + $0.pixel }
    }

    // The sizes of iOS for the families of the line, which a failure shows.
    func describe(_ measures: [Measure]) -> String {
        guard !measures.isEmpty else {
            return "no size, since the line names none"
        }

        return measures.map { "\($0.family) at \(String(format: "%.2f", $0.system)) points" }.joined(separator: ", ")
    }
}
#endif
