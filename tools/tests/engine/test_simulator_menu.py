import subprocess

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.simulator_menu import SimulatorMenu


class SimulatorMenuTest:
    """A UI test of an iOS simulator asks with a line of its output to connect the car again, which turns the display of the Simulator app off and then on as CarPlay, or to lock the device, and a menu that macOS keeps the run from choosing fails the run with what to allow."""

    @staticmethod
    def record(monkeypatch) -> list[str]:
        chosen: list[str] = []
        monkeypatch.setattr(SimulatorMenu, "choose", lambda device, menu, submenu, item: chosen.append(f"{device}: {menu} > {submenu} > {item}"))
        return chosen

    def test_a_line_that_asks_turns_the_display_off_and_on_as_carplay(self, monkeypatch):
        chosen = SimulatorMenuTest.record(monkeypatch)
        for line in ("Test Case '-[HaylenUITests.CarPlayTests testTheCarRunsTheAppAlone]' started.", "HaylenConnectCarPlay\r", "HaylenConnectCarPlay now"):
            SimulatorMenu.answer(line, "iPhone 16 Pro")
        assert chosen == ["iPhone 16 Pro: I/O > External Displays > Disabled", "iPhone 16 Pro: I/O > External Displays > CarPlay"]

    def test_a_line_that_asks_locks_the_device(self, monkeypatch):
        chosen = SimulatorMenuTest.record(monkeypatch)
        for line in ("HaylenLockDevice\r", "HaylenLockDevice now"):
            SimulatorMenu.answer(line, "iPhone 16 Pro")
        assert chosen == ["iPhone 16 Pro: Device >  > Lock"]

    def test_a_menu_that_the_run_cannot_choose_fails_with_what_to_allow(self, monkeypatch):
        monkeypatch.setattr(subprocess, "run", lambda *arguments, **options: subprocess.CompletedProcess(arguments, 1, "", "Not authorized to send Apple events to System Events."))
        with pytest.raises(BuildError, match="System & App Protection Override"):
            SimulatorMenu.lock("iPhone 16 Pro")

    @staticmethod
    def expire(*arguments, **options):
        raise subprocess.TimeoutExpired(arguments, SimulatorMenu.TIMEOUT_SECONDS)

    def test_a_menu_that_never_answers_fails_with_what_to_allow(self, monkeypatch):
        monkeypatch.setattr(subprocess, "run", SimulatorMenuTest.expire)
        with pytest.raises(BuildError, match="session of the desktop"):
            SimulatorMenu.connect_car_play("iPhone 16 Pro")
