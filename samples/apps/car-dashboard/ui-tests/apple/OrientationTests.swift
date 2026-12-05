import XCTest

#if os(iOS)
class OrientationTests: HaylenUITestCase {
    override func tearDownApp() throws {
        XCUIDevice.shared.orientation = .portrait
        try super.tearDownApp()
    }

    func testTheDashboardTurnsWithTheDevice() throws {
        waitFor(element("Navigation"))
        turnDevice(.landscapeLeft)
        waitFor(element("Increase driver temperature"))
        try saveScreenshot("landscape")
        turnDevice(.portrait)
        waitFor(element("Increase driver temperature"))
        try saveScreenshot("portrait")
    }

    func testTheDashboardControlsOpenWorkingViews() throws {
        turnDevice(.landscapeLeft)
        tap("Zoom in")
        tap("Zoom out")
        tap("Change map orientation")
        tap("Choose destination")
        waitFor(element("Lakeside Park"))
        try saveScreenshot("navigation-tab")
        tap("Lakeside Park")
        waitFor(element("Navigation"))

        tap("Decrease driver temperature")
        tap("Increase driver temperature")
        tap("Passenger seat heating")
        tap("Driver automatic climate")

        tap("Music")
        waitFor(element("Night Drive"))
        try saveScreenshot("music-tab")
        tap("Play")
        waitFor(element("Pause"))
        tap("Next")
        waitFor(element("Horizon Line"))
        tap("Pause")
        waitFor(element("Play"))
        tap("Close")

        tap("Phone")
        waitFor(element("Select a contact"))
        try saveScreenshot("phone-tab")
        tap("Call Roadside Assistance")
        waitFor(element(startingWith: "Roadside Assistance · "))
        tap("Hang up")
        waitFor(element("Select a contact"))
        tap("Close")

        tap("Settings")
        waitFor(element("Eco mode"))
        try saveScreenshot("settings-tab")
        tap("Increase cruise speed")
        waitFor(element("Cruise · 105 km/h"))
        tap("Pause driving")
        tap("Close")
        try saveScreenshot("controls")

        tap("Apps")
        waitFor(element("Reset Trip A"))
        try saveScreenshot("apps-tab")
        tap("Reset Trip A")
        waitFor(element("Trip A · 0.0 km"))
        tap("Close")
    }
}
#endif
