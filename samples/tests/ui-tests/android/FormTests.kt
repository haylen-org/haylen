package com.haylen.app.uitests

import android.os.Build
import androidx.test.uiautomator.By
import androidx.test.uiautomator.UiObject2
import org.junit.After
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Test

// TXT-019: the fields of the sign in form name what they hold to the password managers of the system, so the saved sign in of the password manager of the UI tests fills the email and the password of the form.
class FormTests : TestProjectCase() {
    companion object {
        const val SERVICE = "com.haylen.app.uitests.TestAutofillService"
    }

    override val code = "TXT-019"

    // The autofill service of the device before the test, which the test gives back.
    private var previousService = ""

    // The password manager of the UI tests answers through the fields and presentations of Android 13, so the test runs from API level 33.
    @Before
    fun useTheTestPasswordManager() {
        assumeTrue("The password manager of the UI tests answers through the autofill API of Android 13 and later.", Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU)
        previousService = device.executeShellCommand("settings get secure autofill_service").trim()
        device.executeShellCommand("settings put secure autofill_service ${instrumentation.context.packageName}/$SERVICE")

        // The first field edits as the test opens and asks the password manager of that moment, so the app starts again with the one of the UI tests.
        device.executeShellCommand("am force-stop $identifier")
        launchApp(launchArguments)
        waitForTest()
    }

    @After
    fun restoreThePasswordManager() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
            return
        }

        if (previousService.isEmpty() || previousService == "null") {
            device.executeShellCommand("settings delete secure autofill_service")
        } else {
            device.executeShellCommand("settings put secure autofill_service $previousService")
        }
    }

    @Test
    fun aSavedSignInFillsTheForm() {
        // The first field edits as the test opens, so the password manager offers the sign in at once, and a tap beside its offer would close it.
        waitFor(By.text(TestAutofillService.PRESENTATION), "the saved sign in that the password manager offers").click()

        // The keyboard covers the password on a phone in landscape, so the back button hides it, as a person does to look at the form. The offer of the password manager holds the input focus until it left, and would take the button.
        waitForInputFocus()
        waitForKeyboard()
        device.pressBack()
        waitUntil("The keyboard stays open after the back button.") { !isKeyboardShown() }

        var shownEmail: String? = null
        var shownPassword: String? = null
        val filled = poll {
            shownEmail = labelOf(signInField(0))
            shownPassword = labelOf(signInField(1))
            shownEmail == TestAutofillService.USERNAME && shownPassword?.length == TestAutofillService.PASSWORD.length
        }
        assertTrue("The sign in form holds \"$shownEmail\" and \"$shownPassword\" instead of the saved sign in. ${describeScreen()}", filled)
        saveScreenshot("form-autofilled")
    }

    // A field of the sign in form, the first form of the test, by its place among the fields of the screen.
    private fun signInField(index: Int): UiObject2 {
        var fields = emptyList<UiObject2>()
        assertTrue("The screen shows no field of the sign in form. ${describeScreen()}", poll {
            fields = device.findObjects(By.clazz("android.widget.EditText"))
            fields.size > index
        })
        return fields[index]
    }
}
