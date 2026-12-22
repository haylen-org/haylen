from haylen_ui_test_case import HaylenUiTestCase


class EmbeddedAppTests(HaylenUiTestCase):
    """A click on the view of the test "Embedded app" reaches the app inside it and gives it the focus, a key then reaches the app, and the button of the project takes the focus back."""

    launch_arguments = ("--test", "PLT-015")
    # The view reads to UI Automation as a play area named by the title of the app.
    VIEW = "Inside App"
    STARTED = "Pass: The app starts inside the view. The app runs and sent its first message."
    PRESSED = "Pass: A press on the view reaches the app. The app heard a press on its window."
    FOCUSED = "Pass: The app takes the focus. The app hears the keys and the gamepads of the player."
    KEYED = 'Pass: Keys reach the app. The app heard the key "a".'
    LEFT = "Pass: The focus comes back to the project. The app let go of its keys, buttons and fingers."

    def test_the_view_hands_the_app_its_clicks_and_keys_while_it_has_the_focus(self) -> None:
        self.wait_for(EmbeddedAppTests.STARTED)
        self.click(EmbeddedAppTests.VIEW)
        self.wait_for(EmbeddedAppTests.PRESSED)
        self.wait_for(EmbeddedAppTests.FOCUSED)

        self.type_keys("a")
        self.wait_for(EmbeddedAppTests.KEYED)
        self.save_screenshot("windows-embedded-app-focused")

        self.click("Give the focus back")
        self.wait_for(EmbeddedAppTests.LEFT)
        self.save_screenshot("windows-embedded-app-left")
