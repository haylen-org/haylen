import XCTest

// The way into the sky: the menu starts a flight against bots, from a tap, or on the Apple TV from the select button of the remote, and the heads-up display tells the rank of the pilot.
class StartTests: HaylenUiTestCase {
    func testTrainingPutsThePilotInTheSky() throws {
        activate("Training")
        waitFor(element(matching: "Rank \\d+, .*"))
        try saveScreenshot("sky")
    }
}
