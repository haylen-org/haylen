import XCTest

// PLG-008: a native screen of the plugin covers the whole app, which halts until its Close button ends the cover.
class CoverTests: TestProjectCase {
    override var code: String {
        "PLG-008"
    }

    func testTheNativeScreenHaltsTheAppUntilItCloses() throws {
        activate("Show the native screen")
        let close = app.buttons["Close"]
        waitFor(close)
        try saveScreenshot("native-screen")
        activate(close)
        expectCheck("The native screen closes", containing: "answered once Close closed it")
        expectCheck("The call \"haylen.appCovered()\" returns \"true\" while it shows")
        expectCheck("No update runs while covered")
        expectCheck("The events \"appInactive\" and \"appActive\" arrive")
    }
}
