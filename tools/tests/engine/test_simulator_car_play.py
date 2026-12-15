import subprocess

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.simulator_car_play import SimulatorCarPlay


class SimulatorCarPlayTest:
    """A UI test of a CarPlay app asks with a line of its output to connect the car again, which turns the display of the Simulator app off and then on as CarPlay, and a menu that macOS keeps the run from choosing fails the run with what to allow."""

    def test_a_line_that_asks_turns_the_display_off_and_on_as_carplay(self, monkeypatch):
        chosen: list[str] = []
        monkeypatch.setattr(SimulatorCarPlay, "choose", lambda item, device: chosen.append(f"{item} {device}"))
        for line in ("Test Case '-[HaylenUITests.CarPlayTests testTheCarRunsTheAppAlone]' started.", "HaylenConnectCarPlay\r", "HaylenConnectCarPlay now"):
            SimulatorCarPlay.answer(line, "iPhone 16 Pro")
        assert chosen == ["Disabled iPhone 16 Pro", "CarPlay iPhone 16 Pro"]

    def test_a_menu_that_the_run_cannot_choose_fails_with_what_to_allow(self, monkeypatch):
        monkeypatch.setattr(subprocess, "run", lambda *arguments, **options: subprocess.CompletedProcess(arguments, 1, "", "Not authorized to send Apple events to System Events."))
        with pytest.raises(BuildError, match="System & App Protection Override"):
            SimulatorCarPlay.connect("iPhone 16 Pro")

    @staticmethod
    def expire(*arguments, **options):
        raise subprocess.TimeoutExpired(arguments, SimulatorCarPlay.TIMEOUT_SECONDS)

    def test_a_menu_that_never_answers_fails_with_what_to_allow(self, monkeypatch):
        monkeypatch.setattr(subprocess, "run", SimulatorCarPlayTest.expire)
        with pytest.raises(BuildError, match="session of the desktop"):
            SimulatorCarPlay.connect("iPhone 16 Pro")
