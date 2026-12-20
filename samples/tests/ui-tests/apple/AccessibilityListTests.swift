import XCTest

#if os(macOS)
// A list of the test "Containers" holds its items as its children in the accessibility of AppKit, so VoiceOver reads it as a list of three items instead of an empty element beside them.
class AccessibilityListTests: TestProjectCase {
    override var code: String {
        "GUI-001"
    }

    // Whether the runner drives a Mac Catalyst app, whose bundle names the device families of UIKit.
    var drivesMacCatalyst: Bool {
        let path = Self.info["HaylenUIAppPath"] as? String ?? ""
        return Bundle(path: path)?.object(forInfoDictionaryKey: "UIDeviceFamily") != nil
    }

    func testAListHoldsItsItemsAsChildren() throws {
        try XCTSkipIf(drivesMacCatalyst, "A Mac Catalyst app reads its elements through UIKit, which lists them in one flat list of its view, without children of a list.")
        waitFor(element("North"))
        let snapshot = try app.snapshot()
        let list = try XCTUnwrap(parent(of: "North", in: snapshot), "No element holds the item \"North\".")
        XCTAssertEqual(list.children.map(\.label), ["North", "South", "East"], "The element that holds the item \"North\" is not its list.")
    }

    // The element of the snapshot whose children hold an element with the label.
    func parent(of label: String, in root: XCUIElementSnapshot) -> XCUIElementSnapshot? {
        var pending = [root]
        while let node = pending.popLast() {
            if node.children.contains(where: { $0.label == label }) {
                return node
            }

            pending.append(contentsOf: node.children)
        }
        return nil
    }
}
#endif
