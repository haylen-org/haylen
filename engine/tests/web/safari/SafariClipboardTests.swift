import XCTest

// The clipboard check of the web in Safari of the iOS simulator, which "haylen engine test --target web --browser safari" runs through the UI test runner of apps. Safari opens the page of the app of "engine/tests/data/web-clipboard", whose address the Info.plist of the runner names, on the page and in the Worker mode, refuses the write that the app asks for on its own and takes the writes that a tap on the copy button of the app and on the copy button of its error screen ask for. The test reads the line of the app and finds its buttons through the mirror of the UI for screen readers, which Safari hands the accessibility tree, and its taps reach the canvas under the mirror as the finger of a person does.
@MainActor
final class SafariClipboardTests: HaylenUiTestCase {
    static let safari = "com.apple.mobilesafari"
    // The first start of the module in a simulator compiles it, which takes longer than a step of an app.
    static let startTimeout: TimeInterval = 180

    // The runner names the app of the page, which no simulator installs, so the test drives Safari instead.
    override var launchesApp: Bool {
        false
    }

    override func setUp() async throws {
        try await super.setUp()
        app = XCUIApplication(bundleIdentifier: Self.safari)
        app.launch()
    }

    func testPage() throws {
        try follow(query: "")
    }

    func testWorkerMode() throws {
        try follow(query: "?hosting=worker")
    }

    func follow(query: String) throws {
        let page = try XCTUnwrap(Self.info["HaylenUIPage"] as? String, "Run the check with \"haylen engine test --target web --browser safari\", which names the page.")
        let address = try XCTUnwrap(URL(string: page + query), "The address \"\(page + query)\" of the page is no URL.")
        app.open(address)
        waitFor(element("The write of \"start\" failed with \"denied\"."), timeout: Self.startTimeout)
        activate("Copy")
        waitFor(element("The write of \"button\" reached the clipboard."))
        activate("Stop the app")
        activate("Copy report")
        waitFor(element("Report copied"))
    }
}
