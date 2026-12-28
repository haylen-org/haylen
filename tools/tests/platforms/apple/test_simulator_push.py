import json

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.platforms.apple.simulator_push import SimulatorPush
from tests.support.recorded_commands import RecordedCommands


class SimulatorPushTest:
    """A UI test on a simulator sends a push message with a line of its output that holds the payload, which the run hands to the app with "xcrun simctl push", and every other line sends nothing."""

    def test_a_line_that_sends_a_message_hands_its_payload_to_the_app(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        payload = tmp_path / "push-message.json"
        push = SimulatorPush(recorded.context.process, "UDID", "com.haylen.app.sample", payload)
        push.answer("Test Case '-[HaylenUITests.PushTests testMessage]' started.")
        assert recorded.commands == []

        push.answer('HaylenPushMessage: {"aps": {"alert": "Olá {reef}"}, "screen": "reef"}\r')
        assert [[str(part) for part in command] for command in recorded.commands] == [["xcrun", "simctl", "push", "UDID", "com.haylen.app.sample", str(payload)]]
        assert json.loads(payload.read_text(encoding="utf-8")) == {"aps": {"alert": "Olá {reef}"}, "screen": "reef"}

    def test_a_payload_that_is_no_json_fails_the_run(self, tmp_path):
        recorded = RecordedCommands(tmp_path)
        with pytest.raises(BuildError, match="pushMessage"):
            SimulatorPush(recorded.context.process, "UDID", "com.haylen.app.sample", tmp_path / "push-message.json").answer("HaylenPushMessage: {aps}")
        assert recorded.commands == []
