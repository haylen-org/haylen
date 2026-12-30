import time

from haylen_ui_test_case import HaylenUiTestCase


class TextInputTests(HaylenUiTestCase):
    """The fields of the test "Text fields" type through the keyboard of X11: each key types once, a held key goes on typing and a held Backspace goes on deleting, and a dead key joins the letter that follows it."""

    launch_arguments = ("--test", "GUI-005")
    # The fields by the labels over them, which name their keyboards.
    NAME = 'Keyboard "text"'
    URL = 'Keyboard "url"'
    SEARCH = 'Keyboard "search"'
    # The field that takes twelve characters at most, so a held key ends at a text that the test knows.
    CODE = "Twelve characters at most"
    # The keyboard layouts of the tests: the US keyboard, which every test starts with, and the Brazilian one, whose tilde and acute accent are dead keys.
    ENGLISH = "us"
    BRAZILIAN = "br"

    # The test focuses its first field a few frames after it shows, so the tests act once it did, as a person does who sees the field edit.
    def setup_method(self) -> None:
        super().setup_method()
        self.wait_for_focus(TextInputTests.NAME)

    def expect_report(self, field: str, text: str) -> None:
        """Waits for the status line, which the test sets on every change of a field."""
        self.wait_for(f'The field "{field}" reported "change" with "{text}".', 10)

    def test_each_key_types_once_and_backspace_deletes(self) -> None:
        self.start_typing(TextInputTests.URL)
        self.type_keys("oi")
        self.expect_report("url", "oi")
        self.press("BackSpace")
        self.expect_report("url", "o")
        self.type_keys("la")
        self.expect_report("url", "ola")
        self.save_screenshot("linux-text-typed")

    # The two presses of Tab go from the field of the address to the field of the search and then to the short code.
    def test_a_held_key_goes_on_typing_and_a_held_backspace_goes_on_deleting(self) -> None:
        self.start_typing(TextInputTests.URL)
        self.press("Tab")
        self.wait_for_focus(TextInputTests.SEARCH)
        self.press("Tab")
        self.wait_for_focus(TextInputTests.CODE)
        self.hold_until("a", 'The field "code" reported "change" with "aaaaaaaaaaaa".', 10)
        self.save_screenshot("linux-key-held")
        self.hold_until("BackSpace", 'The field "code" reported "change" with "".', 10)
        self.save_screenshot("linux-backspace-held")

    def test_a_dead_key_joins_the_letter_that_follows_it(self) -> None:
        self.start_typing(TextInputTests.NAME)
        self.use_keyboard_layout(TextInputTests.BRAZILIAN)
        try:
            for key in ("m", "a", "ccedilla", "dead_tilde", "a"):
                self.press(key)
            self.expect_report("text", "maçã")
            self.save_screenshot("linux-dead-key")
        finally:
            self.use_keyboard_layout(TextInputTests.ENGLISH)


class DirectInputMethodTests(TextInputTests):
    """The same keys type the same text while an input method runs and stands in direct input, as Mozc starts, so every key goes to it and comes back before the app takes it."""

    input_method = "mozc-jp"
    # How long the input method keeps its answers back, for a moment and for longer than the app waits for one.
    LATE_SECONDS = (0.1, 1.0)

    def test_an_input_method_that_answers_late_keeps_every_letter_in_its_place(self) -> None:
        self.start_typing(TextInputTests.NAME)
        text = ""
        for seconds in DirectInputMethodTests.LATE_SECONDS:
            with self.halted_input_method():
                self.type_keys("haylen")
                time.sleep(seconds)
            text += "haylen"
            self.expect_report("text", text)
