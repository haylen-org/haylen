import signal
import time
from contextlib import AbstractContextManager

from accessible_tree import AccessibleTree
from desktop_ui_test_case import DesktopUiTestCase
from input_method import InputMethod
from window_picture import WindowPicture
from x_display import XDisplay


class HaylenUiTestCase(DesktopUiTestCase):
    """The base of the UI tests of a Haylen app on Linux, which "haylen app test <app> --target linux" runs on an X11 display and a session bus of their own, so they reach nothing of the desktop of the person. The tests read the elements of the app through AT-SPI, as its screen readers do, and press the mouse and the keys through the extension XTEST of the display."""

    # The engine of IBus that the tests of the class type through, such as "mozc-jp", or None for the keyboard alone.
    input_method: str | None = None

    def connect(self) -> None:
        self.display = XDisplay()
        self.tree = AccessibleTree()
        self.composer = InputMethod(self.input_method, self.display) if self.input_method else None

    def environment(self) -> dict[str, str]:
        return {**super().environment(), **self.composer.app_environment()} if self.composer else super().environment()

    def teardown_method(self) -> None:
        super().teardown_method()
        if self.composer:
            self.composer.close()
        self.tree.close()
        self.display.close()

    def find_window(self) -> AccessibleTree.Element | None:
        return self.tree.window(self.process.pid)

    def element(self, name: str) -> AccessibleTree.Element | None:
        return next((element for element, found in self.tree.walk(self.window) if found == name), None)

    def names(self) -> list[str]:
        return [name for _, name in self.tree.walk(self.window) if name]

    def has_focus(self, element: AccessibleTree.Element) -> bool:
        return self.tree.is_focused(element)

    def point(self, name: str) -> tuple[int, int]:
        """The middle of the element with the name, in the pixels of the screen, once the element stands still, since a web page in the window tells its place before its layout is done."""
        deadline = time.monotonic() + DesktopUiTestCase.TIMEOUT
        place = None
        while True:
            found = self.tree.bounds(self.wait_for(name))
            if found == place:
                left, top, width, height = found
                return left + width // 2, top + height // 2
            assert time.monotonic() < deadline, f'The element "{name}" does not stand still.'
            place = found
            time.sleep(DesktopUiTestCase.POLL)

    def click(self, name: str) -> None:
        self.display.move(*self.point(name))
        self.display.press_button(XDisplay.LEFT_BUTTON)

    def wheel(self, name: str, notches: int) -> None:
        """Turns the mouse wheel over the middle of the element with the name by notches, where positive notches scroll the content up, as the wheel of a person does."""
        self.display.move(*self.point(name))
        for _ in range(abs(notches)):
            self.display.press_button(XDisplay.WHEEL_UP if notches > 0 else XDisplay.WHEEL_DOWN)

    def press(self, key: str, *modifiers: str) -> None:
        """Presses a key once by its name of X11, such as "Return", "BackSpace" or "a", with the modifier keys held around it, such as "Control_L"."""
        for modifier in modifiers:
            self.display.key(modifier, True)
        self.display.key(key, True)
        self.display.key(key, False)
        for modifier in reversed(modifiers):
            self.display.key(modifier, False)

    def type_keys(self, text: str) -> None:
        """Types the letters and digits of the text with their keys, one press each, as a keyboard does without Shift."""
        for character in text:
            assert character.isascii() and character.isalnum(), f'The text "{text}" holds "{character}", which has no key of its own.'
            self.press(character.lower())

    def hold_until(self, key: str, name: str, timeout: float = DesktopUiTestCase.TIMEOUT) -> None:
        """Holds a key down until the app shows an element with the name, as a person holds a key while they watch what it does, and lets it go. The X11 server repeats a held key by itself, as it does for the keys of a person."""
        self.display.key(key, True)
        try:
            self.wait_for(name, timeout)
        finally:
            self.display.key(key, False)

    def restart_input_method(self) -> None:
        """Starts the input method again while the app runs, as an update of it or the settings of a desktop do, and waits until it takes keys."""
        self.composer.restart()

    def crash_input_method(self) -> None:
        """Ends the input method at once, without a word to the apps, and starts it again."""
        self.composer.restart(signal.SIGKILL)

    def halted_input_method(self) -> AbstractContextManager[None]:
        """Keeps the input method from answering while the block of the `with` runs, as a busy machine does."""
        return self.composer.halted()

    def wait_for_composition(self, text: str) -> None:
        """Waits until the window of the input method shows the text that it composes, which reaches no field before the person commits it."""
        self.wait_until(f'The input method does not compose "{text}".', lambda: text in self.tree.shown(InputMethod.PANEL), 10)

    def composes(self, text: str) -> bool:
        """Whether the window of the input method shows the text that it composes within a second, for a test that does not know yet whether the input method takes the keys."""
        deadline = time.monotonic() + 1
        while time.monotonic() < deadline:
            if text in self.tree.shown(InputMethod.PANEL):
                return True
            time.sleep(DesktopUiTestCase.POLL)
        return False

    def wait_for_no_composition(self) -> None:
        """Waits until the input method shows no window anymore, once it committed or dropped what it composed."""
        self.wait_until("The input method still composes text.", lambda: not self.tree.shown(InputMethod.PANEL), 10)

    def use_keyboard_layout(self, layout: str) -> None:
        """Switches the keyboard to the layout with the name of X11, such as "us" or "br", as the settings of a desktop do. The keys of `press` then have the names of that layout, such as "dead_tilde" or "ccedilla"."""
        self.display.use_layout(layout)

    def save_screenshot(self, name: str) -> None:
        """Saves a picture of the window of the app, never the whole screen, as a PNG named after the text in the folder of the screenshots of the run."""
        left, top, width, height = self.tree.bounds(self.window)
        WindowPicture.save(name, self.display.pixels(left, top, width, height), width, height)
