import collections
import contextlib
import os
import subprocess
import threading
from collections.abc import Callable, Mapping, Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import IO

from haylen.core.child import Child
from haylen.core.clock import Clock
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal


class Process:
    """Runs the native tools of the builds. A tool whose output the developer reads, such as the results of tests, streams it, and so does every tool with `--verbose`. Any other tool writes its output to the log of the command, shows its latest line in place and on a failure prints its last lines with where the whole output is. A check captures what a tool answers, and a long-running child, such as an app, starts through `spawn`, and every wait for a tool or a child has a bound, which a tool that runs quietly or talks in lines keeps on the clock of the context."""

    @dataclass(frozen=True)
    class Answer:
        """The exit status of a command and what it wrote, as bytes, which `text` and `error_text` read as text whose lines end with a line feed, whatever ends the lines of the tool, as the console of the Android emulator ends them with a carriage return and a line feed."""

        code: int
        output: bytes
        errors: bytes

        @property
        def text(self) -> str:
            return Process.Answer.read(self.output)

        @property
        def error_text(self) -> str:
            return Process.Answer.read(self.errors)

        @staticmethod
        def read(written: bytes) -> str:
            decoded = written.decode("utf-8", errors="replace")
            return decoded.replace("\r\n", "\n").replace("\r", "\n")

    FAILURE_LINES = 60
    # How long a tool whose talk ended or broke off takes to end before it is ended.
    GRACE_SECONDS = 10
    # How often the bound of a tool looks at its clock.
    WATCH_SECONDS = 0.1

    def __init__(self, terminal: Terminal, clock: Clock) -> None:
        self.terminal = terminal
        self.clock = clock

    @staticmethod
    def missing(executable: str) -> MissingToolchainError:
        return MissingToolchainError(f'The command "{Path(executable).name}" was not found. Install it, or add its folder to "PATH".')

    @staticmethod
    def refused(executable: str, error: OSError) -> BuildError:
        """The error of a command that the system does not start, such as an executable of another processor."""
        return BuildError(f'The command "{Path(executable).name}" does not start, and the system says "{error.strerror or error}".')

    @staticmethod
    def session_flags(session: bool) -> int:
        """The flags of a process of its own session on Windows, which has no sessions, where a group of processes of its own keeps Ctrl+C away."""
        return subprocess.CREATE_NEW_PROCESS_GROUP if session and os.name == "nt" else 0

    @staticmethod
    def expired(name: str, seconds: float) -> BuildError:
        return BuildError(f'The command "{name}" did not end within {seconds:g} seconds, so it was stopped.')

    def run(
        self,
        command: Sequence[object],
        *,
        cwd: Path = Repository.ROOT,
        env: Mapping[str, str] | None = None,
        stream: bool = False,
        seconds: float | None = None,
        read: Callable[[str], None] | None = None,
    ) -> None:
        """Runs a command and fails with an error that names it when it fails, or when it runs longer than the seconds of a bound that a check gives it. With `read`, for a command without a bound, every line of its output also goes there."""
        parts = [str(part) for part in command]
        name = Path(parts[0]).name
        if not (stream or self.terminal.verbose):
            self.run_quietly(parts, cwd, env, name, seconds, read)
            return

        code = self.stream(parts, cwd=cwd, env=env, seconds=seconds) if read is None else self.follow(parts, cwd, env, read)
        if code < 0:
            raise BuildError(f'The command "{name}" was stopped by the signal {-code}.')
        if code != 0:
            raise BuildError(f'The command "{name}" failed with exit code {code}, and its output above shows why.')

    def stream(self, command: Sequence[object], *, cwd: Path = Repository.ROOT, env: Mapping[str, str] | None = None, seconds: float | None = None) -> int:
        """Runs a command whose output the developer reads, such as a benchmark, and returns its exit status, which the caller reads as an answer. A missing tool and a tool that runs longer than the seconds of a bound fail."""
        parts = [str(part) for part in command]
        if self.terminal.verbose:
            self.terminal.command(parts)
        # The input of the terminal belongs to the tooling, which reads the lines of the developer console from it, so a tool never takes those lines.
        try:
            completed = subprocess.run(parts, cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=self.terminal.tool_output, check=False, timeout=seconds)
        except FileNotFoundError as error:
            raise Process.missing(parts[0]) from error
        except subprocess.TimeoutExpired as error:
            raise Process.expired(Path(parts[0]).name, error.timeout) from error
        return completed.returncode

    def follow(self, parts: list[str], cwd: Path, env: Mapping[str, str] | None, read: Callable[[str], None]) -> int:
        """Runs a command whose lines print in the terminal as they come and also go to `read`, and returns its exit status."""
        self.terminal.command(parts)
        try:
            process = subprocess.Popen(parts, cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
        except FileNotFoundError as error:
            raise Process.missing(parts[0]) from error
        with process:
            for line in process.stdout:
                self.terminal.stdout.write(line)
                self.terminal.stdout.flush()
                read(line)
            return process.wait()

    def run_quietly(self, parts: list[str], cwd: Path, env: Mapping[str, str] | None, name: str, seconds: float | None, read: Callable[[str], None] | None = None) -> None:
        log_path = self.terminal.log
        log_path.parent.mkdir(parents=True, exist_ok=True)
        tail: collections.deque[str] = collections.deque(maxlen=Process.FAILURE_LINES)
        with log_path.open("a", encoding="utf-8") as log:
            log.write(f"$ {Terminal.command_line(parts)}\n")
            try:
                process = subprocess.Popen(
                    parts,
                    cwd=cwd,
                    env=env,
                    stdin=subprocess.DEVNULL,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT,
                    text=True,
                    encoding="utf-8",
                    errors="replace",
                )
            except FileNotFoundError as error:
                raise Process.missing(parts[0]) from error
            # The output of the tool ends only with the tool, so a tool that passes its bound is stopped while its lines are read.
            expired = threading.Event()
            ended = threading.Event()
            bound = threading.Thread(target=Process.watch, args=(Child(process, False), self.clock, seconds, expired, ended), daemon=True) if seconds is not None else None
            if bound is not None:
                bound.start()
            with process:
                try:
                    for line in process.stdout:
                        log.write(line)
                        tail.append(line.rstrip("\n"))
                        if read is not None:
                            read(line)
                        if line.strip():
                            self.terminal.progress(line)
                    code = process.wait()
                finally:
                    ended.set()
                    if bound is not None:
                        bound.join()
                    self.terminal.end_progress()

        if expired.is_set():
            raise BuildError(f"{Process.expired(name, seconds).message} Its last lines follow, and `{Repository.shown(log_path)}` holds its whole output.", details="\n".join(tail))
        if code < 0:
            raise BuildError(f'The command "{name}" was stopped by the signal {-code}.')
        if code != 0:
            raise BuildError(
                f'The command "{name}" failed with exit code {code}. Its last lines follow, and `{Repository.shown(log_path)}` holds its whole output.',
                details="\n".join(tail),
            )

    def exchange(
        self,
        command: Sequence[object],
        first: str,
        answer: Callable[[str], bool],
        *,
        title: str,
        cwd: Path,
        env: Mapping[str, str] | None,
        seconds: float,
        last: str,
        scrub: Callable[[str], str],
    ) -> int:
        """Talks with a tool, which `title` names in the errors, in lines: writes `first` on its input, hands each line of its output to `answer` until `answer` says that the talk ended, and returns the exit status of the tool, while each line of its error output goes to the log of the command as `scrub` leaves it, such as with its secrets masked. The bound of `seconds` runs on the clock of the context from the start of the tool. When the talk breaks off, by an error of `answer` or the person who stops the command, the tool receives `last` and ends, or is ended, within a grace. The tool runs in a session of its own, so Ctrl+C in the terminal reaches the command alone, and every process that the tool started ends with it, such as the Python that uv runs."""
        parts = [str(part) for part in command]
        log_path = self.terminal.log
        log_path.parent.mkdir(parents=True, exist_ok=True)
        with log_path.open("a", encoding="utf-8") as log:
            log.write(f"$ {Terminal.command_line(parts)}\n")
            log.flush()
            try:
                process = subprocess.Popen(
                    parts,
                    cwd=cwd,
                    env=env,
                    stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,
                    text=True,
                    encoding="utf-8",
                    errors="replace",
                    bufsize=1,
                    start_new_session=True,
                    creationflags=Process.session_flags(True),
                )
            except FileNotFoundError as error:
                raise Process.missing(parts[0]) from error
            except OSError as error:
                raise Process.refused(parts[0], error) from error
            child = Child(process, True)
            errors = threading.Thread(target=Process.keep_errors, args=(process.stderr, log, scrub), daemon=True)
            errors.start()
            expired = threading.Event()
            talked = threading.Event()
            bound = threading.Thread(target=Process.watch, args=(child, self.clock, seconds, expired, talked), daemon=True)
            ended = False
            with process:
                try:
                    # The bound runs before the tool reads, since a first line that the pipe does not hold waits for it, and a tool that ends before it reads, such as one whose own start fails, tells why by its exit status and its error output.
                    bound.start()
                    with contextlib.suppress(BrokenPipeError):
                        process.stdin.write(first + "\n")
                        process.stdin.flush()
                    for line in process.stdout:
                        if answer(line):
                            ended = True
                            break
                    with contextlib.suppress(BrokenPipeError):
                        process.stdin.close()
                    code = Process.settled(process, title) if ended else process.wait()
                except BaseException:
                    Process.break_off(process, last)
                    raise
                finally:
                    talked.set()
                    if bound.is_alive():
                        bound.join()
                    # What the tool left running holds its error output open, so it ends with the tool.
                    child.kill()
                    errors.join(Process.GRACE_SECONDS)
        if expired.is_set():
            raise BuildError(f"{title} did not end within {seconds:g} seconds, so it was stopped.")
        return code

    @staticmethod
    def watch(child: Child, clock: Clock, seconds: float, expired: threading.Event, ended: threading.Event) -> None:
        """Ends a tool once the bound of `seconds` passes on `clock` before `ended` is set, checking at every step of `WATCH_SECONDS` of that clock."""
        deadline = clock.monotonic() + seconds
        while not ended.is_set():
            if clock.monotonic() >= deadline:
                expired.set()
                child.kill()
                return
            clock.sleep(Process.WATCH_SECONDS)

    @staticmethod
    def keep_errors(lines: IO[str], log: IO[str], scrub: Callable[[str], str]) -> None:
        for line in lines:
            log.write(scrub(line))

    @staticmethod
    def settled(process: subprocess.Popen, title: str) -> int:
        """The exit status of a tool that ended its talk, which ends within the grace or fails."""
        try:
            return process.wait(Process.GRACE_SECONDS)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            raise BuildError(f"{title} answered and did not end within {Process.GRACE_SECONDS} seconds, so it was stopped.") from None

    @staticmethod
    def break_off(process: subprocess.Popen, last: str) -> None:
        """Hands a tool whose talk broke off its last line and ends it once the grace passes."""
        with contextlib.suppress(OSError, ValueError):
            process.stdin.write(last + "\n")

        # A tool that already ended leaves the line in the buffer of its input, so the close drops it once its flush fails.
        with contextlib.suppress(OSError, ValueError):
            process.stdin.close()
        try:
            process.wait(Process.GRACE_SECONDS)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()

    def capture(self, command: Sequence[object], *, cwd: Path = Repository.ROOT, env: Mapping[str, str] | None = None, seconds: float | None = None, text: str | None = None) -> str:
        """Runs a command quietly, with a text on its input when one is given, and returns its standard output, and fails with its error output when it fails, or with its output so far when it runs longer than the seconds of a bound that a check gives it."""
        parts = [str(part) for part in command]
        answer = self.attempt(parts, cwd=cwd, env=env, seconds=seconds, text=text)
        if answer.code != 0:
            raise BuildError(f'The command "{Path(parts[0]).name}" failed with exit code {answer.code}.', details=(answer.error_text or answer.text).strip())
        return answer.text

    def attempt(self, command: Sequence[object], *, cwd: Path = Repository.ROOT, env: Mapping[str, str] | None = None, seconds: float | None = None, text: str | None = None) -> Process.Answer:
        """Runs a command whose failure is an answer, such as a tool that reports nothing for an unsigned file, with a text on its input when one is given, and returns its exit status with its output. A missing tool, a tool that does not start and a tool that runs longer than the seconds of a bound fail."""
        parts = [str(part) for part in command]
        name = Path(parts[0]).name
        given = text.encode("utf-8") if text is not None else None
        try:
            completed = subprocess.run(parts, cwd=cwd, env=env, input=given, stdin=None if given is not None else subprocess.DEVNULL, capture_output=True, check=False, timeout=seconds)
        except FileNotFoundError as error:
            raise Process.missing(parts[0]) from error
        except subprocess.TimeoutExpired as error:
            output = "\n".join(part.decode("utf-8", errors="replace") for part in (error.stdout, error.stderr) if part).strip()
            follows = " Its output follows." if output else ""
            raise BuildError(f"{Process.expired(name, error.timeout).message}{follows}", details=output) from error
        except OSError as error:
            raise Process.refused(parts[0], error) from error
        return Process.Answer(completed.returncode, completed.stdout, completed.stderr)

    def settle(self, command: Sequence[object], *, seconds: float, left: str, cwd: Path = Repository.ROOT) -> None:
        """Runs a command that cleans up as a run ends, such as the uninstall of the app that the run installed, which never raises, so it never hides how the run ended. A command that fails, is missing, does not start or does not end within the bound prints a warning with the reason and `left`, the sentence that names what the run left behind and how to remove it."""
        try:
            answer = self.attempt(command, cwd=cwd, seconds=seconds)
        except HaylenError as error:
            self.terminal.warning(error.message, left)
            return
        if answer.code == 0:
            return
        said = (answer.error_text or answer.text).strip().splitlines()
        reason = [f'It says "{said[-1].strip()}".'] if said else []
        self.terminal.warning(f'The command "{Path(str(command[0])).name}" failed with exit code {answer.code}.', *reason, left)

    def spawn(
        self,
        command: Sequence[object],
        *,
        cwd: Path = Repository.ROOT,
        env: Mapping[str, str] | None = None,
        output: IO | None = None,
        errors: Child.Errors = Child.Errors.MERGED,
        session: bool = False,
    ) -> Child:
        """Starts a long-running child, such as an app or a log stream, whose output goes into the file that `output` names or else into a pipe of its lines, and whose error output goes where `errors` says. A child of its own session ends with every process it starts, and Ctrl+C in the terminal reaches the command alone, which then ends the child. The input of the terminal belongs to the tooling, so a child never reads it."""
        parts = [str(part) for part in command]
        streams = {Child.Errors.MERGED: subprocess.STDOUT, Child.Errors.PIPED: subprocess.PIPE, Child.Errors.DISCARDED: subprocess.DEVNULL, Child.Errors.SHOWN: None}
        try:
            process = subprocess.Popen(
                parts,
                cwd=cwd,
                env=env,
                stdin=subprocess.DEVNULL,
                stdout=output if output is not None else subprocess.PIPE,
                stderr=streams[errors],
                text=True,
                encoding="utf-8",
                errors="replace",
                start_new_session=session,
                creationflags=Process.session_flags(session),
            )
        except FileNotFoundError as error:
            raise Process.missing(parts[0]) from error
        except OSError as error:
            raise Process.refused(parts[0], error) from error
        return Child(process, session)
