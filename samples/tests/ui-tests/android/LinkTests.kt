package com.haylen.app.uitests

import androidx.test.uiautomator.By
import org.junit.Test

// GUI-014: a link of a rich text reaches TalkBack as a text of its own that activates, read by the words it covers, and a tap on its element follows it.
class LinkTests : TestProjectCase() {
    override val code = "GUI-014"

    @Test
    fun theElementOfALinkFollowsIt() {
        val manual = waitFor(By.desc("manual").clazz("android.widget.TextView").clickable(true), "the link \"manual\"")
        manual.click()
        waitFor("Followed the link \"manual\".")
        saveScreenshot("rich-text-link")
    }
}
