package com.haylen.app.uitests

import org.junit.Test

// PLG-019: the fake store lists its products, a purchase answers once the native dialog buys or cancels it, and the kept product comes back as a restored purchase.
class StoreTests : TestProjectCase() {
    override val code = "PLG-019"

    @Test
    fun purchasesAnswerAndTheKeptOneComesBack() {
        expectCheck("The store lists its products", containing = "holds 3 products")
        tap("0.99 USD")
        tapButton("Buy for 0.99 USD")
        expectCheck("The purchase of \"coins.small\" answers", containing = "bought it in the transaction")

        tap("9.99 USD")
        tapButton("Cancel")
        expectCheck("The purchase of \"coins.large\" answers", containing = "The person cancelled")

        tap("2.99 USD")
        tapButton("Buy for 2.99 USD")
        expectCheck("The purchase of \"ads.remove\" answers", containing = "bought it in the transaction")
        tap("Restore the purchases")
        expectCheck("The kept purchases come back", containing = "The device keeps \"ads.remove\".")
        expectCheck("The event \"purchaseUpdated\" reports each transaction")
        saveScreenshot("store")
    }
}
