import re

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.process import Process


class SimulatorMenu:
    """The menus of the Simulator app for the UI tests of an iOS simulator, which ask with a line of their output for what only those menus do, which `answer` reads: connecting the CarPlay display again and locking the device, and the menu that shows the window of a simulator, which a run of CarPlay needs before it attaches the display. CarPlay gives an app its Dashboard scene only in the process that it starts for the Dashboard as its display attaches while the app is installed, and only the menu "I/O > External Displays" attaches that display, so the run turns it off and on there, while only the menu "Device > Lock" locks a simulator. The run chooses the menu items with System Events, which macOS lets a process do in another app only from the session of the desktop, once the person let the app that runs "haylen" control System Events in Automation and gave it the Simulator app in System & App Protection Override, which macOS grants for each app that a process controls."""

    # The lines of a test that ask to connect the car again and to lock the device, which "connectCarPlay" and "lockDevice" of the tests write.
    CONNECT_CAR_PLAY = re.compile(r"HaylenConnectCarPlay$")
    LOCK_DEVICE = re.compile(r"HaylenLockDevice$")
    # The menu of the external displays, whose items detach the display and attach the CarPlay one, and the menu of the device with its item that locks it.
    DISPLAYS = ("I/O", "External Displays")
    DETACH = "Disabled"
    ATTACH = "CarPlay"
    DEVICE = "Device"
    LOCK = "Lock"
    # The menu that opens the window of a simulator, whose submenu lists the runtimes and, in each, the simulators by name.
    OPEN = ("File", "Open Simulator")
    # The script that waits for the window of the simulator that its first argument names, a check each tenth of a second for at most ten seconds, since the Simulator app opens it a moment after it starts, brings it to the front, since the menus act on the simulator in front, and chooses the item that its fourth argument names in the menu of the menu bar that its second argument names, or in the submenu of that menu that its third argument names. An item of a submenu marks itself once chosen, which the script waits for, a check each tenth of a second for at most ten seconds. The Simulator app joins the parts of the title of a window with an en dash.
    SCRIPT = """
on run arguments
    set deviceName to item 1 of arguments
    set menuName to item 2 of arguments
    set submenuName to item 3 of arguments
    set itemName to item 4 of arguments
    tell application "System Events" to tell process "Simulator"
        set frontmost to true
        repeat 100 times
            if exists (first window whose name starts with (deviceName & " \u2013 ") and name does not end with " \u2013 CarPlay") then exit repeat
            delay 0.1
        end repeat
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
    # The script that shows the window of the simulator that its first argument names in the submenu of the runtime that its second argument names, through the menu File > Open Simulator, which opens the window of a booted simulator that has none and brings forward one that has it. The Simulator app shows a window for a simulator that another process boots only as a side effect that it sometimes skips, so the run asks for the window. The script waits for the process of the app, which "open" only starts, and then for the window of the screen of the simulator, which the app names after the simulator and its runtime, while the windows of its external displays end with the name of the display, a check each tenth of a second for at most ten seconds each, while the app shows the window within a second of the menu. A runtime whose name more than one submenu holds the simulator in, such as two builds of one version, leaves the simulator unnamed, and the script fails instead of guessing.
    SHOW_SCRIPT = """
on run arguments
    set deviceName to item 1 of arguments
    set runtimeName to item 2 of arguments
    tell application "System Events"
        repeat 100 times
            if exists process "Simulator" then exit repeat
            delay 0.1
        end repeat
        tell process "Simulator"
            set frontmost to true
            repeat 100 times
                if exists menu bar item "File" of menu bar 1 then exit repeat
                delay 0.1
            end repeat
            set runtimes to menu 1 of menu item "Open Simulator" of menu 1 of menu bar item "File" of menu bar 1
            set holders to {}
            repeat with runtimeItem in (menu items of runtimes whose name is runtimeName)
                if exists menu item deviceName of menu 1 of runtimeItem then set end of holders to contents of runtimeItem
            end repeat
            if (count of holders) is not 1 then error "The menu lists the simulator in " & (count of holders) & " runtimes of that name."
            click menu item deviceName of menu 1 of item 1 of holders
            repeat 100 times
                if exists window (deviceName & " \u2013 " & runtimeName) then return
                delay 0.1
            end repeat
        end tell
    end tell
    error "The Simulator app showed no window of the simulator."
end run
"""
    TIMEOUT_SECONDS = 30

    def __init__(self, process: Process) -> None:
        self.process = process

    def answer(self, line: str, device: str) -> None:
        """Connects the CarPlay display of the simulator with the name again or locks it when the line asks for it."""
        request = line.strip()
        if SimulatorMenu.CONNECT_CAR_PLAY.search(request) is not None:
            self.connect_car_play(device)
        elif SimulatorMenu.LOCK_DEVICE.search(request) is not None:
            self.lock(device)

    def connect_car_play(self, device: str) -> None:
        """Detaches the display of the simulator with the name in the Simulator app and attaches the CarPlay one, as a car that connects again."""
        self.choose(device, *SimulatorMenu.DISPLAYS, SimulatorMenu.DETACH)
        self.choose(device, *SimulatorMenu.DISPLAYS, SimulatorMenu.ATTACH)

    def lock(self, device: str) -> None:
        """Locks the simulator with the name, as a person who presses the side button of the phone."""
        self.choose(device, SimulatorMenu.DEVICE, "", SimulatorMenu.LOCK)

    def show(self, device: str, runtime: str) -> None:
        """Shows the window of the simulator with the name in the runtime with the name, such as "iOS 18.6", in the Simulator app, as the menus of a simulator act only on its window."""
        command = ["osascript", "-e", SimulatorMenu.SHOW_SCRIPT, device, runtime]
        self.run(command, device, (*SimulatorMenu.OPEN, runtime, device))

    def choose(self, device: str, menu: str, submenu: str, item: str) -> None:
        command = ["osascript", "-e", SimulatorMenu.SCRIPT, device, menu, submenu, item]
        self.run(command, device, (menu, submenu, item))

    def run(self, command: list[str], device: str, path: tuple[str, ...]) -> None:
        try:
            answer = self.process.attempt(command, seconds=SimulatorMenu.TIMEOUT_SECONDS)
        except HaylenError as error:
            reason = "\n".join(part for part in (error.message, error.details) if part)
        else:
            if answer.code == 0:
                return
            reason = answer.error_text.strip()
        chosen = " > ".join(name for name in path if name)
        raise BuildError(
            f'The run could not choose "{chosen}" in the menus of the Simulator app for the simulator "{device}". '
            'Open that simulator in the Simulator app, with its CarPlay display for a test of CarPlay, and run "haylen" from the session of the desktop. In System Settings > Privacy & Security, let the app that runs it control "System Events" in Automation, and add it in System & App Protection Override with "Simulator" set to "Always", since macOS grants that permission for each app that the process controls. What macOS answered follows.',
            details=reason,
        )
