package com.haylen.app.uitests

import android.app.NotificationManager
import android.content.Intent
import android.content.pm.PackageManager
import android.graphics.Bitmap
import android.graphics.Point
import android.graphics.Rect
import android.location.Location
import android.location.LocationManager
import android.location.provider.ProviderProperties
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.view.InputDevice
import android.view.MotionEvent
import android.view.accessibility.AccessibilityWindowInfo
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.Configurator
import androidx.test.uiautomator.Direction
import androidx.test.uiautomator.StaleObjectException
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import java.io.File
import java.util.regex.Pattern
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Rule
import org.junit.rules.TestRule
import org.junit.runners.model.Statement

// The base of the UI tests of a Haylen app on Android. The command "haylen app test" installs the app and names it to the instrumentation of the runner, and each test starts it again with the launch arguments of its class. The GUIs of the app expose their components to the tests through the accessibility tree, each as a node whose content description is the text it shows, a text field as a node whose hint is its label and whose text is its value, and native views show their text.
abstract class HaylenUiTestCase {
    companion object {
        const val TIMEOUT = 60_000L
        const val POLL = 250L
        // The time between two samples of a finger, as a panel of 120 hertz reports them.
        const val SAMPLE_MILLISECONDS = 8
        // The extra of the launch intent that the engine reads its launch arguments from.
        const val ARGUMENTS_EXTRA = "dev.haylen.arguments"
        // The package of the resources of the permission controller, which shows the dialogs and the settings of the permissions, and keeps this name on the devices with the services of Google too.
        const val PERMISSION_CONTROLLER = "com.android.permissioncontroller"
        // How often a simulated location reaches the system, the way a receiver reports its fixes.
        const val LOCATION_INTERVAL = 500L
        // The longest that UI Automator waits for the screen to settle before a search or a tap.
        const val IDLE_TIMEOUT = 1_000L
        // The milliseconds between two letters that a person types.
        const val TYPING_PACE = 150L
        // The status of the report of the instrumentation that asks "haylen app test" to turn the emulator, with the key of the rotation of the display it asks for. The code differs from the codes of the test runner, which report the start and the end of each test.
        const val TURN_STATUS = 2
        const val TURN_KEY = "haylenTurn"
        // The API levels of Android 16 and 17, whose window manager can leave the keyboard of the system off the screen after the display turns, as "docs/ui/text-input.md" describes.
        val KEYBOARD_TURN_DEFECTS = setOf(36, 37)
        // The state of the keyboard of the system in the report of the input method service, "dumpsys input_method", which every version of Android from Android 8.1 prints in this form, once for each user from Android 16.
        val KEYBOARD_STATE = Regex("mInputShown=(true|false)")
        // The sections of the report of the window of the app, "dumpsys activity <package>", that tell how the app sees the keyboard: its view root with its frames, the choreographer of its main thread, its insets with the state of the keyboard, the view that has the focus and the messages that wait on its main thread.
        val APP_SECTIONS = listOf("ViewRoot:", "Choreographer:", "InsetsController:", "View Hierarchy:", "Looper (main")
    }

    val instrumentation = InstrumentationRegistry.getInstrumentation()
    val device: UiDevice = UiDevice.getInstance(instrumentation)

    init {
        // UI Automator waits for the screen to settle before each search and each tap, which lets the animation of a dialog of the system end before a tap reaches it. The engine draws every frame and its accessibility tree follows live values, such as a count of camera frames, so the app never settles, and the wait stays short while the tests wait for what they check.
        Configurator.getInstance().waitForIdleTimeout = IDLE_TIMEOUT
    }
    // The meta-data of the test APK names the app it drives, which "haylen app test" writes into it.
    val identifier: String = instrumentation.context.packageManager.getApplicationInfo(instrumentation.context.packageName, PackageManager.GET_META_DATA).metaData?.getString("haylenUiApp")
        ?: error("Build the UI tests with \"haylen app test\", which names the app they drive.")

    // The launch arguments of the app, which it reads through "haylen.launchArguments". A test class overrides it to start the app somewhere, such as on one screen.
    open val launchArguments: List<String> = emptyList()

    // The runtime permissions that the app loses before it starts, such as "android.permission.CAMERA", so their dialogs show again whatever a test before asked.
    open val revokedPermissions: List<String> = emptyList()

    // The runtime permissions that the app holds before it starts, such as "android.permission.ACCESS_LOCAL_NETWORK", for a test that is about something else than their dialogs.
    open val grantedPermissions: List<String> = emptyList()

    // Whether each test starts the app from its launcher. A test class that starts the app another way, such as by binding a service of the app, turns it off.
    open val startsApp: Boolean = true

    // Every test starts from the home screen, which also closes the notification shade that a test before may have left open over the app.
    @Before
    fun launch() {
        device.pressHome()
        device.executeShellCommand("am force-stop $identifier")
        for (permission in revokedPermissions) {
            device.executeShellCommand("pm revoke $identifier $permission")
            device.executeShellCommand("pm clear-permission-flags $identifier $permission user-set user-fixed")
        }
        for (permission in grantedPermissions) {
            device.executeShellCommand("pm grant $identifier $permission")
        }

        if (startsApp) {
            launchApp(launchArguments)
        }
    }

    private var simulatedLocation: Thread? = null

    // Every test ends the app, and a test that fails first keeps a picture of the window of the app as the failure left it, named after the test, so a run that nobody watched shows what the screen held, and the log of the system since the test started, which the device drops as the tests after it write theirs.
    @get:Rule
    val ending = TestRule { base, description ->
        object : Statement() {
            override fun evaluate() {
                val started = System.currentTimeMillis()
                try {
                    base.evaluate()
                } catch (failure: Throwable) {
                    saveReport("failed-${description.methodName}-log", logSince(started, "main,system,crash,events"))
                    val window = device.findObject(By.pkg(identifier).depth(0))
                    if (window != null) {
                        saveWindow(window, "failed-${description.methodName}")
                    }
                    saveKeyboardReports("failed-${description.methodName}")
                    throw failure
                } finally {
                    stop()
                }
            }
        }
    }

    private fun stop() {
        device.executeShellCommand("am force-stop $identifier")
        stopSimulatingLocation()
    }

    // Reports the place as the fixes of the GPS and the network providers until the test ends, through test providers that the operation "android:mock_location" lets the runner add.
    fun simulateLocation(latitude: Double, longitude: Double) {
        device.executeShellCommand("appops set ${instrumentation.context.packageName} android:mock_location allow")
        val locations = instrumentation.context.getSystemService(LocationManager::class.java)
        val providers = listOf(LocationManager.GPS_PROVIDER, LocationManager.NETWORK_PROVIDER)
        for (provider in providers) {
            locations.addTestProvider(provider, false, false, false, false, true, true, true, ProviderProperties.POWER_USAGE_LOW, ProviderProperties.ACCURACY_FINE)
            locations.setTestProviderEnabled(provider, true)
        }
        simulatedLocation = Thread {
            while (!Thread.currentThread().isInterrupted) {
                for (provider in providers) {
                    locations.setTestProviderLocation(provider, fix(provider, latitude, longitude))
                }
                try {
                    Thread.sleep(LOCATION_INTERVAL)
                } catch (interrupted: InterruptedException) {
                    return@Thread
                }
            }
        }.apply { start() }
    }

    private fun fix(provider: String, latitude: Double, longitude: Double): Location {
        val location = Location(provider)
        location.latitude = latitude
        location.longitude = longitude
        location.accuracy = 1f
        location.time = System.currentTimeMillis()
        location.elapsedRealtimeNanos = SystemClock.elapsedRealtimeNanos()
        return location
    }

    private fun stopSimulatingLocation() {
        val thread = simulatedLocation ?: return
        thread.interrupt()
        thread.join()
        simulatedLocation = null
        val locations = instrumentation.context.getSystemService(LocationManager::class.java)
        for (provider in listOf(LocationManager.GPS_PROVIDER, LocationManager.NETWORK_PROVIDER)) {
            locations.removeTestProvider(provider)
        }
    }

    // Starts the app from its launcher intent with the launch arguments and waits until its window shows.
    fun launchApp(arguments: List<String>) {
        startApp(arguments)
        waitForApp()
    }

    // Starts the app from its launcher intent with the launch arguments and returns at once.
    fun startApp(arguments: List<String>) {
        val context = instrumentation.context
        val intent = context.packageManager.getLaunchIntentForPackage(identifier) ?: error("The app \"$identifier\" is not installed.")
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
        if (arguments.isNotEmpty()) {
            intent.putExtra(ARGUMENTS_EXTRA, arguments.toTypedArray())
        }
        context.startActivity(intent)
    }

    fun waitForApp() {
        assertTrue("The app \"$identifier\" does not show.", device.wait(Until.hasObject(By.pkg(identifier).depth(0)), TIMEOUT))
    }

    // The node whose content description or text is the label, or the text field whose hint it is, the first that the screen shows.
    fun element(label: String): UiObject2? = device.findObject(By.desc(label)) ?: device.findObject(By.text(label)) ?: device.findObject(By.hint(label))

    // The node whose content description or text starts with the text, such as a line of a log that ends with a value the test does not know.
    fun elementStartingWith(prefix: String): UiObject2? = device.findObject(By.descStartsWith(prefix)) ?: device.findObject(By.textStartsWith(prefix)) ?: device.findObject(By.hintStartsWith(prefix))

    // The content description of the node, or the text of a native view, or null without a node or once its element left the accessibility tree of the app after the search found it, which a later search finds anew if it comes back.
    fun labelOf(node: UiObject2?): String? {
        return try {
            node?.contentDescription ?: node?.text
        } catch (stale: StaleObjectException) {
            null
        }
    }

    // The part of the node that shows, or nothing for a node that left the screen or the tree.
    fun shownBounds(node: UiObject2?): Rect? {
        val bounds = try {
            node?.visibleBounds
        } catch (stale: StaleObjectException) {
            null
        }
        return bounds?.takeUnless { it.isEmpty }
    }

    // Waits until the screen shows a node whose label starts with the text, and returns the label.
    fun waitForStart(prefix: String, timeout: Long = TIMEOUT): String {
        var found: String? = null
        waitUntil("The screen shows nothing that starts with \"$prefix\" after ${timeout / 1000} seconds.", timeout) {
            found = labelOf(elementStartingWith(prefix))
            found != null
        }
        return found!!
    }

    // The node whose content description or text matches the regular expression, or the text field whose hint does.
    fun element(pattern: Pattern): UiObject2? = device.findObject(By.desc(pattern)) ?: device.findObject(By.text(pattern)) ?: device.findObject(By.hint(pattern))

    fun waitFor(label: String, timeout: Long = TIMEOUT): UiObject2 {
        var found: UiObject2? = null
        waitUntil("The screen shows no \"$label\" after ${timeout / 1000} seconds.", timeout) {
            found = element(label)
            found != null
        }
        return found!!
    }

    fun waitFor(pattern: Pattern, timeout: Long = TIMEOUT): UiObject2 {
        var found: UiObject2? = null
        waitUntil("The screen shows nothing that matches \"${pattern.pattern()}\" after ${timeout / 1000} seconds.", timeout) {
            found = element(pattern)
            found != null
        }
        return found!!
    }

    fun waitFor(selector: BySelector, description: String, timeout: Long = TIMEOUT): UiObject2 {
        return device.wait(Until.findObject(selector), timeout) ?: throw AssertionError("The screen does not show $description after ${timeout / 1000} seconds. ${describeScreen()}")
    }

    fun tap(label: String) {
        tap("\"$label\"") { element(label) }
    }

    fun tap(pattern: Pattern) {
        tap("text that matches \"${pattern.pattern()}\"") { element(pattern) }
    }

    // Taps the node that the search finds. A list that builds its rows again between the search and the tap, such as one that filters as the person types, gives the row a new node, which the next search finds.
    private fun tap(description: String, find: () -> UiObject2?) {
        waitUntil("The screen shows no $description to tap after ${TIMEOUT / 1000} seconds.") {
            try {
                find()?.click() != null
            } catch (stale: StaleObjectException) {
                false
            }
        }
    }

    // Taps the native button with the text, which the theme of Android may show in capitals, such as the buttons of a dialog.
    fun tapButton(label: String) {
        waitFor(Pattern.compile(Pattern.quote(label), Pattern.CASE_INSENSITIVE)).click()
    }

    // Moves a finger over the screen in the time, or holds it in place, as the panel of a phone reports it: a press, a sample at each step and a lift where the last sample lay. The samples carry the times of the movement and wait for nothing, so an app that draws few frames hears the same finger as a quick one. The command "input swipe" of the system waits until the app took each event, so an app that takes longer for the press than the swipe lasts receives only a press and a lift far apart, which no finger does and which scrolls no list.
    fun swipe(fromX: Int, fromY: Int, toX: Int, toY: Int, milliseconds: Int) {
        val start = SystemClock.uptimeMillis()
        val steps = maxOf(1, milliseconds / SAMPLE_MILLISECONDS)
        injectTouch(MotionEvent.ACTION_DOWN, start, start, fromX.toFloat(), fromY.toFloat())

        for (step in 1..steps) {
            val time = start + milliseconds * step / steps
            val share = step.toFloat() / steps
            Thread.sleep(maxOf(0L, time - SystemClock.uptimeMillis()))
            injectTouch(MotionEvent.ACTION_MOVE, start, time, fromX + (toX - fromX) * share, fromY + (toY - fromY) * share)
        }
        injectTouch(MotionEvent.ACTION_UP, start, start + milliseconds, toX.toFloat(), toY.toFloat())
    }

    // Hands the system one event of a finger with the time that it happened, without a wait for the app.
    private fun injectTouch(action: Int, start: Long, time: Long, x: Float, y: Float) {
        val event = MotionEvent.obtain(start, time, action, x, y, 0)
        event.source = InputDevice.SOURCE_TOUCHSCREEN
        val injected = instrumentation.uiAutomation.injectInputEvent(event, false)
        event.recycle()
        assertTrue("The system refused the finger at $x, $y.", injected)
    }

    // Checks the condition four times a second until it holds or the time ends, and returns whether it held.
    fun poll(timeout: Long = TIMEOUT, condition: () -> Boolean): Boolean {
        val deadline = System.currentTimeMillis() + timeout
        while (!condition()) {
            if (System.currentTimeMillis() > deadline) {
                return false
            }

            Thread.sleep(POLL)
        }
        return true
    }

    // Waits until the condition holds and fails with the message when it never does.
    fun waitUntil(message: String, timeout: Long = TIMEOUT, condition: () -> Boolean) {
        if (!poll(timeout, condition)) {
            fail("$message ${describeScreen()}")
        }
    }

    // Lists what the screen shows when a wait fails, the resource id, the text and the content description of every node that has one, so the report of a run on a machine that nobody watches, such as continuous integration, tells why.
    fun describeScreen(): String {
        val nodes = mutableListOf<String>()
        for (node in device.findObjects(By.pkg(Pattern.compile(".*")))) {
            val described = try {
                listOfNotNull(node.resourceName, node.text, node.contentDescription).filter { it.isNotEmpty() }
            } catch (stale: StaleObjectException) {
                emptyList()
            }
            if (described.isNotEmpty()) {
                nodes.add(described.joinToString(" "))
            }
        }
        return "The screen shows ${nodes.size} nodes: ${nodes.joinToString(" | ") { "\"$it\"" }}."
    }

    // Taps the button of the permission dialog of the system with one of the resource ids of the permission controller, such as "permission_allow_foreground_only_button", "permission_allow_button" or "permission_deny_button". The dialog names a button by the state of the permission, such as "permission_deny_and_dont_ask_again_button" for a refusal that the person made before, so a test names every id of the answer.
    fun answerPermission(vararg buttons: String) {
        val answer = findInDialog(permissionControl(*buttons), "a button ${buttons.joinToString(" or ") { "\"$it\"" }} of a permission dialog")
        waitForFocusedWindow(*buttons)
        answer.click()
        assertTrue("The permission dialog stays after the tap.", device.wait(Until.gone(permissionControl(*buttons)), TIMEOUT))
    }

    // Waits until a window of the app has the input focus, which a popup of the system over it, such as the offer of a password manager, gives back only a while after it left.
    fun waitForInputFocus() {
        waitUntil("The window of the app does not take the input focus after ${TIMEOUT / 1000} seconds.") {
            instrumentation.uiAutomation.windows.any { window -> window.isFocused && window.root?.packageName == identifier }
        }
    }

    // Waits until the window that holds a control of the permission controller with one of the resource ids has the input focus. A dialog shows its buttons before its window takes input, and a tap meanwhile goes to the activity under it, which drops it.
    private fun waitForFocusedWindow(vararg ids: String) {
        waitUntil("The window of the permission dialog does not take the input focus after ${TIMEOUT / 1000} seconds.") {
            instrumentation.uiAutomation.windows.any { window -> window.isFocused && holdsControl(window, ids) }
        }
    }

    private fun holdsControl(window: AccessibilityWindowInfo, ids: Array<out String>): Boolean {
        val root = window.root ?: return false
        return ids.any { id -> root.findAccessibilityNodeInfosByViewId("$PERMISSION_CONTROLLER:id/$id").isNotEmpty() }
    }

    // Waits for a control of the permission dialog of the system, scrolling the dialog toward it, since a dialog on a phone held in landscape shows its buttons only below the part that scrolls, such as the choice of a precise or an approximate location.
    private fun findInDialog(selector: BySelector, description: String): UiObject2 {
        var found: UiObject2? = null
        waitUntil("The screen does not show $description after ${TIMEOUT / 1000} seconds.") {
            found = device.findObject(selector)
            if (found == null) {
                scrollDialog()
            }
            found != null
        }
        return found!!
    }

    // Scrolls the content of the permission dialog of the system that shows, if it scrolls.
    private fun scrollDialog() {
        val dialog = device.findObject(permissionControl("grant_dialog")) ?: return
        val content = try {
            dialog.findObject(By.scrollable(true))
        } catch (stale: StaleObjectException) {
            null
        }
        content?.scroll(Direction.DOWN, 1f)
    }

    // The control of the permission controller with one of the resource ids, in a dialog or on a page of the settings of a permission.
    fun permissionControl(vararg ids: String): BySelector = By.res(Pattern.compile("${Pattern.quote(PERMISSION_CONTROLLER)}:id/(${ids.joinToString("|")})"))

    // Opens the notification shade and taps the notification whose text holds the words, which brings the app to the front or launches it. Do Not Disturb, which the person may set or schedule, can hide every notification from the shade, and the test then fails with that reason instead of a notification that never shows.
    fun tapNotification(text: String) {
        assertFalse("Do Not Disturb hides the notifications from the notification shade of the device, so the test cannot tap one. Run it again once Do Not Disturb is off.", hidesNotifications())
        device.openNotification()
        waitFor(By.textContains(text), "a notification with \"$text\"").click()
        waitForApp()
    }

    // Waits until the notification whose text holds the words is in the notification shade, and closes the shade again, so a test knows that the app posted it, such as before it ends the app.
    fun waitForNotification(text: String) {
        assertFalse("Do Not Disturb hides the notifications from the notification shade of the device, so the test cannot see one. Run it again once Do Not Disturb is off.", hidesNotifications())
        device.openNotification()
        waitFor(By.textContains(text), "a notification with \"$text\"")
        device.pressBack()
        assertTrue("The notification shade stays open after the back button.", device.wait(Until.gone(By.textContains(text)), TIMEOUT))
    }

    // Whether Do Not Disturb is on with the notifications hidden from the shade, which Android 9 and later let the person choose.
    private fun hidesNotifications(): Boolean {
        val notifications = instrumentation.context.getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P || notifications.currentInterruptionFilter == NotificationManager.INTERRUPTION_FILTER_ALL) {
            return false
        }

        val listSuppressed = notifications.notificationPolicy.suppressedVisualEffects and NotificationManager.Policy.SUPPRESSED_EFFECT_NOTIFICATION_LIST
        return listSuppressed != 0
    }

    // Whether the tests run on the Android emulator, which sets the property "ro.boot.qemu", and which lacks hardware such as a microphone that hears a room.
    fun isEmulator(): Boolean = device.executeShellCommand("getprop ro.boot.qemu").trim() == "1"

    // Turns the device as a person does, until the display takes the rotation, a quarter turn from 0 to 3 from the natural orientation of the device. An app that follows the sensor turns only with the device, never with the rotation that UI Automator sets, so the test asks "haylen app test" in a status of its report, and the run sets the accelerometer of the emulator through its console. A physical device turns only in the hands of a person, so the test skips there with that reason.
    fun turnDevice(rotation: Int) {
        assumeTrue("Turning the device needs the Android emulator, whose accelerometer the run sets from the computer, since nothing turns a physical device but a person.", isEmulator())
        instrumentation.sendStatus(TURN_STATUS, Bundle().apply { putString(TURN_KEY, rotation.toString()) })
        waitUntil("The display does not take the rotation $rotation after the run turned the emulator.") { device.displayRotation == rotation }
    }

    // Skips the rest of a test that needs the keyboard of the system on the screen after the display turned while it showed, on the versions of Android whose window manager can leave it off the screen then, in a plain native app as in a Haylen app.
    fun assumeKeyboardShowsAfterTurns() {
        assumeTrue("Android ${Build.VERSION.RELEASE} can leave the keyboard of the system off the screen after the display turns, in any app: the input method service and the window manager hold it shown while SurfaceFlinger composes its window at an alpha of 0, so a test cannot type after a turn on this version.", Build.VERSION.SDK_INT !in KEYBOARD_TURN_DEFECTS)
    }

    // Leaves the app for the home screen, which sends it to the background.
    fun goHome() {
        device.pressHome()
        assertTrue("The app stays in front after Home.", device.wait(Until.gone(By.pkg(identifier).depth(0)), TIMEOUT))
    }

    // Waits until the keyboard of the system shows its keys on the screen, so the keys that a test types or the back button that it presses reach the keyboard that a person would see. The input method service records the keyboard as shown as soon as it takes the request, while the window of the keyboard is still on its way, and a back button pressed in that moment can leave the system unable to show the keyboard for the next field. Android shows it while a hardware keyboard is attached only with the setting "show_ime_with_hard_keyboard", which "haylen app test" turns on for the run.
    fun waitForKeyboard() {
        val keys = keyboardKey()
        waitUntil("The keyboard of the system does not show its keys.") { isKeyboardShown() && device.hasObject(keys) }
    }

    // Taps the key of the keyboard of the system whose content description is the name, such as "o", "Space" or "Delete".
    fun pressKey(name: String) {
        tapAtOnce(waitFor(keyboardKey().desc(name), "the key \"$name\" of the keyboard").visibleCenter)
    }

    // Taps a point with a press and a release that carry the same time and reach the system together, as one queue that the system delivers in order, so a slow emulator never holds the finger down long enough for a long press, which a key of the keyboard reads as its second character.
    private fun tapAtOnce(point: Point) {
        val time = SystemClock.uptimeMillis()
        injectTouch(MotionEvent.ACTION_DOWN, time, time, point.x.toFloat(), point.y.toFloat())
        injectTouch(MotionEvent.ACTION_UP, time, time, point.x.toFloat(), point.y.toFloat())
    }

    // The keys of the keyboard of the system. Gboard names the view of each key by its place on the keyboard, such as "D09" for the ninth key of the top row of letters or "key_pos_space", while the suggestions above the keys have no name and take the word they offer as their description, so a suggestion that reads as a key, such as the word "l", never takes a tap.
    private fun keyboardKey(place: String = "([A-E]\\d{2}|key_pos_\\w+)"): BySelector {
        val keyboard = device.executeShellCommand("settings get secure default_input_method").trim().substringBefore("/")
        return By.res(Pattern.compile(Pattern.quote(keyboard) + ":id/" + place))
    }

    // Taps the key of a letter in the case of the letter. The keyboard shows the other case where it chose the shift by itself, such as capitals at the start of a sentence, so the shift key turns it first, as a person does.
    private fun pressLetter(letter: Char) {
        val either = Pattern.compile(Pattern.quote(letter.toString()), Pattern.CASE_INSENSITIVE)
        val key = waitFor(keyboardKey().desc(either), "the key \"$letter\" of the keyboard")
        if (labelOf(key) != letter.toString()) {
            tapAtOnce(waitFor(keyboardKey("key_pos_shift"), "the shift key of the keyboard").visibleCenter)
        }

        pressKey(letter.toString())
    }

    // Types the text with the keys of the keyboard of the system, one tap each, as a person types on a phone. Key events that a test injects go through the input method first, and one that it does not answer in time reaches the field as well, so the field would type it twice.
    fun type(text: String) {
        for (character in text) {
            if (character == ' ') pressKey("Space") else pressLetter(character)
        }
    }

    // Types a word of lowercase letters at the pace of a person. It finds every key before the first tap, since looking for a key takes longer than the pause that ends a step of undo.
    fun typeWord(word: String) {
        val keys = word.map { letter ->
            val either = Pattern.compile(Pattern.quote(letter.toString()), Pattern.CASE_INSENSITIVE)
            waitFor(keyboardKey().desc(either), "the key \"$letter\" of the keyboard")
        }
        val places = keys.map { key -> key.visibleCenter }
        if (labelOf(keys.first()) != word.take(1)) {
            tapAtOnce(waitFor(keyboardKey("key_pos_shift"), "the shift key of the keyboard").visibleCenter)
        }

        for (place in places) {
            tapAtOnce(place)
            Thread.sleep(TYPING_PACE)
        }
    }

    // Whether the keyboard of the system shows, as the input method service of the system records it. While the system turns the keyboard with the device, the window of the keyboard leaves the windows that accessibility services read and the tree of its nodes reads as empty for a moment, so only the service tells a keyboard that turns from a keyboard that closed.
    fun isKeyboardShown(): Boolean {
        val report = device.executeShellCommand("dumpsys input_method")
        val states = KEYBOARD_STATE.findAll(report).map { state -> state.groupValues[1] }.toList()
        if (states.isEmpty()) {
            throw AssertionError("The input method service of API level ${Build.VERSION.SDK_INT} reports no \"mInputShown\" in \"dumpsys input_method\", so the UI tests cannot tell whether the keyboard of the system shows on this version of Android.")
        }

        return "true" in states
    }

    // Brings the app back to the front the way its icon on the launcher does, which resumes its task without a new start.
    fun returnToApp() {
        val context = instrumentation.context
        val intent = context.packageManager.getLaunchIntentForPackage(identifier) ?: error("The app \"$identifier\" is not installed.")
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        context.startActivity(intent)
        waitForApp()
    }

    // Removes the task of the app from the recent apps, which the system does when a person swipes its card away, whatever the launcher draws, and ends the process once it holds no activity, as the system does when it needs the memory, so the next launch starts a new process. The alarms and notifications of the app stay, which a force stop would cancel.
    fun removeFromRecents() {
        device.pressHome()
        val recents = device.executeShellCommand("dumpsys activity recents")
        // Android 10 lists a task as "TaskRecord{3e246ca #13 A=<package> U=0 StackId=100 sz=1}" in the stack whose id "am stack remove" takes, and Android 12 and later list a root task as "Task{cd74af5 #550 type=standard A=10307:<package> U=0 visible=true ...}", whose own id it takes.
        val taskRecord = Regex("Recent #\\d+: TaskRecord\\{\\w+ #\\d+ A=${Regex.escape(identifier)} U=\\d+ StackId=(\\d+)").find(recents)
        val rootTask = Regex("Recent #\\d+: Task\\{\\w+ #(\\d+) type=standard A=\\d+:${Regex.escape(identifier)}[ }]").find(recents)
        val stack = (taskRecord ?: rootTask)?.groupValues?.get(1) ?: throw AssertionError("The recent apps hold no task of \"$identifier\".")
        device.executeShellCommand("am stack remove $stack")
        // Every version lists each activity of the system as "Hist #0: ActivityRecord{76b0bf u0 <package>/<activity> t113}".
        val activity = Regex("Hist\\s+#\\d+: ActivityRecord\\{\\w+ u\\d+ ${Regex.escape(identifier)}/")
        waitUntil("The activity of the app stays after its task left the recent apps.") {
            !activity.containsMatchIn(device.executeShellCommand("dumpsys activity activities"))
        }
        device.executeShellCommand("am kill $identifier")
        waitUntil("The process of the app stays after its task left the recent apps.") {
            device.executeShellCommand("pidof $identifier").isBlank()
        }
    }

    // Saves a picture of the window of the app, never the whole screen, as a PNG named after the text in the folder "ui-tests" of the files of the runner, which the run copies back.
    fun saveScreenshot(name: String) {
        saveWindow(waitFor(By.pkg(identifier).depth(0), "the window of the app"), name)
    }

    // The lines of the buffers of the log of the device, such as "main,events", since the time, in milliseconds of the clock of the device, which the log reads as seconds since the epoch.
    fun logSince(time: Long, buffers: String): List<String> {
        val since = "%d.%03d".format(time / 1_000, time % 1_000)
        return device.executeShellCommand("logcat -d -v threadtime -b $buffers -T $since").lines()
    }

    // Saves what each part of the system holds about the keyboard as the failure left it, next to the picture of the window, since a keyboard that every service believes shown can still be missing from the screen: the layers of the keyboard and of the app that SurfaceFlinger composes with their alpha and the reason they show or not, how the window of the app sees the keyboard, and the insets provider of the keyboard in the window manager. The report of the window manager comes last, since dumping it makes the window manager send the app the controls of its insets again.
    private fun saveKeyboardReports(name: String) {
        val surfaces = device.executeShellCommand("dumpsys SurfaceFlinger").lines()
        val layers = surfaces.filter { line -> line.contains("─") && isKeyboardOrApp(line) } + layerBlocks(surfaces)
        saveReport("$name-layers", layers)
        val app = device.executeShellCommand("dumpsys activity $identifier").lines()
        saveReport("$name-app", APP_SECTIONS.flatMap { title -> indentedBlocks(app) { line -> line.trimStart().startsWith(title) } })
        val window = device.executeShellCommand("dumpsys window").lines()
        saveReport("$name-window", indentedBlocks(window) { line -> line.trim() == "ImeInsetsSourceProvider" || line.contains("mType=ime") })
    }

    private fun isKeyboardOrApp(line: String): Boolean = line.contains("InputMethod") || line.contains("ImeContainer") || line.contains(identifier)

    // Each layer of the input list of SurfaceFlinger that belongs to the keyboard or the app, which the list names with every layer that takes input, visible or not, with the reason.
    private fun layerBlocks(surfaces: List<String>): List<String> {
        val start = surfaces.indexOfFirst { line -> line == "Input list" }
        if (start < 0) {
            return listOf("The report of SurfaceFlinger holds no \"Input list\".")
        }

        val inputs = surfaces.drop(start + 1).takeWhile { line -> line.isEmpty() || line.startsWith(" ") || line.startsWith("LayerStack") }
        return indentedBlocks(inputs) { line -> line.trimStart().startsWith("Layer [") && isKeyboardOrApp(line) }
    }

    // The lines that the filter picks, each with the lines indented deeper under it.
    private fun indentedBlocks(lines: List<String>, picks: (String) -> Boolean): List<String> {
        val kept = mutableListOf<String>()
        var index = 0
        while (index < lines.size) {
            if (!picks(lines[index])) {
                index++
                continue
            }

            val depth = lines[index].length - lines[index].trimStart().length
            kept.add(lines[index])
            index++
            while (index < lines.size && lines[index].isNotBlank() && lines[index].length - lines[index].trimStart().length > depth) {
                kept.add(lines[index])
                index++
            }
        }
        return kept
    }

    // Saves a report of the failure as a text file in the folder "ui-tests" of the files of the runner, which the run copies back next to the pictures.
    private fun saveReport(name: String, lines: List<String>) {
        val folder = File(instrumentation.context.filesDir, "ui-tests")
        folder.mkdirs()
        File(folder, "$name.txt").writeText(lines.joinToString("\n", postfix = "\n"))
    }

    private fun saveWindow(window: UiObject2, name: String) {
        val bounds: Rect = window.visibleBounds
        val screen = instrumentation.uiAutomation.takeScreenshot() ?: error("The system took no screenshot.")
        val picture = Bitmap.createBitmap(screen, bounds.left, bounds.top, bounds.width(), bounds.height())
        val folder = File(instrumentation.context.filesDir, "ui-tests")
        folder.mkdirs()
        File(folder, "$name.png").outputStream().use { picture.compress(Bitmap.CompressFormat.PNG, 100, it) }
    }
}
