import pytest

from haylen.core.errors.build_error import BuildError
from haylen.platforms.apple.simulator_content_size import SimulatorContentSize
from tests.support.recorded_commands import RecordedCommands


class SimulatorContentSizeTest:
    """A UI test on a simulator asks with a line of its output for a content size category or for the category of the simulator back, and every other line asks for nothing. The run reads the category the simulator had before the first request, sets each one with "xcrun simctl ui", tells the test in its file which category the simulator has, and gives the simulator its own category back once, when the test asks for it or as the run ends."""

    def test_a_line_that_asks_sets_the_category_until_the_simulator_gets_its_own_back(self, tmp_path):
        recorded = RecordedCommands(tmp_path, answer=lambda command: "large\n")
        status = tmp_path / "content-size"
        status.write_text("accessibility-large", encoding="utf-8")
        content_size = SimulatorContentSize(recorded.context.process, "UDID", status)
        assert status.read_text(encoding="utf-8") == ""

        for line in ("Test Case '-[HaylenUITests.TextScaleTests testSizes]' started.", "HaylenContentSize: extra-small\r", "HaylenContentSize: accessibility-extra-extra-extra-large"):
            content_size.answer(line)
        assert status.read_text(encoding="utf-8") == "accessibility-extra-extra-extra-large"
        content_size.answer("HaylenRestoreContentSize")
        content_size.settle("iPhone 18 Pro")
        command = ["xcrun", "simctl", "ui", "UDID", "content_size"]
        assert recorded.commands == [command, [*command, "extra-small"], [*command, "accessibility-extra-extra-extra-large"], [*command, "large"]]
        assert status.read_text(encoding="utf-8") == ""

        content_size.answer("HaylenContentSize: small")
        content_size.settle("iPhone 18 Pro")
        assert recorded.commands[4:] == [command, [*command, "small"], [*command, "large"]]
        assert status.read_text(encoding="utf-8") == ""

    def test_a_category_that_simulators_lack_or_a_simulator_without_one_fails_the_run(self, tmp_path):
        recorded = RecordedCommands(tmp_path, answer=lambda command: "unsupported\n")
        content_size = SimulatorContentSize(recorded.context.process, "UDID", tmp_path / "content-size")
        with pytest.raises(BuildError, match='content size "huge"'):
            content_size.answer("HaylenContentSize: huge")
        with pytest.raises(BuildError, match='reports the content size "unsupported"'):
            content_size.answer("HaylenContentSize: large")
        assert recorded.commands == [["xcrun", "simctl", "ui", "UDID", "content_size"]]
