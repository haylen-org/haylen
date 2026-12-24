from haylen_ui_test_case import HaylenUiTestCase


class InputMethodTests(HaylenUiTestCase):
    """The first field of the test "Text fields" takes Japanese text from Mozc, the input method of IBus: the kana of the Latin letters show in the window of the input method while it composes them, Return commits them to the field, and Escape drops them."""

    launch_arguments = ("--test", "GUI-005")
    input_method = "mozc-jp"
    # The first field by the label over it, which names its keyboard.
    NAME = 'Keyboard "text"'
    REPORT = 'The field "text" reported "change" with "にほん".'

    # Mozc starts in direct input, where the letters type themselves, until the key for hiragana turns the composition on.
    def setup_method(self) -> None:
        super().setup_method()
        self.wait_for_focus(InputMethodTests.NAME)
        self.press("Hiragana")

    # Mozc keeps a last "n" open for the kana that may follow it, and a second "n" closes it as "ん".
    def compose_japan(self) -> None:
        self.type_keys("nihonn")
        self.wait_for_composition("にほん")

    def test_return_commits_the_text_that_the_input_method_composes(self) -> None:
        self.compose_japan()
        assert not any('reported "change"' in name for name in self.names()), "The field took text before the input method committed it."
        self.save_screenshot("linux-composing")
        self.press("Return")
        self.wait_for(InputMethodTests.REPORT, 10)
        self.wait_for_no_composition()
        self.save_screenshot("linux-composed")

    # The field reports its whole text, so nothing of the dropped composition stays in it.
    def test_escape_drops_the_text_that_the_input_method_composes(self) -> None:
        self.type_keys("umi")
        self.wait_for_composition("うみ")
        self.press("Escape")
        self.wait_for_no_composition()
        self.compose_japan()
        self.press("Return")
        self.wait_for(InputMethodTests.REPORT, 10)
        self.save_screenshot("linux-composition-dropped")
