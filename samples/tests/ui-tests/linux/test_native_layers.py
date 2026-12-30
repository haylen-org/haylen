from haylen_ui_test_case import HaylenUiTestCase


class NativeLayerTests(HaylenUiTestCase):
    """A view of the plugin "native-demo" in a node of the layered mode, an X11 child window that its engine part makes, takes the click that lands on it, and the first click after the pointer comes back from it reaches the button of the GUI over its corner, in the test "Layered native views"."""

    launch_arguments = ("--test", "PLG-033")

    def test_the_first_click_after_a_view_reaches_the_button_that_it_lands_on(self) -> None:
        self.wait_for_start("Pass: The canvas of the plugin shows in its node.")
        self.click("The island of the demo")
        self.wait_for_start('Pass: A tap on a view reaches the plugin. The view "video" heard a tap')

        self.click("Over the view")
        self.wait_for_start("Pass: A button over a view takes the pointer there.")
