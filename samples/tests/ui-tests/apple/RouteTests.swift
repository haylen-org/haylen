import XCTest

#if os(iOS)
// GUI-037: a link opens the place, the chat and the sheet that its route names, and the sheet leaves with a tap beside it.
class RouteTests: TestProjectCase {
    override var code: String {
        "GUI-037"
    }

    func testEachLinkOpensWhatItsRouteNames() throws {
        tap("haylendemo://place/harbor?zoom=3")
        waitFor(element("Zoom 3, from the query of the link."))
        tap("haylendemo://chat/ana")
        waitFor(element("Chat with ana"))

        tap("haylendemo://post")
        waitFor(element("A sheet that a link presented."))
        try saveScreenshot("routes-sheet")
        tapBeside()
        waitUntilGone("A sheet that a link presented.")
        waitFor(element("Chat with ana"))

        tap("haylendemo://nowhere/7")
        waitFor(element("No route matches \"haylendemo://nowhere/7\", so the app stays as it is."))
    }
}
#endif
