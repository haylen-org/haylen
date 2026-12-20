import re

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process
from haylen.platforms.apple.simulator_menu import SimulatorMenu
from tests.support.tooling_fixture import ToolingFixture


class SimulatorMenuTest:
    """A UI test of an iOS simulator asks with a line of its output to connect the car again, which turns the display of the Simulator app off and then on as CarPlay, or to lock the device, and a menu that macOS keeps the run from choosing fails the run with what to allow."""

    @staticmethod
    def record(menu: SimulatorMenu, monkeypatch) -> list[str]:
        chosen: list[str] = []
        monkeypatch.setattr(menu, "choose", lambda device, bar, submenu, item: chosen.append(f"{device}: {bar} > {submenu} > {item}"))
        return chosen

    def test_a_line_that_asks_turns_the_display_off_and_on_as_carplay(self, tmp_path, monkeypatch):
        menu = SimulatorMenu(ToolingFixture(tmp_path).context.process)
        chosen = SimulatorMenuTest.record(menu, monkeypatch)
        for line in ("Test Case '-[HaylenUITests.CarPlayTests testTheCarRunsTheAppAlone]' started.", "HaylenConnectCarPlay\r", "HaylenConnectCarPlay now"):
            menu.answer(line, "iPhone 16 Pro")
        assert chosen == ["iPhone 16 Pro: I/O > External Displays > Disabled", "iPhone 16 Pro: I/O > External Displays > CarPlay"]

    def test_a_line_that_asks_locks_the_device(self, tmp_path, monkeypatch):
        menu = SimulatorMenu(ToolingFixture(tmp_path).context.process)
        chosen = SimulatorMenuTest.record(menu, monkeypatch)
        for line in ("HaylenLockDevice\r", "HaylenLockDevice now"):
            menu.answer(line, "iPhone 16 Pro")
        assert chosen == ["iPhone 16 Pro: Device >  > Lock"]

    def test_a_menu_that_the_run_cannot_choose_fails_with_what_to_allow(self, tmp_path, monkeypatch):
        process = ToolingFixture(tmp_path).context.process
        monkeypatch.setattr(process, "attempt", lambda command, **options: Process.Answer(1, b"", b"Not authorized to send Apple events to System Events."))
        with pytest.raises(BuildError, match="System & App Protection Override") as raised:
            SimulatorMenu(process).lock("iPhone 16 Pro")
        assert raised.value.details == "Not authorized to send Apple events to System Events."

    @staticmethod
    def refuse(commands: list[list[object]], command: list[object]) -> Process.Answer:
        commands.append(command)
        return Process.Answer(1, b"", b"The Simulator app showed no window of the simulator.")

    def test_showing_a_simulator_chooses_it_in_its_runtime_and_names_that_menu_when_it_fails(self, tmp_path, monkeypatch):
        process = ToolingFixture(tmp_path).context.process
        commands: list[list[object]] = []
        monkeypatch.setattr(process, "attempt", lambda command, **options: SimulatorMenuTest.refuse(commands, command))
        with pytest.raises(BuildError, match=re.escape('"File > Open Simulator > iOS 18.6 > iPhone 16 Pro"')) as raised:
            SimulatorMenu(process).show("iPhone 16 Pro", "iOS 18.6")
        assert commands == [["osascript", "-e", SimulatorMenu.SHOW_SCRIPT, "iPhone 16 Pro", "iOS 18.6"]]
        assert raised.value.details == "The Simulator app showed no window of the simulator."

    @staticmethod
    def expire(command: list[object], **options: object) -> Process.Answer:
        raise Process.expired("osascript", SimulatorMenu.TIMEOUT_SECONDS)

    def test_a_menu_that_never_answers_fails_with_what_to_allow(self, tmp_path, monkeypatch):
        process = ToolingFixture(tmp_path).context.process
        monkeypatch.setattr(process, "attempt", SimulatorMenuTest.expire)
        with pytest.raises(BuildError, match="session of the desktop") as raised:
            SimulatorMenu(process).connect_car_play("iPhone 16 Pro")
        assert "osascript" in raised.value.details
