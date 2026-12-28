import CoreLocation
import XCTest

// The base of the UI tests of a Haylen app. The command "haylen app test" installs the app on a simulator or a device and names it to the runner, or on a Mac names the bundle of the macOS or Mac Catalyst app that it built, and each test starts it again with the launch arguments of its class. The GUIs of the app expose their components to the tests through the accessibility tree, by the text they show.
@MainActor
class HaylenUiTestCase: XCTestCase {
    // The Info.plist of the runner names the app it drives and, except on a Mac, the folder of its screenshots, which "haylen app test" writes into it.
    static let info = Bundle(for: HaylenUiTestCase.self).infoDictionary ?? [:]
    static let timeout: TimeInterval = 60

    var identifier: String!
    var app: XCUIApplication!

    // The launch arguments of the app, which it reads through "haylen.launchArguments". A test class overrides it to start the app somewhere, such as on one screen.
    var launchArguments: [String] {
        []
    }

#if !os(visionOS)
    // The resources whose authorization the app loses before it starts, so their prompts show again whatever a test before answered. The system resets the authorization of notifications only when the app installs again.
    var resetResources: [XCUIProtectedResource] {
        []
    }

    var simulatesLocation = false
#endif

    // Whether each test starts the app before it runs. A test class whose app another part of the system starts, such as CarPlay, turns it off and attaches to the process that the system started.
    var launchesApp: Bool {
        true
    }

#if os(iOS)
    // The orientation that the device takes before the app starts, which a test class of an app of one orientation names, since an iPad held in the other one gives the app a window of the other shape, which the engine covers with the screen that asks to turn the device. Nil leaves the device as it is.
    var startOrientation: UIDeviceOrientation? {
        nil
    }
#endif

    // The tests drive the app on the main actor, as XCUIApplication requires. XCTest declares the synchronous setUp without an actor, so the class overrides its async variant, which runs on the main actor.
    override func setUp() async throws {
        continueAfterFailure = false
        identifier = try XCTUnwrap(Self.info["HaylenUIApp"] as? String, "Build the UI tests with \"haylen app test\", which names the app they drive.")
#if os(macOS)
        // A Mac installs no app for the tests, so the runner launches the bundle that the run built, a macOS or a Mac Catalyst app.
        let bundle = try XCTUnwrap(Self.info["HaylenUIAppPath"] as? String, "Build the UI tests with \"haylen app test\", which names the app they drive.")
        app = XCUIApplication(url: URL(fileURLWithPath: bundle))
#else
        app = XCUIApplication(bundleIdentifier: identifier)
#endif
        // XCTest ends a test whose step failed in the async setUp by running the tear down while that step still holds the main thread, and waits there for an async tear down, which then never takes the main actor, so the runner would hang. A synchronous teardown block of the main actor runs on that thread at once.
        addTeardownBlock { [self] in
            try tearDownApp()
        }
#if !os(visionOS)
        for resource in resetResources {
            app.resetAuthorizationStatus(for: resource)
        }
#endif
        app.launchArguments = launchArguments.isEmpty ? [] : ["--"] + launchArguments
#if os(iOS)
        if let startOrientation {
            XCUIDevice.shared.orientation = startOrientation
        }
#endif
#if os(tvOS)
        // An Apple TV that sleeps launches no app, and a press of its remote wakes it, as the press of a person does. The press is an arrow, which moves only the focus of the screen in front, since tvOS acts on the Home button a moment later, when it would send the app that just launched to the background.
        XCUIRemote.shared.press(.down)
#endif
        if launchesApp {
            app.launch()
        }
    }

    // Gives back what the test changed and ends the app, which a test class extends before it calls this one.
    func tearDownApp() throws {
        app.terminate()
#if os(macOS)
        if changedInputSources {
            restoreInputSources()
        }
#else
        if changedContentSize {
            restoreContentSize()
        }
#endif
#if !os(visionOS)
        if simulatesLocation {
            XCUIDevice.shared.location = nil
        }
#endif
    }

    // The first element of the app whose label or identifier is the text.
    func element(_ label: String) -> XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(format: "label == %@ OR identifier == %@", label, label)).firstMatch
    }

    // The first element of the app whose label starts with the text, such as a line of a log that ends with a value the test does not know.
    func element(startingWith prefix: String) -> XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(format: "label BEGINSWITH %@", prefix)).firstMatch
    }

    // The first element of the app whose label matches the regular expression.
    func element(matching pattern: String) -> XCUIElement {
        app.descendants(matching: .any).matching(NSPredicate(format: "label MATCHES %@", pattern)).firstMatch
    }

    @discardableResult
    func waitFor(_ element: XCUIElement, timeout: TimeInterval = HaylenUiTestCase.timeout, file: StaticString = #filePath, line: UInt = #line) -> XCUIElement {
        XCTAssertTrue(element.waitForExistence(timeout: timeout), "The app shows no \(element.description) after \(Int(timeout)) seconds.", file: file, line: line)
        return element
    }

#if os(macOS)
    // Whether the runner drives a Mac Catalyst app, whose bundle names the device families of UIKit.
    var drivesMacCatalyst: Bool {
        let path = Self.info["HaylenUIAppPath"] as? String ?? ""
        return Bundle(path: path)?.object(forInfoDictionaryKey: "UIDeviceFamily") != nil
    }

    func tap(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        waitFor(element(label), file: file, line: line).click()
    }
#elseif !os(tvOS)
    func tap(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        let target = waitFor(element(label), file: file, line: line)
        bringIntoView(target, file: file, line: line)
        target.tap()
    }

    // The most drags that bring an element into view, and the share of the height of the app that each one moves the content by.
    static let viewDrags = 16
    static let viewDragShare: CGFloat = 0.2

    // Scrolls the area that hides an element until the element shows, as a person does. A GUI keeps the element of a control that its area scrolled out of sight without a size, so the element beside it in the order of reading tells where the area is. A slow drag from the one before it brings up what lies below the area, and once that moves nothing, a drag from the one after it brings down what lies above. An element that shows stays as it is.
    func bringIntoView(_ target: XCUIElement, file: StaticString = #filePath, line: UInt = #line) {
        var below = true
        for _ in 0..<Self.viewDrags where target.frame.isEmpty {
            guard let anchor = visibleNeighbor(of: target, before: below) else {
                guard below else {
                    break
                }
                below = false
                continue
            }

            let distance = app.frame.height * Self.viewDragShare * (below ? -1 : 1)
            let start = app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: anchor.frame.midX - app.frame.minX, dy: anchor.frame.midY - app.frame.minY))
            start.press(forDuration: 0.1, thenDragTo: start.withOffset(CGVector(dx: 0, dy: distance)), withVelocity: .slow, thenHoldForDuration: 0.2)
            let next = visibleNeighbor(of: target, before: below)
            if below && next?.label == anchor.label && next?.frame == anchor.frame {
                below = false
            }
        }
        XCTAssertFalse(target.frame.isEmpty, "\(target.description) lies out of view, and \(Self.viewDrags) drags of the elements beside it do not bring it into view.", file: file, line: line)
    }

    // The nearest element with a label that shows before or after the target in the order of reading. A slider follows the finger that drags it, so it never scrolls its area.
    func visibleNeighbor(of target: XCUIElement, before: Bool) -> XCUIElementSnapshot? {
        guard let root = try? app.snapshot(), let goal = try? target.snapshot() else {
            return nil
        }

        var leaves: [XCUIElementSnapshot] = []
        var pending: [XCUIElementSnapshot] = [root]
        while let node = pending.popLast() {
            if node.children.isEmpty && !node.label.isEmpty {
                leaves.append(node)
            }
            pending.append(contentsOf: node.children.reversed())
        }
        guard let place = leaves.firstIndex(where: { $0.label == goal.label && $0.elementType == goal.elementType }) else {
            return nil
        }

        let side = before ? Array(leaves[..<place].reversed()) : Array(leaves[(place + 1)...])
        return side.first { !$0.frame.isEmpty && root.frame.contains($0.frame) && $0.elementType != .slider }
    }
#endif

    // Presses a component of a GUI of the engine the way the person does: a tap, a click on a Mac, or on the Apple TV the select button of the remote once the focus reached it.
    func activate(_ label: String, file: StaticString = #filePath, line: UInt = #line) {
        activate(element(label), file: file, line: line)
    }

    // Presses an element the way the person does: a tap, a click on a Mac, or on the Apple TV the select button of the remote once the focus of UIKit reached it. The element of the control that holds the focus of a GUI holds the focus of UIKit, so the focus walks to a control of a GUI as it walks to a native view.
    func activate(_ view: XCUIElement, file: StaticString = #filePath, line: UInt = #line) {
        waitFor(view, file: file, line: line)
#if os(tvOS)
        focus(view, in: app, file: file, line: line)
        XCUIRemote.shared.press(.select)
#elseif os(macOS)
        view.click()
#else
        bringIntoView(view, file: file, line: line)
        view.tap()
#endif
    }

#if os(tvOS)
    // The most presses of the arrows that the focus of UIKit takes to reach an element, and the longest wait for it to move after one press.
    static let focusMoves = 24
    static let focusMoveTimeout: TimeInterval = 2

    // Moves the focus of UIKit onto an element of the app, a control of a GUI or a native view, or of the system UI over it, pressing the arrow that points from the element that holds the focus toward it. An element that its area scrolled out of sight has no area, and the arrow goes down to it when a person reads it after the focused element and up otherwise.
    func focus(_ target: XCUIElement, in root: XCUIApplication, file: StaticString = #filePath, line: UInt = #line) {
        let remote = XCUIRemote.shared
        for _ in 0..<Self.focusMoves where !target.hasFocus {
            let from = focusedFrame(in: root)
            let dx = target.frame.midX - from.midX
            let dy = target.frame.midY - from.midY
            let across: XCUIRemote.Button = abs(dx) > abs(dy) ? (dx > 0 ? .right : .left) : (dy > 0 ? .down : .up)
            let direction = target.frame.isEmpty ? (isReadAfterFocus(target, in: root) ? .down : .up) : across
            remote.press(direction)
            let moved = XCTNSPredicateExpectation(predicate: NSPredicate { _, _ in target.hasFocus || self.focusedFrame(in: root) != from }, object: nil)
            _ = XCTWaiter.wait(for: [moved], timeout: Self.focusMoveTimeout)
        }
        let holder = root.descendants(matching: .any).matching(NSPredicate(format: "hasFocus == true")).firstMatch
        XCTAssertTrue(target.hasFocus, "The focus does not reach \(target.description) after \(Self.focusMoves) presses of the arrows, while \(holder.exists ? "\"\(holder.label)\"" : "nothing") holds it.", file: file, line: line)
    }

    // Whether the element comes after the one that holds the focus of UIKit in the order of reading.
    func isReadAfterFocus(_ target: XCUIElement, in root: XCUIApplication) -> Bool {
        guard let tree = try? root.snapshot(), let goal = try? target.snapshot() else {
            return true
        }

        var pending: [XCUIElementSnapshot] = [tree]
        while let node = pending.popLast() {
            if node.hasFocus {
                return true
            }
            if node.label == goal.label && node.elementType == goal.elementType {
                return false
            }
            pending.append(contentsOf: node.children.reversed())
        }
        return true
    }

    // The frame of the element of the app or of the system UI that holds the focus of UIKit, or an empty frame while none does.
    func focusedFrame(in root: XCUIApplication) -> CGRect {
        let focused = root.descendants(matching: .any).matching(NSPredicate(format: "hasFocus == true")).firstMatch
        return focused.exists ? focused.frame : .zero
    }
#endif

#if !os(visionOS)
    // The process of the system UI, which shows the alerts and the notifications of the system over the app.
#if os(tvOS)
    static let system = XCUIApplication(bundleIdentifier: "com.apple.PineBoard")
#else
    static let system = XCUIApplication(bundleIdentifier: "com.apple.springboard")
#endif

    // An answer to the prompt of a permission. The device writes the buttons of a prompt in its own language and always in the same order, so an answer is the place of its button among the choices of its prompt: a prompt of access offers "Don't Allow" and "Allow", the prompt of the location "Allow Once", "Allow While Using App" and "Don't Allow", and the prompt that offers the location always "Keep Only While Using" and "Change to Always Allow".
    enum Answer: String {
        case allow = "Allow"
        case deny = "Don't Allow"
        case allowWhileUsing = "Allow While Using App"

        var choices: Int {
            self == .allowWhileUsing ? 3 : 2
        }

        var place: Int {
            switch self {
            case .allow, .allowWhileUsing:
                return 1
            case .deny:
                return 0
            }
        }
    }

    // The labels of the buttons of a snapshot of an element in the order of the screen, each once. One snapshot holds still, while the system may still add buttons to an alert as a test reads it, such as the map and the toggle of the precise location of iOS.
    func buttonLabels(of snapshot: XCUIElementSnapshot) -> [String] {
        var labels: [String] = []
        var pending = [snapshot]
        while let node = pending.popLast() {
            if node.elementType == .button && !labels.contains(node.label) {
                labels.append(node.label)
            }
            pending.append(contentsOf: node.children.reversed())
        }
        return labels
    }

    // Makes the simulator or the device report the place until the test ends. A device keeps a simulated place after the run otherwise, with the time zone that the place sets.
    func simulateLocation(_ place: CLLocation) {
        XCUIDevice.shared.location = XCUILocation(location: place)
        simulatesLocation = true
    }

    // Presses the button of the answer on the alert of the system that shows over the app, such as the prompt of a permission, and fails when no such alert shows.
    func answerAlert(_ answer: Answer, timeout: TimeInterval = HaylenUiTestCase.timeout, file: StaticString = #filePath, line: UInt = #line) {
        let alert = Self.system.alerts.firstMatch
        waitFor(alert, timeout: timeout, file: file, line: line)

        // The choices are the last buttons of the alert, after the toggle of the precise location of iOS and the button of tvOS that reads the prompt, and tvOS nests a copy of each choice in it.
        guard let snapshot = try? alert.snapshot() else {
            XCTFail("The alert \"\(alert.label)\" went away before the test read its buttons.", file: file, line: line)
            return
        }
        let labels = buttonLabels(of: snapshot)
        XCTAssertGreaterThanOrEqual(labels.count, answer.choices, "The alert \"\(alert.label)\" offers \(labels), fewer than the \(answer.choices) choices of a prompt that offers \"\(answer.rawValue)\".", file: file, line: line)
        let choices = labels.suffix(answer.choices)
        let button = alert.buttons[choices[choices.startIndex + answer.place]].firstMatch
#if os(tvOS)
        focus(button, in: Self.system, file: file, line: line)
        XCUIRemote.shared.press(.select)
#else
        button.tap()
#endif
        XCTAssertTrue(alert.waitForNonExistence(timeout: timeout), "The alert \"\(alert.label)\" stays after the answer.", file: file, line: line)
    }
#endif

#if !os(macOS) && targetEnvironment(simulator)
    // Sends the app a push message with the payload, as a server sends it through APNs, whether the app shows, waits behind the Home Screen or ended. A runner inside a simulator runs no tool of the Mac, so the test writes the payload in a line of its output, and "haylen app test" hands it to the simulator. The test then waits for the notification or for what the app does.
    func pushMessage(_ payload: [String: Any]) throws {
        let json = try JSONSerialization.data(withJSONObject: payload, options: [.sortedKeys])
        print("HaylenPushMessage: \(String(decoding: json, as: UTF8.self))")
        fflush(stdout)
    }
#endif

#if os(iOS) && targetEnvironment(simulator)
    // Enrolls a face in a simulator with Face ID, or forgets it, as the menu Features > Face ID of the Simulator app does, which the runner cannot reach, so the test asks "haylen app test" in a line of its output. The system fills no saved password on a phone without a face, a finger or a passcode.
    func setFaceEnrolled(_ enrolled: Bool) {
        print("HaylenFace: \(enrolled ? "enroll" : "forget")")
        fflush(stdout)
    }

    // Shows the simulator the enrolled face once, which answers Face ID while the system looks for a face and does nothing otherwise.
    func showFace() {
        print("HaylenFace: show")
        fflush(stdout)
    }

    // Connects the CarPlay display of the Simulator app again, as a car that the phone connects to, so CarPlay starts the app for its Dashboard. Only the menu of the Simulator app attaches that display, which the runner cannot reach, so the test asks "haylen app test" in a line of its output, and the run turns the display off and on through the menu. The test then waits for what CarPlay starts.
    func connectCarPlay() {
        print("HaylenConnectCarPlay")
        fflush(stdout)
    }

    // Locks the phone from its Home Screen until the test ends, as a person who presses its side button, and a teardown block unlocks it, also after a failure. Only the menu Device > Lock of the Simulator app locks a simulator, which the runner cannot reach, so the test asks "haylen app test" in a line of its output, and the run chooses the menu item. The icon, such as the one of the app, takes a tap while the Home Screen shows and none on the lock screen.
    func lockDevice(homeScreenIcon icon: XCUIElement, file: StaticString = #filePath, line: UInt = #line) {
        Self.system.activate()
        waitUntil("The phone does not show its Home Screen before it locks.", file: file, line: line) {
            icon.exists && icon.isHittable
        }

        addTeardownBlock { [self] in
            unlockDevice(homeScreenIcon: icon)
        }
        print("HaylenLockDevice")
        fflush(stdout)
        waitUntil("The phone does not lock.", file: file, line: line) {
            !icon.isHittable
        }
    }

    // A simulator has no passcode, so the lock screen that the Home button wakes opens onto the Home Screen, at once on an iPhone with a Home button and with a swipe up from the bottom edge on one without it.
    func unlockDevice(homeScreenIcon icon: XCUIElement, file: StaticString = #filePath, line: UInt = #line) {
        XCUIDevice.shared.press(.home)
        let opened = XCTNSPredicateExpectation(predicate: NSPredicate(format: "exists == true AND hittable == true"), object: icon)
        if XCTWaiter.wait(for: [opened], timeout: 5) != .completed {
            let bottom = Self.system.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.995))
            let middle = Self.system.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.4))
            bottom.press(forDuration: 0.1, thenDragTo: middle)
        }
        waitUntil("The phone does not unlock with the Home button.", file: file, line: line) {
            icon.exists && icon.isHittable
        }
    }
#endif

#if os(macOS)
    // Whether the test selected an input source or set a preference of an input method, whose changes the end of the test undoes.
    var changedInputSources = false

    // Sets a preference of an input method of the Mac, a boolean of the domain of its settings, until the test ends, such as the live conversion of the Japanese one. The sandbox of the runner keeps the settings of the input methods from it, so the test asks "haylen app test" in a line of its output, and the run sets the preference. The run answers the lines of a test in order, so the input method types with the preference once a later "useInputSource" selects it and starts the app again.
    func setInputMethodPreference(_ key: String, of domain: String, to value: Bool) {
        print("HaylenInputMethodPreference: \(domain) \(key) \(value)")
        fflush(stdout)
        changedInputSources = true
    }

    // Selects an input source of the Mac by its identifier, such as "com.apple.inputmethod.Kotoeri.RomajiTyping.Japanese", until the test ends. The sandbox of the runner keeps the input sources that a test selects to its own process, so the test asks "haylen app test" in a line of its output, and the run selects the source, turning on first its input method and the source when the Mac has them off. The test waits until the run reports the source in its file. An app in front keeps typing through the input source it had when it came to the front when another process in the background selects one, even in a native field that takes the focus after the change, while a person who switches from the menu bar or with Control+Space switches the app in front. So the test starts the app again, which comes to the front with the new source.
    func useInputSource(_ identifier: String, file: StaticString = #filePath, line: UInt = #line) {
        print("HaylenInputSource: \(identifier)")
        fflush(stdout)
        waitForInputSource(identifier, "The run does not select the input source \"\(identifier)\" of the Mac.", file: file, line: line)
        changedInputSources = true
        app.terminate()
        app.launch()
    }

    // Gives the Mac back the input sources and the preferences of input methods it had before the test changed them.
    func restoreInputSources(file: StaticString = #filePath, line: UInt = #line) {
        print("HaylenRestoreInputSources")
        fflush(stdout)
        waitForInputSource("", "The run does not give the Mac back its input sources after the test.", file: file, line: line)
        changedInputSources = false
    }

    // Waits until the file of the run names the input source, or names none once the Mac has its input sources back. The sandbox of the runner lets it read files anywhere.
    func waitForInputSource(_ identifier: String, _ message: String, file: StaticString, line: UInt) {
        guard let path = Self.info["HaylenUIInputSource"] as? String, !path.isEmpty else {
            XCTFail("Build the UI tests with \"haylen app test\", which names the file of the input source of the run.", file: file, line: line)
            return
        }

        waitUntil(message, file: file, line: line) {
            (try? String(contentsOfFile: path, encoding: .utf8)) == identifier
        }
    }

    // Holds the key with the virtual key code of the Mac down as a person does, which the app hears as one press and then the repeats of the system, each marked as a repeat, before the key goes up. XCUITest presses a key only once, so the test asks "haylen app test" in a line of its output, and the run posts the key to the app in front. The test then waits for what the key does.
    func holdKey(_ code: UInt16, repeats: Int) {
        print("HaylenHoldKey: \(code) \(repeats)")
        fflush(stdout)
    }

    // Presses the keys with the virtual key codes of the Mac one after the other as a person types, which the input method of the Mac reads as the presses of its keyboard. XCUITest types the characters of a text, which reach the field without the input method, so a test of an input method presses keys. The run posts the keys for the test, as for a held key, and the test then waits for what they do.
    func pressKeys(_ codes: [UInt16]) {
        print("HaylenPressKeys: \(codes.map(String.init).joined(separator: " "))")
        fflush(stdout)
    }
#else
    // Whether the test changed the content size category of the simulator, which the end of the test gives back.
    var changedContentSize = false

    // Sets the content size category of the simulator until the test ends, by the name that "xcrun simctl ui" gives it, such as "accessibility-extra-extra-extra-large", which the app hears as a change of the text size in Settings. XCUITest has no API for the text size and a runner inside a simulator runs no tool of the Mac, so the test asks "haylen app test" in a line of its output, the run sets the category and the test waits until the run reports it in its file. Only a person changes the text size of a device, in its Settings, so there the test skips.
    func setContentSize(_ size: String, file: StaticString = #filePath, line: UInt = #line) throws {
#if !targetEnvironment(simulator)
        throw XCTSkip("Only a person changes the text size of a device, in its Settings, so the test runs on a simulator, whose text size the run sets.")
#else
        print("HaylenContentSize: \(size)")
        fflush(stdout)
        changedContentSize = true
        waitForContentSize(size, "The run does not set the content size \"\(size)\" of the simulator.", file: file, line: line)
#endif
    }

    // Gives the simulator back the content size category it had before the test changed it.
    func restoreContentSize(file: StaticString = #filePath, line: UInt = #line) {
        print("HaylenRestoreContentSize")
        fflush(stdout)
        waitForContentSize("", "The run does not give the simulator back its content size after the test.", file: file, line: line)
        changedContentSize = false
    }

    // Waits until the file of the run names the content size category, or names none once the simulator has its own back.
    func waitForContentSize(_ size: String, _ message: String, file: StaticString, line: UInt) {
        guard let path = Self.info["HaylenUIContentSize"] as? String, !path.isEmpty else {
            XCTFail("Build the UI tests with \"haylen app test\", which names the file of the content size of the run.", file: file, line: line)
            return
        }

        waitUntil(message, file: file, line: line) {
            (try? String(contentsOfFile: path, encoding: .utf8)) == size
        }
    }
#endif

    // Waits until the condition holds, checking it twice a second, and fails with the message when it never does.
    func waitUntil(_ message: @autoclosure () -> String, timeout: TimeInterval = HaylenUiTestCase.timeout, file: StaticString = #filePath, line: UInt = #line, _ condition: () -> Bool) {
        let deadline = Date().addingTimeInterval(timeout)
        while !condition() {
            if Date() > deadline {
                XCTFail(message(), file: file, line: line)
                return
            }

            RunLoop.current.run(until: Date().addingTimeInterval(0.5))
        }
    }

    // Saves a picture of the window of the app as a PNG named after the text in the folder of the screenshots of the run, which on a device is relative to the container of the runner. The runner of the Mac runs in a sandbox that writes nowhere outside its container, so there the picture is an attachment of the result bundle, which "haylen app test" exports into the folder of the screenshots.
    func saveScreenshot(_ name: String) throws {
        let window = app.windows.firstMatch
        try save(window.exists ? window.screenshot() : app.screenshot(), name)
    }

#if os(visionOS)
    // Saves a picture of what the person sees while an immersive space of the app with full immersion shows, which hides everything but the app, in the folder of "saveScreenshot".
    func saveSpaceScreenshot(_ name: String) throws {
        try save(XCUIScreen.main.screenshot(), name)
    }
#endif

    private func save(_ screenshot: XCUIScreenshot, _ name: String) throws {
#if os(macOS)
        let attachment = XCTAttachment(screenshot: screenshot, quality: .original)
        attachment.name = name
        attachment.lifetime = .keepAlways
        add(attachment)
#else
        let path = try XCTUnwrap(Self.info["HaylenUIOutput"] as? String, "Build the UI tests with \"haylen app test\", which names the folder of their screenshots.")
        let folder = URL(fileURLWithPath: path, relativeTo: URL(fileURLWithPath: NSHomeDirectory(), isDirectory: true))
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try screenshot.pngRepresentation.write(to: folder.appendingPathComponent("\(name).png"))
#endif
    }

#if os(iOS)
    // Taps the notification banner whose text holds the words, over the app, the Home Screen or another app, which brings the app to the front or launches it.
    func tapNotification(containing text: String, timeout: TimeInterval = HaylenUiTestCase.timeout, file: StaticString = #filePath, line: UInt = #line) {
        let banner = Self.system.descendants(matching: .any).matching(NSPredicate(format: "label CONTAINS %@", text)).firstMatch
        waitFor(banner, timeout: timeout, file: file, line: line).tap()
        XCTAssertTrue(app.wait(for: .runningForeground, timeout: timeout), "The tap on the notification does not bring the app to the front.", file: file, line: line)
    }

    // Types the text on the software keyboard of the system one key at a time, as a person does. A key is in the tree of the app before the keyboard is on the screen, and a tap there types nothing, so each key waits until it takes a tap. The first time the keyboard shows on a device, it covers its keys with its introduction of typing by sliding the finger, which the test closes with its one button, as a person does, and the key waits until the introduction is gone, since a tap while it leaves types nothing. The match ignores the case of a letter, whose key the keyboard names in the case it types, such as "P" while it capitalizes.
    func typeOnKeyboard(_ text: String, file: StaticString = #filePath, line: UInt = #line) {
        let introduction = app.otherElements["UIContinuousPathIntroductionView"]
        for character in text {
            let label = character == " " ? "space" : String(character)
            let key = app.keyboards.keys.matching(NSPredicate(format: "label ==[c] %@ OR identifier ==[c] %@", label, label)).firstMatch
            waitUntil("The key \"\(label)\" of the keyboard takes no tap: it is \(key.exists ? "at \(key.frame)" : "missing") and the keyboard is \(app.keyboards.firstMatch.exists ? "at \(app.keyboards.firstMatch.frame)" : "closed").", file: file, line: line) {
                if introduction.exists {
                    introduction.buttons.firstMatch.tap()
                    XCTAssertTrue(introduction.waitForNonExistence(timeout: HaylenUiTestCase.timeout), "The introduction of the keyboard stays after a tap on its button.", file: file, line: line)
                    return false
                }
                return key.exists && key.isHittable
            }
            key.tap()
        }
    }

    // Leaves the app for the Home Screen, which sends it to the background, where it runs or the system suspends it. The Home Screen comes to the front as an app, since a device that the test runner cannot reach through its displays, such as one of a device farm, hears the press of the Home button as the key of a keyboard that the system ignores.
    func goHome(file: StaticString = #filePath, line: UInt = #line) {
        Self.system.activate()
        waitUntil("The app does not leave the front for the Home Screen.", file: file, line: line) {
            app.state != .runningForeground
        }
    }

    // The ways iPadOS shows the windows of apps, as the multitasking settings of the system name them.
    enum Multitasking: String, CaseIterable {
        case fullScreenApps = "Full Screen Apps"
        case windowedApps = "Windowed Apps"
        case stageManager = "Stage Manager"
    }

    static let settings = XCUIApplication(bundleIdentifier: "com.apple.Preferences")

    var isPad: Bool {
        UIDevice.current.userInterfaceIdiom == .pad
    }

    var windowFrame: CGRect {
        app.windows.firstMatch.frame
    }

    // The card of the app in the system UI, whose frame is the place that iPadOS gives the window of the app, while the window itself reports the frames of the animation that brings it there.
    var windowCard: XCUIElement {
        Self.system.otherElements.matching(NSPredicate(format: "identifier BEGINSWITH %@", "card:\(identifier!):")).firstMatch
    }

    // Brings the app to the front and waits until its window rests where iPadOS places it, so a test never reads or drags the frame of a window that the system still moves, such as a corner that would land on the edge of the screen and send the app home.
    func bringWindowToFront(file: StaticString = #filePath, line: UInt = #line) {
        app.activate()
        waitForWindowToRest(file: file, line: line)
    }

    // Waits until the window of the app rests where iPadOS places it, after the system moved or resized it.
    func waitForWindowToRest(file: StaticString = #filePath, line: UInt = #line) {
        let card = waitFor(windowCard, file: file, line: line)
        waitUntil("The window of the app does not come to rest where iPadOS places it.", file: file, line: line) {
            windowFrame == card.frame
        }
    }

    // Turns the device and waits until the window of the app turns with it and its rotation ends.
    func turnDevice(_ orientation: UIDeviceOrientation, file: StaticString = #filePath, line: UInt = #line) {
        XCUIDevice.shared.orientation = orientation
        let landscape = orientation.isLandscape
        waitUntil("The window of the app does not turn to \(landscape ? "landscape" : "portrait").", file: file, line: line) {
            let frame = windowFrame
            return (frame.width > frame.height) == landscape
        }
        RunLoop.current.run(until: Date().addingTimeInterval(1))
    }

    // The way iPadOS shows windows that the test chose last, and whether the test moved or resized the window of the app, which the end of the test gives back.
    var multitasking: Multitasking?
    var changedWindow = false

    // Chooses how iPadOS shows windows in the settings of the system until the test ends. Each change that a test makes registers a teardown block of its own that gives it back, so a failure that ends the test or another teardown block never leaves the iPad changed.
    func setMultitasking(_ mode: Multitasking) {
        let previous = chooseMultitasking(mode)
        if multitasking == nil {
            addTeardownBlock { [self] in
                chooseMultitasking(previous)
            }
        }
        multitasking = mode
    }

    // Chooses how iPadOS shows windows in the settings of the system, returns the way it showed them before and brings the app back to the front.
    @discardableResult
    func chooseMultitasking(_ mode: Multitasking) -> Multitasking {
        let settings = Self.settings
        settings.launch()
        let section = settings.buttons["com.apple.settings.multitaskingAndGestures"]
        waitFor(section).tap()
        let options = Multitasking.allCases.map { settings.staticTexts[$0.rawValue] }
        waitFor(options[0])
        // The mark of the chosen way sits just before its name.
        let mark = settings.images["checkmark.circle.fill"].frame
        let previous = Multitasking.allCases[options.indices.min { abs(options[$0].frame.minX - mark.maxX) < abs(options[$1].frame.minX - mark.maxX) }!]
        options[Multitasking.allCases.firstIndex(of: mode)!].tap()
        settings.terminate()
        bringWindowToFront()
        return previous
    }

    // Picks one of the arrangements that the window controls of iPadOS offer from a long press on their zoom button, such as "Left", "Right" or "Fill", until the test ends. A window tiled to one half waits beside the Home Screen, which offers the other half to a second app and keeps the controls of the window hidden, so the app comes back to the front, as a tap on its window does.
    func arrangeWindow(_ arrangement: String) {
        restoreWindowWhenTheTestEnds()
        let system = Self.system
        waitFor(system.descendants(matching: .any)["window-controls:\(identifier!)"].firstMatch).tap()
        waitFor(system.buttons["Zoom-button"]).press(forDuration: 1)
        waitFor(system.buttons[arrangement]).tap()
        bringWindowToFront()
    }

    // Drags the bottom right corner of the window of the app by the distance in points, which resizes the window until the test ends, and waits until the window rests at its new size.
    func resizeWindow(by distance: CGVector) {
        restoreWindowWhenTheTestEnds()
        let frame = windowFrame
        let screen = Self.system.coordinate(withNormalizedOffset: .zero)
        let corner = screen.withOffset(CGVector(dx: frame.maxX - 4, dy: frame.maxY - 4))
        corner.press(forDuration: 0.5, thenDragTo: corner.withOffset(distance))
        waitForWindowToRest()
    }

    // Registers once a teardown block that makes the window fill the screen again in Windowed Apps, which iPadOS remembers for the next time it shows windows that way. The block runs before the one that gives back the way iPadOS showed windows, since a test chooses that way before it changes the window.
    func restoreWindowWhenTheTestEnds() {
        if changedWindow {
            return
        }

        changedWindow = true
        addTeardownBlock { [self] in
            if multitasking != .windowedApps {
                setMultitasking(.windowedApps)
            }
            arrangeWindow("Fill")
        }
    }
#endif
}
