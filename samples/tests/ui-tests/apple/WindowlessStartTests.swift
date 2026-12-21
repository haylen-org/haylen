import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The Native Demo plugin holds the engine as the app finishes launching, before the scene of the window connects, as the scene of a car display does: the app starts without a window for the reason of the hold, runs its sound, and its window joins the app once the scene connects, which then shows the report of the app.
class WindowlessStartTests: HaylenUiTestCase {
    override var launchArguments: [String] {
        ["--hold-engine"]
    }

    // The test project is an app of landscape.
    override var startOrientation: UIDeviceOrientation? {
        .landscapeLeft
    }

    func testTheAppStartsWithoutAWindowAndTheWindowJoinsIt() throws {
        waitFor(element("Windowless start: reason demoLaunch, window at start false, attached 1, detached 0, audio running, playing true."))
        try saveScreenshot("windowless-start")
    }
}
#endif
