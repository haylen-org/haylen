import contextlib
import enum
import os
import signal
import subprocess
from typing import IO


class Child:
    """A long-running process that `Process.spawn` started, such as an app, a log stream, an emulator or a browser. Its output is the pipe of its lines or the file it writes into, every wait for it has a bound, and `stop` asks it to end and kills it once the bound passes. A child of its own session asks to end alone, as the system asks a program that quits, and ends what it started itself, while a kill ends every process of its session."""

    class Errors(enum.Enum):
        """Where the error output of a child goes: into its output, into a pipe of its own, nowhere, or to the terminal of the command."""

        MERGED = enum.auto()
        PIPED = enum.auto()
        DISCARDED = enum.auto()
        SHOWN = enum.auto()

    def __init__(self, process: subprocess.Popen, session: bool) -> None:
        self.process = process
        self.session = session

    @property
    def pid(self) -> int:
        return self.process.pid

    @property
    def output(self) -> IO[str] | None:
        """The lines that the child writes, when they go into a pipe."""
        return self.process.stdout

    @property
    def errors(self) -> IO[str] | None:
        """The lines that the child writes as errors, when they go into a pipe of their own."""
        return self.process.stderr

    def poll(self) -> int | None:
        """The exit status of the child once it ended, or nothing while it runs."""
        return self.process.poll()

    def wait(self, seconds: float) -> int | None:
        """Waits for the child to end within a bound and returns its exit status, or nothing when it still runs."""
        try:
            return self.process.wait(seconds)
        except subprocess.TimeoutExpired:
            return None

    def terminate(self) -> None:
        """Asks the child alone to end, which it may take a moment to do."""
        if self.process.poll() is None:
            self.process.terminate()

    def interrupt(self) -> None:
        """Asks the child to end as Ctrl+C in its terminal does, for a tool that ends what it started only then, such as a launch on a device."""
        if self.process.poll() is None:
            self.process.send_signal(signal.SIGINT)

    def kill(self) -> None:
        """Ends the child at once, with every process of its session when it runs in a session of its own, which may outlive the child. Windows has no sessions, so what a child that still runs started ends with it there, such as the Python that a launcher starts."""
        if os.name == "nt":
            if self.process.poll() is None:
                subprocess.run(["taskkill", "/PID", str(self.process.pid), "/T", "/F"], capture_output=True, check=False)
            return
        if not self.session:
            if self.process.poll() is None:
                self.process.kill()
            return
        # macOS refuses the signal to a session whose processes all ended and wait for the system to take them back.
        with contextlib.suppress(ProcessLookupError, PermissionError):
            os.killpg(self.process.pid, signal.SIGKILL)

    def stop(self, seconds: float) -> int | None:
        """Asks the child to end and kills it when it still runs once the bound passes, and returns its exit status, or nothing for a child that the system has not reaped yet."""
        self.terminate()
        status = self.wait(seconds)
        if status is not None:
            return status
        self.kill()
        return self.wait(seconds)
