import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The shelves of the test "Right-to-left interface" page the way that the scroll views of UIKit do when three fingers swipe under VoiceOver: a swipe to the left shows what lies to the right, and one to the right shows what lies to the left. So the same swipe goes on in a shelf that reads from left to right and back in one that reads from right to left, whatever the language of the system.
class ScrollDirectionTests: TestProjectCase {
    override var code: String {
        "LOC-009"
    }

    // The first room of the shelf that reads from left to right, and of the one that reads from right to left.
    static let leftToRight = "कमरा 1"
    static let rightToLeft = "غرفة 1"

    override var launchArguments: [String] {
        super.launchArguments + ["--reader-bar=\(Self.leftToRight),\(Self.rightToLeft)"]
    }

    func testAShelfPagesTheWayOfTheFinger() throws {
        try page(Self.leftToRight, onWith: "left", backWith: "right")
        try page(Self.rightToLeft, onWith: "right", backWith: "left")
    }

    // The first room leaves the view of its shelf, which cuts it to a line, as the shelf goes on, and shows again as it comes back.
    func page(_ room: String, onWith forward: String, backWith back: String) throws {
        let first = waitFor(element(room))
        waitFor(app.buttons["Swipe \(forward) on \(room)"]).tap()
        waitUntil("The shelf of \"\(room)\" does not go on with a swipe to the \(forward).") { first.frame.width < 1 }
        try saveScreenshot("shelf-\(forward)")
        waitFor(app.buttons["Swipe \(back) on \(room)"]).tap()
        waitUntil("The shelf of \"\(room)\" does not come back with a swipe to the \(back).") { first.frame.width > 1 }
    }
}
#endif
