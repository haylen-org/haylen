import XCTest

#if os(visionOS)
// XRS-002: the session "immersiveVr" of visionOS shows in an immersive space of the system next to the window of the app, whose buttons open and close it.
class ImmersiveSpaceTests: TestProjectCase {
    override var code: String {
        "XRS-002"
    }

    // The second session proves that the first one left nothing open, since the runtime runs one space at a time.
    func testAnImmersiveSpaceDrawsBothEyesAndOpensAgainOnceItClosed() throws {
        waitFor(element("Immersive sessions are \"granted\"."))
        for session in 1...2 {
            tap("Open an immersive session")
            waitFor(element("The session runs on the runtime \"compositorServices\"."))
            waitFor(element(startingWith: "The session is \"focused\" with 2 views "))
            try saveSpaceScreenshot("immersive-space-\(session)")

            tap("Close the session")
            waitFor(element("No immersive session is open."))
        }
    }
}
#endif
