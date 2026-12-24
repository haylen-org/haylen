import XCTest

#if os(iOS)
// GUI-035: the screens of a small app change under the finger while its bars stay: a stack goes deeper and back to its root, a flow in a sheet keeps the stack under it, and a chat opens beside the list of its people.
class NavigationTests: TestProjectCase {
    override var code: String {
        "GUI-035"
    }

    func testAFlowInASheetKeepsTheStackUnderIt() throws {
        let harbor = waitFor(element(startingWith: "Harbor"))
        bringIntoView(harbor)
        harbor.tap()
        waitFor(element(startingWith: "Tab places, 2 screens"))
        tap("Open the next place")
        waitFor(element(startingWith: "Tab places, 3 screens"))

        tap("New post")
        waitFor(element("Step 1 of 3"))
        tap("Next")
        waitFor(element("Step 2 of 3"))
        try saveScreenshot("navigation-flow")
        tap("Cancel")
        waitUntilGone("Step 2 of 3")

        waitFor(element(startingWith: "Tab places, 3 screens"))
        tap("Back to the first place")
        waitFor(element(startingWith: "Tab places, 1 screen"))
    }

    func testAChatOpensBesideTheListOfPeople() throws {
        tap("Messages")
        waitFor(element(startingWith: "No chat open"))
        let person = waitFor(element(startingWith: "Ana"))
        bringIntoView(person)
        person.tap()
        waitFor(element("Chat with Ana"))
        XCTAssertFalse(waitFor(element(startingWith: "Bruno")).frame.isEmpty, "The list of people leaves as the chat opens.")
        try saveScreenshot("navigation-split")
    }
}
#endif
