import XCTest

#if os(tvOS)
// SCN-008: a scene without a GUI, such as a game that draws everything itself, has no element that could hold the focus of UIKit, and one press of Menu goes back once.
class RemoteWithoutElementsTests: TestProjectCase {
    override var code: String {
        "SCN-008"
    }

    func testOnePressOfMenuLeavesASceneWithoutElements() {
        waitUntil("The scene without a GUI never covers the test.") { !element(code).exists }
        let focused = app.descendants(matching: .any).matching(NSPredicate(format: "hasFocus == true")).firstMatch
        XCTAssertFalse(focused.exists, "The element \"\(focused.exists ? focused.label : "")\" holds the focus of UIKit while the app shows no element.")
        XCUIRemote.shared.press(.menu)
        waitForRestingFocus("SCN-008  Scene of 3D")
    }
}
#endif
