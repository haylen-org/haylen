import XCTest

// The test "Containers" runs for a while before anything asks the app for its elements, as when a person turns VoiceOver on once the app started, so the screen reader of the app takes its first elements from a tree that the engine began to build late. The elements read their labels, and the app keeps running.
class LateAccessibilityTreeTests: HaylenUiTestCase {
    // How long the app runs before the test asks for its elements.
    static let quiet: TimeInterval = 5

    override var launchArguments: [String] {
        ["--test", "GUI-001"]
    }

#if os(iOS)
    // The test project is an app of landscape.
    override var startOrientation: UIDeviceOrientation? {
        .landscapeLeft
    }
#endif

    func testATreeAskedForAfterTheAppStartedReadsItsElements() throws {
        RunLoop.current.run(until: Date().addingTimeInterval(Self.quiet))
        waitFor(element("GUI-001"))
        waitFor(element("North"))
        XCTAssertEqual(app.state, .runningForeground, "The app stops once the test asks for its elements.")
        try saveScreenshot("late-accessibility-tree")
    }
}
