import XCTest

#if os(iOS)
// The cutout of the screen of an iPhone changes its side when the phone turns from one landscape to the other, which keeps the size of the window and its safe area.
class CutoutTests: TestProjectCase {
    override var code: String {
        "SAF-004"
    }

    override func setUp() async throws {
        try await super.setUp()
        try XCTSkipIf(isPad, "An iPad has no cutout in its screen.")
        guard #available(iOS 27.1, *) else {
            throw XCTSkip("UIKit reports the cutouts of the screen from iOS 27.1 on.")
        }
    }

    override func tearDownApp() throws {
        XCUIDevice.shared.orientation = .landscapeLeft
        try super.tearDownApp()
    }

    func testTheCutoutFollowsATurnFromOneLandscapeToTheOther() {
        waitFor(element(matching: "This device .* with one cutout at the left over the window\\."))
        turnDevice(.landscapeRight)
        waitFor(element(matching: "This device .* with one cutout at the right over the window\\."))
        turnDevice(.landscapeLeft)
        waitFor(element(matching: "This device .* with one cutout at the left over the window\\."))
    }
}
#endif
