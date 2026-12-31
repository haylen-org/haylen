import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// The Native Demo plugin starts a background task as the app finishes launching, before the scene of the window connects, as the launch handler of a task of BGTaskScheduler does once the system wakes the app, since the simulator refuses the requests of BGTaskScheduler. The app starts without a window and runs "source/background.lua", and once the window joins, the app that people see shows how the task ran and that the system heard its success. On a slow device the window may join before the script ran, and then the app that people see finishes the task alone.
class BackgroundTaskTests: HaylenUiTestCase {
    override var launchArguments: [String] {
        ["--background-task"]
    }

    // The test project is an app of landscape.
    override var startOrientation: UIDeviceOrientation? {
        .landscapeLeft
    }

    func testTheTaskRunsTheBackgroundScriptAndTheSystemHearsItsFinish() throws {
        waitFor(element(matching: "Background task demoRefresh: (background\\.lua ran for backgroundTask, (background|main)\\.lua finished it|the window came before background\\.lua, main\\.lua finished it), the system heard success\\."))
        try saveScreenshot("background-task")
    }
}
#endif
