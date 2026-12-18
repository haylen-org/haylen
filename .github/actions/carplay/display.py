import os
import sys

from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.platforms.apple.simulator_menu import SimulatorMenu


class CarPlayDisplay:
    """Attaches the CarPlay display of the iPhone simulator that its argument names through the menus of the Simulator app, as the tests of CarPlay need it attached before they start."""

    @staticmethod
    def main() -> None:
        terminal = Terminal(sys.stdout, sys.stderr, os.environ, Repository.LOGS / "carplay-display.log")
        SimulatorMenu(Process(terminal)).connect_car_play(sys.argv[1])


if __name__ == "__main__":
    CarPlayDisplay.main()
