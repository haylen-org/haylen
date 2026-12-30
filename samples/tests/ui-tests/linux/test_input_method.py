from haylen_ui_test_case import HaylenUiTestCase


class InputMethodTests(HaylenUiTestCase):
    """The first field of the test "Text fields" takes Japanese text from Mozc, the input method of IBus: the kana of the Latin letters show in the window of the input method while it composes them, Return commits them to the field, Escape drops them, and the field takes them also after the input method started again or ended in the middle of a word."""

    launch_arguments = ("--test", "GUI-005")
    input_method = "mozc-jp"
    # The first field by the label over it, which names its keyboard.
    NAME = 'Keyboard "text"'
    CRASHES = 20
    ATTEMPTS = 10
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

    # The app finds the input method that started again within a moment, and a letter that comes before reaches the field as it is.
    def reaches_input_method(self) -> bool:
        for _ in range(InputMethodTests.ATTEMPTS):
            self.press("Hiragana")
            self.type_keys("a")
            if self.composes("あ"):
                return True
            self.press("BackSpace")
        return False

    def compose_again(self) -> None:
        assert self.reaches_input_method(), "The app does not find the input method that started again."
        self.press("Escape")
        self.wait_for_no_composition()

    # The input method of a person starts again with an update or a change of its settings, and the apps that run keep typing through it.
    def test_an_input_method_that_starts_again_composes_in_the_app_that_runs(self) -> None:
        self.restart_input_method()
        self.compose_again()
        self.compose_japan()
        self.press("Return")
        self.wait_for(InputMethodTests.REPORT, 10)

    # The letters that no input method took stay in the field as they are, so the report ends with the text that the last one commits.
    def test_an_input_method_that_ends_while_someone_types_never_holds_the_app(self) -> None:
        for _ in range(InputMethodTests.CRASHES):
            self.type_keys("nihon")
            self.crash_input_method()
        self.compose_again()
        self.compose_japan()
        self.press("Return")
        self.wait_until("The field takes no text after the input method ended many times.", lambda: any(name.endswith('にほん".') for name in self.names()), 10)
