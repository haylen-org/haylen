import XCTest

// PLG-019: the fake store lists its products, a purchase answers once the native sheet buys or cancels it, and the kept product comes back as a restored purchase.
class StoreTests: TestProjectCase {
    override var code: String {
        "PLG-019"
    }

    func testPurchasesAnswerAndTheKeptOneComesBack() throws {
        expectCheck("The store lists its products", containing: "holds 3 products")

        // The remote of the TV starts on "Restore the purchases", and the products lie left of it, one under the other. The purchase sheet is an alert, whose buttons tvOS nests in buttons of the same label.
        activate("0.99 USD", after: [.left])
        activate(app.alerts.buttons["Buy for 0.99 USD"].firstMatch)
        expectCheck("The purchase of \"coins.small\" answers", containing: "bought it in the transaction")

        activate("9.99 USD", after: [.down])
        activate(app.alerts.buttons["Cancel"].firstMatch)
        expectCheck("The purchase of \"coins.large\" answers", containing: "The person cancelled")

        activate("2.99 USD", after: [.down])
        activate(app.alerts.buttons["Buy for 2.99 USD"].firstMatch)
        expectCheck("The purchase of \"ads.remove\" answers", containing: "bought it in the transaction")
        activate("Restore the purchases", after: [.right, .up])
        expectCheck("The kept purchases come back", containing: "The device keeps \"ads.remove\".")
        expectCheck("The event \"purchaseUpdated\" reports each transaction")
        try saveScreenshot("store")
    }
}
