package com.haylen.app.uitests

import org.junit.Test

// PLG-008: a native screen of the plugin covers the whole app, which halts until its Close button ends the cover.
class CoverTests : TestProjectCase() {
    override val code = "PLG-008"

    @Test
    fun theNativeScreenHaltsTheAppUntilItCloses() {
        tap("Show the native screen")
        tapButton("Close")
        expectCheck("The native screen closes", containing = "answered once Close closed it")
        expectCheck("The call \"haylen.appCovered()\" returns \"true\" while it shows")
        expectCheck("No update runs while covered")
        expectCheck("The events \"appInactive\" and \"appActive\" arrive")
    }
}
