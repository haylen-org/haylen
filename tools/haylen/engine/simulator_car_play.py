import re

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.process import Process


class SimulatorCarPlay:
    """The CarPlay display of the Simulator app for the UI tests of a CarPlay app, which ask to connect the car again with a line of their output, which `answer` reads. CarPlay gives an app its Dashboard scene only in the process that it starts for the Dashboard as its display attaches while the app is installed, and only the menu "I/O > External Displays" of the Simulator app attaches that display, so the run turns it off and on through that menu with System Events. macOS lets a process choose the menu items of another app only from the session of the desktop, once the person let the app that runs "haylen" control System Events in Automation and gave it the Simulator app in System & App Protection Override, which macOS grants for each app that a process controls."""

    # The line of a test that asks to connect the car again, which "connectCarPlay" of the tests writes.
    REQUEST = re.compile(r"HaylenConnectCarPlay$")
    # The items of the menu "I/O > External Displays" that detach the display and attach the CarPlay one.
    DETACH = "Disabled"
    ATTACH = "CarPlay"
    # The script that brings the window of the simulator that its second argument names to the front, since the menu acts on the simulator in front, chooses the item of the menu that its first argument names and waits until the menu marks it as chosen, a check each tenth of a second for at most ten seconds. The Simulator app joins the parts of the title of a window with an en dash.
    SCRIPT = """
on run arguments
    set itemName to item 1 of arguments
    set deviceName to item 2 of arguments
    tell application "System Events" to tell process "Simulator"
        set frontmost to true
        perform action "AXRaise" of (first window whose name starts with (deviceName & " \u2013 ") and name does not end with " \u2013 CarPlay")
        set displays to menu 1 of menu item "External Displays" of menu 1 of menu bar item "I/O" of menu bar 1
        click menu item itemName of displays
        repeat 100 times
            if value of attribute "AXMenuItemMarkChar" of menu item itemName of displays is not missing value then return
            delay 0.1
        end repeat
    end tell
    error "The menu did not mark the item."
end run
"""
    TIMEOUT_SECONDS = 30

    def __init__(self, process: Process) -> None:
        self.process = process

    def answer(self, line: str, device: str) -> None:
        """Turns the CarPlay display of the simulator with the name off and on when the line asks for it."""
        if SimulatorCarPlay.REQUEST.search(line.strip()) is not None:
            self.connect(device)

    def connect(self, device: str) -> None:
        """Detaches the display of the simulator with the name in the Simulator app and attaches the CarPlay one, as a car that connects again."""
        self.choose(SimulatorCarPlay.DETACH, device)
        self.choose(SimulatorCarPlay.ATTACH, device)

    def choose(self, item: str, device: str) -> None:
        command = ["osascript", "-e", SimulatorCarPlay.SCRIPT, item, device]
        try:
            chosen = self.process.attempt(command, seconds=SimulatorCarPlay.TIMEOUT_SECONDS).code == 0
        except HaylenError:
            chosen = False
        if chosen:
            return
        raise BuildError(
            f'The run could not choose "{item}" in the menu "I/O > External Displays" of the Simulator app for the simulator "{device}" to connect the car again. '
            'Open that simulator in the Simulator app with its CarPlay display and run "haylen" from the session of the desktop. In System Settings > Privacy & Security, let the app that runs it control "System Events" in Automation, and add it in System & App Protection Override with "Simulator" set to "Always", since macOS grants that permission for each app that the process controls.'
        )
