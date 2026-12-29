import re

from haylen.core.process import Process


class SimulatorFace:
    """The face that a UI test shows a simulator with Face ID, such as before the system fills a saved password. The menu Features > Face ID of the Simulator app enrolls a face and shows a matching one, which a runner inside a simulator cannot reach, so a test asks in a line of its output, which `answer` reads, and the run posts the notifications of that menu to the simulator. A simulator that shuts down forgets its face."""

    # The lines of a test that enroll a face, forget it and show it, which "setFaceEnrolled" and "showFace" of the tests write.
    REQUEST = re.compile(r"HaylenFace: (enroll|forget|show)$")
    ENROLLMENT = "com.apple.BiometricKit.enrollmentChanged"
    MATCH = "com.apple.BiometricKit_Sim.pearl.match"
    # The longest that a notification takes to reach the simulator before the run stops it.
    TIMEOUT_SECONDS = 30

    def __init__(self, process: Process, udid: str) -> None:
        self.process = process
        self.udid = udid

    def answer(self, line: str) -> None:
        """Enrolls, forgets or shows the face when the line asks for it."""
        request = SimulatorFace.REQUEST.search(line.strip())
        if request is None:
            return

        if request[1] == "show":
            self.notify("-p", SimulatorFace.MATCH)
            return

        enrolled = "1" if request[1] == "enroll" else "0"
        self.notify("-s", SimulatorFace.ENROLLMENT, enrolled, "-p", SimulatorFace.ENROLLMENT)

    def notify(self, *arguments: str) -> None:
        self.process.run(["xcrun", "simctl", "spawn", self.udid, "notifyutil", *arguments], seconds=SimulatorFace.TIMEOUT_SECONDS)
