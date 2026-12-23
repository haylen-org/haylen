from haylen_ui_test_case import HaylenUiTestCase


class EnginePartTests(HaylenUiTestCase):
    """The engine part of the plugin "native-demo", which the test PLG-030 opens, answers its method through the bridge and receives the X11 window of the app and its display from the engine."""

    launch_arguments = ("--test", "PLG-030")

    def test_the_engine_part_receives_the_window_of_the_app(self) -> None:
        self.wait_for_start('Pass: The engine part answers through the bridge. The part "engine" in C++ answered')
        self.wait_for('Pass: The engine part receives the window of the app. The window system is "x11". Handles: window, display.')
        self.save_screenshot("linux-engine-part")
