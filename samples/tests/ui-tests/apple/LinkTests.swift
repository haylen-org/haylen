import XCTest

#if !os(tvOS)
// GUI-014: a link of a rich text reaches screen readers as a link of its own, read by the words it covers, and a tap on its element follows it.
class LinkTests: TestProjectCase {
    override var code: String {
        "GUI-014"
    }

    func testTheElementOfALinkFollowsIt() throws {
        let manual = waitFor(app.links["manual"])
        manual.tap()
        waitFor(element("Followed the link \"manual\"."))
        try saveScreenshot("rich-text-link")
    }
}
#endif
