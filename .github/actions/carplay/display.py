import json
import os
import sys

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.platforms.apple.simulator_menu import SimulatorMenu


class CarPlayDisplay:
    """Shows the window of the booted iPhone simulator whose identifier its argument names in the Simulator app and attaches its CarPlay display through the menus of the app, as the tests of CarPlay need it attached before they start."""

    @staticmethod
    def main() -> None:
        terminal = Terminal(sys.stdout, sys.stderr, os.environ, Repository.LOGS / "carplay-display.log")
        process = Process(terminal)
        try:
            device, runtime = CarPlayDisplay.locate(process, sys.argv[1])
            menu = SimulatorMenu(process)
            menu.show(device, runtime)
            menu.connect_car_play(device)
        except HaylenError as error:
            terminal.error(error.message, error.details)
            sys.exit(1)

    @staticmethod
    def locate(process: Process, udid: str) -> tuple[str, str]:
        """The name of the simulator with the identifier and the name of its runtime, such as "iOS 18.6", by which the menu File > Open Simulator lists it."""
        devices = json.loads(process.capture(["xcrun", "simctl", "list", "devices", "--json"]))["devices"]
        runtimes = json.loads(process.capture(["xcrun", "simctl", "list", "runtimes", "--json"]))["runtimes"]
        names = {runtime["identifier"]: runtime["name"] for runtime in runtimes}
        for identifier, entries in devices.items():
            for device in entries:
                if device["udid"] == udid and identifier in names:
                    return device["name"], names[identifier]
        raise BuildError(f'The Mac lists no simulator with the identifier "{udid}" in an installed runtime. Name an iPhone simulator of the Mac in the input "device" of the CarPlay action.')


if __name__ == "__main__":
    CarPlayDisplay.main()
