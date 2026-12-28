import XCTest

#if os(iOS)
// The hands of a person on the flat screen: a finger that rests on the land raises it, and the line over the bar then names the next thing to try.
class LandTests: HaylenUiTestCase {
    override var launchArguments: [String] {
        ["--hour", "10"]
    }

    func testAFingerOnTheLandRaisesItAndTheBarNamesTheNextThing() throws {
        waitFor(element("Press the land and hold to raise it"))
        app.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5)).press(forDuration: 1.5)
        waitFor(element("Now pick Rain"))
        try saveScreenshot("raised")
    }

    func testTheRainToolTakesTheCloudToTheFinger() throws {
        tap("Rain")
        waitFor(element("Hold the cloud over dry land and let it rain"))
        app.coordinate(withNormalizedOffset: CGVector(dx: 0.55, dy: 0.5)).press(forDuration: 3)
        waitFor(element("Now pick Raise"))
        try saveScreenshot("rained")
    }
}
#endif
