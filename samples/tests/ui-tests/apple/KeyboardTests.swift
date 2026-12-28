#if os(iOS) || os(macOS)
import XCTest

// The keys that the test presses reach the test "Keyboard" while its play area has the focus, on an iPhone or an iPad and on a Mac as a macOS and as a Mac Catalyst app. The keys of a UI test come from no keyboard of the hardware, as the keys of Voice Control, Switch Control and remote control do, so they reach the app only through the keys that the system hands its view.
class KeyboardTests: TestProjectCase {
    override var code: String {
        "INP-001"
    }

    func testTheKeysOfATestReachTheApp() throws {
#if os(iOS) && targetEnvironment(simulator)
        // The iOS 27.2 simulator of the foldable iPhone, build 24B91016s, hands the keys of a test to no app, as a plain UIKit app whose view controller is the first responder shows, while the one of an iPhone 17 does. A newer runtime runs the test again.
        let system = ProcessInfo.processInfo.operatingSystemVersion
        let model = ProcessInfo.processInfo.environment["SIMULATOR_MODEL_IDENTIFIER"]
        try XCTSkipIf(model == "iPhone19,4" && system.majorVersion == 27 && system.minorVersion == 2, "The iOS 27.2 simulator of the foldable iPhone gives the keys of a test to no app, also to one without Haylen.")
#endif

        app.typeKey("a", modifierFlags: [])
        expectPresses("The keyboard saw 1 press, with no modifier held")
        app.typeKey("b", modifierFlags: [])
        expectPresses("The keyboard saw 2 presses, with no modifier held")
        try saveScreenshot("keyboard-keys")
    }

    // The test shows how many keys went down and which modifiers are held on its status line, followed by the characters typed, which only some platforms type without a text field. A failure tells what the line reads and which element holds the focus of the keyboard, so it shows whether the key never went down or went to another view.
    func expectPresses(_ text: String, file: StaticString = #filePath, line: UInt = #line) {
        let status = element(startingWith: "The keyboard saw")
        let focused = app.descendants(matching: .any).matching(NSPredicate(format: "hasKeyboardFocus == true")).firstMatch
        waitUntil("The status line does not start with \"\(text)\". It reads \"\(status.exists ? status.label : "nothing")\", while \(focused.exists ? focused.debugDescription : "no element") holds the focus of the keyboard.", timeout: 10, file: file, line: line) {
            status.exists && status.label.hasPrefix(text)
        }
    }
}
#endif
