import XCTest

#if os(iOS)
// The framebuffer of the app follows its window through the sizes of iPadOS: a window that fills the screen, tiled to each half and resized there, and resized by its corner in Stage Manager. The test "Window and device" shows the framebuffer, and the Debug engine checks at every frame that the view and its drawable cover the window, logging an error that fails the run when they part. In Split View the test then opens P3D-004, so the targets of a view of 3D take the new sizes too.
class WindowSizeTests: TestProjectCase {
    static let viewCode = "P3D-004"

    override var code: String {
        "PLT-003"
    }

    override func setUp() async throws {
        try await super.setUp()
        try XCTSkipUnless(isPad, "Only an iPad resizes the windows of apps.")
        setMultitasking(.windowedApps)
        expectFramebufferFollowsWindow("full")
    }

    func testTheFramebufferFollowsTheWindowInSplitView() throws {
        // A window that fills the screen hides its controls, so a drag of its corner makes it a window of its own first.
        resizeWindow(by: CGVector(dx: -300, dy: -300))
        expectFramebufferFollowsWindow("windowed")
        arrangeWindow("Left")
        expectFramebufferFollowsWindow("left-half")
        resizeWindow(by: CGVector(dx: -160, dy: 0))
        expectFramebufferFollowsWindow("left-narrow")
        resizeWindow(by: CGVector(dx: 320, dy: 0))
        expectFramebufferFollowsWindow("left-wide")
        arrangeWindow("Right")
        expectFramebufferFollowsWindow("right-half")

        try expectViewSurvivesNewSizes()
    }

    func testTheFramebufferFollowsTheWindowInStageManager() throws {
        setMultitasking(.stageManager)
        expectFramebufferFollowsWindow("stage-manager")
        for (index, distance) in [CGVector(dx: -300, dy: -400), CGVector(dx: 120, dy: 250), CGVector(dx: -200, dy: 60)].enumerated() {
            resizeWindow(by: distance)
            expectFramebufferFollowsWindow("stage-manager-\(index + 1)")
        }
    }

    // Opens a view of 3D, whose targets take the size of the window, and gives its window new sizes. The error screen stays once it shows, so one look at the end covers them all.
    func expectViewSurvivesNewSizes() throws {
        app.launchArguments = ["--", "--test", Self.viewCode]
        app.launch()
        waitFor(element(Self.viewCode))

        arrangeWindow("Left")
        try saveScreenshot("view-left-half")
        resizeWindow(by: CGVector(dx: -160, dy: 0))
        try saveScreenshot("view-left-narrow")
        resizeWindow(by: CGVector(dx: 320, dy: 0))
        try saveScreenshot("view-left-wide")

        XCTAssertFalse(element("Copy report").waitForExistence(timeout: 5), "The app shows its error screen after its window took a new size.")
        waitFor(element(Self.viewCode))
    }

    // Waits until the app reports a framebuffer of the pixels of its window, its frame in points times its scale cut to whole pixels, and saves a screenshot of the window.
    func expectFramebufferFollowsWindow(_ name: String, file: StaticString = #filePath, line: UInt = #line) {
        let readout = element(matching: "\\d+ by \\d+ pixels at a scale of [0-9.]+")
        waitFor(readout, file: file, line: line)
        var reported = ""
        var expected = ""
        waitUntil("At the size \"\(name)\" the app reports \(reported), while its window needs \(expected).", file: file, line: line) {
            reported = readout.label
            let numbers = reported.split(separator: " ").compactMap { Double($0) }
            guard numbers.count == 3 else { return false }
            let frame = windowFrame
            expected = "\(Int(frame.width * numbers[2])) by \(Int(frame.height * numbers[2])) pixels"
            return Int(numbers[0]) == Int(frame.width * numbers[2]) && Int(numbers[1]) == Int(frame.height * numbers[2])
        }
        let controls = Self.system.descendants(matching: .any)["window-controls:\(identifier!)"].firstMatch
        if controls.exists {
            XCTAssertFalse(element("Back").frame.intersects(controls.frame), "At the size \"\(name)\" the controls of the window cover the button \"Back\" of the app.", file: file, line: line)
        }
        try? saveScreenshot("window-\(name)")
    }
}
#endif
