import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process
from haylen.platforms.apple.simulator_car_play import SimulatorCarPlay
from tests.support.tooling_fixture import ToolingFixture


class SimulatorCarPlayTest:
    """A UI test of a CarPlay app asks with a line of its output to connect the car again, which turns the display of the Simulator app off and then on as CarPlay, and a menu that macOS keeps the run from choosing fails the run with what to allow."""

    def test_a_line_that_asks_turns_the_display_off_and_on_as_carplay(self, tmp_path, monkeypatch):
        chosen: list[str] = []
        car = SimulatorCarPlay(ToolingFixture(tmp_path).context.process)
        monkeypatch.setattr(car, "choose", lambda item, device: chosen.append(f"{item} {device}"))
        for line in ("Test Case '-[HaylenUITests.CarPlayTests testTheCarRunsTheAppAlone]' started.", "HaylenConnectCarPlay\r", "HaylenConnectCarPlay now"):
            car.answer(line, "iPhone 16 Pro")
        assert chosen == ["Disabled iPhone 16 Pro", "CarPlay iPhone 16 Pro"]

    def test_a_menu_that_the_run_cannot_choose_fails_with_what_to_allow(self, tmp_path, monkeypatch):
        process = ToolingFixture(tmp_path).context.process
        monkeypatch.setattr(process, "attempt", lambda command, **options: Process.Answer(1, b"", b"Not authorized to send Apple events to System Events."))
        with pytest.raises(BuildError, match="System & App Protection Override"):
            SimulatorCarPlay(process).connect("iPhone 16 Pro")

    @staticmethod
    def expire(command: list[object], **options: object) -> Process.Answer:
        raise Process.expired("osascript", SimulatorCarPlay.TIMEOUT_SECONDS)

    def test_a_menu_that_never_answers_fails_with_what_to_allow(self, tmp_path, monkeypatch):
        process = ToolingFixture(tmp_path).context.process
        monkeypatch.setattr(process, "attempt", SimulatorCarPlayTest.expire)
        with pytest.raises(BuildError, match="session of the desktop"):
            SimulatorCarPlay(process).connect("iPhone 16 Pro")
