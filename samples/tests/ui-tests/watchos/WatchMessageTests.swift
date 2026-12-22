import XCTest

// The watch app of the plugin `native-watch` asks the iPhone app, which does not run, so the message wakes it in the background and its Lua answers.
final class WatchMessageTests: XCTestCase {
    func testTheAnswerComesFromTheLuaOfTheAppThatTheMessageWoke() {
        let watch = XCUIApplication(bundleIdentifier: "com.haylen.app.tests.watchkitapp")
        watch.launch()
        watch.buttons["Ask the phone"].tap()
        let answer = watch.staticTexts["Lua answered Hello from the watch, started for companion"]
        XCTAssertTrue(answer.waitForExistence(timeout: 60))
    }
}
