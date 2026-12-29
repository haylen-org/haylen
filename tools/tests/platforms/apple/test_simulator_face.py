import pytest

from haylen.platforms.apple.simulator_face import SimulatorFace
from tests.support.recorded_commands import RecordedCommands


class SimulatorFaceTest:
    """A UI test on a simulator enrolls, forgets and shows a face with a line of its output, which the run posts to the simulator, and every other line posts nothing."""

    @pytest.mark.parametrize(
        ("line", "notification"),
        [
            ("HaylenFace: enroll\r", ["-s", SimulatorFace.ENROLLMENT, "1", "-p", SimulatorFace.ENROLLMENT]),
            ("HaylenFace: forget", ["-s", SimulatorFace.ENROLLMENT, "0", "-p", SimulatorFace.ENROLLMENT]),
            ("HaylenFace: show", ["-p", SimulatorFace.MATCH]),
        ],
    )
    def test_a_line_that_asks_for_a_face_posts_the_notification_of_the_menu(self, tmp_path, line, notification):
        recorded = RecordedCommands(tmp_path)
        SimulatorFace(recorded.context.process, "UDID").answer(line)
        assert recorded.commands == [["xcrun", "simctl", "spawn", "UDID", "notifyutil", *notification]]

    def test_another_line_posts_nothing(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        SimulatorFace(recorded.context.process, "UDID").answer("Test Case '-[HaylenUITests.FormTests testFace]' started.")
        assert recorded.commands == []
