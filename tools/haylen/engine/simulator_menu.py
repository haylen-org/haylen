import re
import subprocess

from haylen.core.errors.build_error import BuildError


class SimulatorMenu:
    """The menus of the Simulator app for the UI tests of an iOS simulator, which ask with a line of their output for what only those menus do, which `answer` reads: connecting the CarPlay display again and locking the device. CarPlay gives an app its Dashboard scene only in the process that it starts for the Dashboard as its display attaches while the app is installed, and only the menu "I/O > External Displays" attaches that display, so the run turns it off and on there, while only the menu "Device > Lock" locks a simulator. The run chooses the menu items with System Events, which macOS lets a process do in another app only from the session of the desktop, once the person let the app that runs "haylen" control System Events in Automation and gave it the Simulator app in System & App Protection Override, which macOS grants for each app that a process controls."""

    # The lines of a test that ask to connect the car again and to lock the device, which "connectCarPlay" and "lockDevice" of the tests write.
    CONNECT_CAR_PLAY = re.compile(r"HaylenConnectCarPlay$")
    LOCK_DEVICE = re.compile(r"HaylenLockDevice$")
    # The menu of the external displays, whose items detach the display and attach the CarPlay one, and the menu of the device with its item that locks it.
    DISPLAYS = ("I/O", "External Displays")
    DETACH = "Disabled"
    ATTACH = "CarPlay"
    DEVICE = "Device"
    LOCK = "Lock"
    # The script that brings the window of the simulator that its first argument names to the front, since the menus act on the simulator in front, and chooses the item that its fourth argument names in the menu of the menu bar that its second argument names, or in the submenu of that menu that its third argument names. An item of a submenu marks itself once chosen, which the script waits for, a check each tenth of a second for at most ten seconds. The Simulator app joins the parts of the title of a window with an en dash.
    SCRIPT = """
on run arguments
    set deviceName to item 1 of arguments
    set menuName to item 2 of arguments
    set submenuName to item 3 of arguments
    set itemName to item 4 of arguments
    tell application "System Events" to tell process "Simulator"
        set frontmost to true
        perform action "AXRaise" of (first window whose name starts with (deviceName & " \u2013 ") and name does not end with " \u2013 CarPlay")
        set barMenu to menu 1 of menu bar item menuName of menu bar 1
        if submenuName is "" then
            click menu item itemName of barMenu
            return
        end if
        set choices to menu 1 of menu item submenuName of barMenu
        click menu item itemName of choices
        repeat 100 times
            if value of attribute "AXMenuItemMarkChar" of menu item itemName of choices is not missing value then return
            delay 0.1
        end repeat
    end tell
    error "The menu did not mark the item."
end run
"""
    TIMEOUT_SECONDS = 30

    @staticmethod
    def answer(line: str, device: str) -> None:
        """Connects the CarPlay display of the simulator with the name again or locks it when the line asks for it."""
        request = line.strip()
        if SimulatorMenu.CONNECT_CAR_PLAY.search(request) is not None:
            SimulatorMenu.connect_car_play(device)
        elif SimulatorMenu.LOCK_DEVICE.search(request) is not None:
            SimulatorMenu.lock(device)

    @staticmethod
    def connect_car_play(device: str) -> None:
        """Detaches the display of the simulator with the name in the Simulator app and attaches the CarPlay one, as a car that connects again."""
        SimulatorMenu.choose(device, *SimulatorMenu.DISPLAYS, SimulatorMenu.DETACH)
        SimulatorMenu.choose(device, *SimulatorMenu.DISPLAYS, SimulatorMenu.ATTACH)

    @staticmethod
    def lock(device: str) -> None:
        """Locks the simulator with the name, as a person who presses the side button of the phone."""
        SimulatorMenu.choose(device, SimulatorMenu.DEVICE, "", SimulatorMenu.LOCK)

    @staticmethod
    def choose(device: str, menu: str, submenu: str, item: str) -> None:
        command = ["osascript", "-e", SimulatorMenu.SCRIPT, device, menu, submenu, item]
        try:
            chosen = subprocess.run(command, capture_output=True, text=True, timeout=SimulatorMenu.TIMEOUT_SECONDS, check=False)
        except subprocess.TimeoutExpired:
            chosen = None
        if chosen is not None and chosen.returncode == 0:
            return
        path = " > ".join(name for name in (menu, submenu, item) if name)
        raise BuildError(
            f'The run could not choose "{path}" in the menus of the Simulator app for the simulator "{device}". '
            'Open that simulator in the Simulator app, with its CarPlay display for a test of CarPlay, and run "haylen" from the session of the desktop. In System Settings > Privacy & Security, let the app that runs it control "System Events" in Automation, and add it in System & App Protection Override with "Simulator" set to "Always", since macOS grants that permission for each app that the process controls.'
        )
