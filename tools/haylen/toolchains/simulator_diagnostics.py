import json
import re
import shutil
import time
from pathlib import Path

from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext


class SimulatorDiagnostics:
    """What a simulator and the service of the simulators wrote from the moment it was made, which a failed run keeps in a folder, so a run that nobody watched, such as one of continuous integration, tells why the simulator stopped or what the system did meanwhile. The simulator writes its unified log into its own log store, which the Mac reads also once the simulator is shut down, the service of the simulators writes its log on the Mac, and the Mac keeps a crash report of every process of the simulator that crashed."""

    # The logs of the Mac in the home folder, which the diagnostics find only when they read them, since a process without a home folder, such as one that a test starts with a bare environment, imports this module too.
    SERVICE_LOG = Path("Library") / "Logs" / "CoreSimulator" / "CoreSimulator.log"
    CRASH_REPORTS = Path("Library") / "Logs" / "DiagnosticReports"
    # The files of a kept folder: the simulator with its state as the run ended, its unified log, the log of the service of the simulators and the crash reports of its processes.
    SIMULATOR_FILE = "simulator.json"
    LOG_FILE = "simulator.log"
    # The bound of the read of the unified log of the simulator since the run started.
    LOG_SECONDS = 300
    SERVICE_FILE = "core-simulator.log"
    CRASH_FOLDER = "crash-reports"
    # The lines of each log that the output of a run that saw its simulator stop shows, since the folder of a run of continuous integration lasts only days while the log of its job stays.
    STOP_LINES = 40
    # The end of a log that the lines come from, since the unified log of a long run holds hundreds of megabytes.
    STOP_BYTES = 4 * 1024 * 1024
    # The time and the host in front of a line of the unified log or of the log of the service, which lines that say the same thing again differ in.
    LINE_PREFIX = re.compile(r"^(?:\d{4}-\d{2}-\d{2} [\d:.]+|[A-Z][a-z]{2} +\d+ [\d:]+ \S+) ")
    # The lines that the clients of the service write, such as the commands of the run itself, which tell nothing about why the simulator stopped.
    CLIENT_LINE = "com.apple.CoreSimulator.simctl["

    def __init__(self, context: ToolingContext, simulator: dict) -> None:
        self.context = context
        self.simulator = simulator
        self.started = time.time()
        service_log = SimulatorDiagnostics.service_log_file()
        self.service_offset = service_log.stat().st_size if service_log.exists() else 0

    @staticmethod
    def service_log_file() -> Path:
        """The log of the service of the simulators on the Mac."""
        return Path.home() / SimulatorDiagnostics.SERVICE_LOG

    @staticmethod
    def crash_reports_folder() -> Path:
        """The folder of the crash reports of the Mac."""
        return Path.home() / SimulatorDiagnostics.CRASH_REPORTS

    @staticmethod
    def log_command(data: Path, started: float) -> list[str]:
        """The command that writes the unified log of a simulator from a moment on, read from the log store in the data folder of the simulator, which needs no running simulator."""
        return ["log", "show", "-D", str(data / "var" / "db" / "diagnostics"), "--start", f"@{int(started)}", "--style", "compact"]

    @staticmethod
    def service_log(text: bytes, offset: int) -> bytes:
        """The part of the log of the service of the simulators that it wrote after it held that many bytes, or all of it when the service started a new log meanwhile."""
        return text[offset:] if len(text) >= offset else text

    @staticmethod
    def crash_reports(folder: Path, udid: str, started: float) -> list[Path]:
        """The crash reports that the Mac wrote since a moment for processes of the simulator, whose reports name the folder of the simulator."""
        if not folder.is_dir():
            return []
        recent = [path for path in sorted(folder.iterdir()) if path.is_file() and path.stat().st_mtime >= started]
        return [path for path in recent if udid in path.read_text(encoding="utf-8", errors="replace")]

    def keep(self, folder: Path, state: str | None) -> Path:
        """Keeps the diagnostics of the simulator in a folder with the state it had as the run ended, None for a simulator that is no longer listed, and returns the folder."""
        folder.mkdir(parents=True, exist_ok=True)
        udid = self.simulator["udid"]
        described = {"name": self.simulator["name"], "udid": udid, "stateAtTheEnd": state or "missing"}
        (folder / SimulatorDiagnostics.SIMULATOR_FILE).write_text(json.dumps(described, indent=2) + "\n", encoding="utf-8")

        log = self.context.process.attempt(SimulatorDiagnostics.log_command(Path(self.simulator["dataPath"]), self.started), seconds=SimulatorDiagnostics.LOG_SECONDS)
        (folder / SimulatorDiagnostics.LOG_FILE).write_bytes(log.output)
        if log.code != 0:
            self.context.terminal.warning(f'The unified log of the simulator "{self.simulator["name"]}" could not be read, since "log" failed with exit code {log.code}.')

        service = b""
        service_log = SimulatorDiagnostics.service_log_file()
        if service_log.exists():
            service = SimulatorDiagnostics.service_log(service_log.read_bytes(), self.service_offset)
            (folder / SimulatorDiagnostics.SERVICE_FILE).write_bytes(service)

        if state != "Booted":
            self.show_stop(log.output, service)

        reports = SimulatorDiagnostics.crash_reports(SimulatorDiagnostics.crash_reports_folder(), udid, self.started)
        if reports:
            (folder / SimulatorDiagnostics.CRASH_FOLDER).mkdir(exist_ok=True)
            for report in reports:
                shutil.copy2(report, folder / SimulatorDiagnostics.CRASH_FOLDER / report.name)
        self.context.terminal.info(f'The logs of the simulator "{self.simulator["name"]}" are in `{Repository.shown(folder)}`.')
        return folder

    def show_stop(self, log: bytes, service: bytes) -> None:
        """Prints the last lines of the unified log of a simulator that stopped, which end where it stopped, and the last lines that the service of the simulators wrote, which tell who stopped it, so the output of the run keeps why it stopped."""
        name = self.simulator["name"]
        unified = SimulatorDiagnostics.stop_lines(log)
        if unified:
            self.context.terminal.info(f'The last lines of the unified log of the simulator "{name}", which end where it stopped:')
            self.context.terminal.verbatim("\n".join(unified))
        lines = SimulatorDiagnostics.stop_lines(service, SimulatorDiagnostics.CLIENT_LINE)
        if lines:
            self.context.terminal.info(f'The last lines of the service of the simulators while "{name}" ran:')
            self.context.terminal.verbatim("\n".join(lines))

    @staticmethod
    def stop_lines(text: bytes, client: str | None = None) -> list[str]:
        """The last `STOP_LINES` lines of the end of a log, without the lines of the clients that hold the text of `client`, where a line that says what the line before it said, apart from its time, folds into it with the count of its repeats."""
        end = text[-SimulatorDiagnostics.STOP_BYTES :]
        lines = end.decode("utf-8", errors="replace").splitlines()
        # A cut end starts inside a line, which goes.
        if len(end) < len(text):
            lines = lines[1:]
        folded: list[tuple[str, str, int]] = []
        for line in lines:
            if not line.strip() or (client is not None and client in line):
                continue
            said = SimulatorDiagnostics.LINE_PREFIX.sub("", line)
            if folded and folded[-1][1] == said:
                folded[-1] = (line, said, folded[-1][2] + 1)
                continue
            folded.append((line, said, 1))
        shown = folded[-SimulatorDiagnostics.STOP_LINES :]
        return [line if count == 1 else f"{line} (and {count - 1} lines more like it)" for line, _, count in shown]
