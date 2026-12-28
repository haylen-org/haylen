import json
import re
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process


class SimulatorPush:
    """The push messages of the UI tests of a simulator. A message comes from a server, which a run has none of, and a runner inside a simulator cannot run the tools of the Mac, so a test writes the payload of a message in a line of its output, which `answer` reads, and the run hands it to the app with "xcrun simctl push", which the simulator shows and delivers as a message of APNs."""

    # The line of a test that sends a message, with its payload as JSON, which "pushMessage" of the tests writes.
    REQUEST = re.compile(r"HaylenPushMessage: (\{.*\})$")
    # The longest that the command that hands the message over runs before the run stops it.
    TIMEOUT_SECONDS = 30

    def __init__(self, process: Process, udid: str, identifier: str, payload: Path) -> None:
        self.process = process
        self.udid = udid
        self.identifier = identifier
        self.payload = payload

    def answer(self, line: str) -> None:
        """Sends the message to the app when the line asks for it."""
        request = SimulatorPush.REQUEST.search(line.strip())
        if request is None:
            return

        try:
            message = json.loads(request[1])
        except json.JSONDecodeError as error:
            raise BuildError('A UI test sends a push message whose payload is no JSON object in one line. Send it with "pushMessage" of the tests.', details=str(error)) from error

        self.payload.write_text(json.dumps(message), encoding="utf-8")
        self.process.run(["xcrun", "simctl", "push", self.udid, self.identifier, self.payload], seconds=SimulatorPush.TIMEOUT_SECONDS)
