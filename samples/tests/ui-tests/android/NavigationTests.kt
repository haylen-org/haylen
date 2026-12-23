package com.haylen.app.uitests

import org.junit.Test

// GUI-035: the back button goes through the layers of a small app from the top, the steps of a flow in a sheet, the sheet, the screens of the stack and the first tab, before it leaves the test.
class NavigationTests : TestProjectCase() {
    override val code = "GUI-035"

    @Test
    fun backGoesThroughEveryLayerFromTheTop() {
        waitForStart("Harbor")
        checkNotNull(elementStartingWith("Harbor")).click()
        waitForStart("Tab places, 2 screens")
        tap("Open the next place")
        waitForStart("Tab places, 3 screens")

        tap("New post")
        waitFor("Step 1 of 3")
        tap("Next")
        waitFor("Step 2 of 3")
        saveScreenshot("navigation-layers")

        goBack()
        waitFor("Step 1 of 3")
        goBack()
        waitUntilGone("Step 1 of 3")
        waitForStart("Tab places, 3 screens")
        goBack()
        waitForStart("Tab places, 2 screens")
        goBack()
        waitForStart("Tab places, 1 screen")
        goBack()
        waitForList("GUI", "Interface")
    }

    @Test
    fun backGoesToTheFirstTabBeforeItLeaves() {
        tap("Messages")
        waitForStart("Tab messages, 1 screen in its stack, back goes back in the app")
        goBack()
        waitForStart("Tab places, 1 screen in its stack, back goes to the list of tests")
    }
}
