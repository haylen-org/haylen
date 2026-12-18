import functools
import json
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.platforms.apple.simulator_diagnostics import SimulatorDiagnostics
from tests.support.recorded_commands import RecordedCommands


class PhoneSimulator:
    """Answers the commands of the phone simulator "iPhone 18 Pro" with the identifier `PHONE`, which is off until it boots, by the commands that its recorder saw. With `stops` it shuts down by itself after its boot, so reading its log fails, as a runner of CI showed, and it shuts down once `stopped` says so."""

    UDID = "PHONE"
    NAME = "iPhone 18 Pro"
    # The record of SpringBoard that tells that the notification center of a simulator loaded its apps.
    REPORT = "2026-11-19 21:38:13.506 Df SpringBoard[14233:b04a] [com.apple.UserNotifications:DataProviderFactory] notificationSourcesDidInstall: 99 sources, initialLoad=1"

    def __init__(self, folder: Path, report: str, stops: bool, stopped: dict[str, bool] | None) -> None:
        self.folder = folder
        self.report = report
        self.stops = stops
        self.stopped = stopped
        self.recorded = RecordedCommands(folder, answer=self.answer)

    @staticmethod
    def recorded(folder: Path, monkeypatch: pytest.MonkeyPatch, report: str = REPORT, stops: bool = False, stopped: dict[str, bool] | None = None) -> RecordedCommands:
        """The commands of a phone simulator whose diagnostics read the folders of the test instead of those of the Mac."""
        monkeypatch.setattr(SimulatorDiagnostics, "service_log_file", staticmethod(functools.partial(Path, folder / "CoreSimulator.log")))
        monkeypatch.setattr(SimulatorDiagnostics, "crash_reports_folder", staticmethod(functools.partial(Path, folder / "DiagnosticReports")))
        return PhoneSimulator(folder, report, stops, stopped).recorded

    def answer(self, command: list) -> str:
        booted = ["xcrun", "simctl", "boot", PhoneSimulator.UDID] in self.recorded.commands
        running = booted and not self.stops and not (self.stopped or {}).get("now", False)
        if command[0] == "log":
            return "The log of the store of the simulator."
        if "log" in command:
            if not running:
                raise BuildError('The command "xcrun" failed with exit code 149.', details="Unable to lookup in current state: Shutdown")
            return self.report
        phone = {"udid": PhoneSimulator.UDID, "name": PhoneSimulator.NAME, "state": "Booted" if running else "Shutdown", "dataPath": str(self.folder / "data")}
        return json.dumps({"devices": {"com.apple.CoreSimulator.SimRuntime.iOS-27-2": [phone]}})
