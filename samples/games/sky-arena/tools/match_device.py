import collections
import json
import shlex
import threading
from collections.abc import Callable
from pathlib import Path

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.tooling_context import ToolingContext


class MatchDevice:
    """A device of a match, or its server: the command that plays there, whose output goes to a log file without the address of the server, and the facts that its check wrote to the log."""

    ARGUMENTS = "{arguments}"
    # What starts each line that `source/systems/match-check.lua` writes.
    MARK = "Match check: "
    # What starts a line of the engine that tells a failure.
    ERROR = "] [error] "
    STOP_SECONDS = 10
    LAST_LINES = 12

    def __init__(self, context: ToolingContext, name: str, command: str, arguments: list[str], address: str, log: Path) -> None:
        if MatchDevice.ARGUMENTS not in command:
            raise InvalidOptionError(
                f'The command of "{name}" does not say where the arguments of the game go. Write "{MatchDevice.ARGUMENTS}" there, such as "haylen app run samples/games/sky-arena -- {MatchDevice.ARGUMENTS}".'
            )
        self.clock = context.clock
        self.name = name
        self.address = address
        self.log = log
        self.facts: list[dict] = []
        self.errors: list[str] = []
        self.last: collections.deque[str] = collections.deque(maxlen=MatchDevice.LAST_LINES)
        self.heard = threading.Condition()
        self.damaged = 0
        self.child = context.process.spawn(shlex.split(command.replace(MatchDevice.ARGUMENTS, shlex.join(arguments))), session=True)
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()

    def read(self) -> None:
        with self.log.open("w", encoding="utf-8") as log:
            for line in self.child.output:
                # A terminal of another machine ends its lines with a carriage return, and the result of a command in JSON holds each line of a page as a text of its own.
                text = line.strip().replace(self.address, "<server>")
                log.write(text + "\n")
                self.take(MatchDevice.unquote(text))

    @staticmethod
    def unquote(text: str) -> str:
        try:
            value = json.loads(text.removesuffix(","))
        except json.JSONDecodeError:
            return text
        return value if isinstance(value, str) else text

    def take(self, line: str) -> None:
        with self.heard:
            self.last.append(line)
            if MatchDevice.ERROR in line:
                self.errors.append(line)
            if MatchDevice.MARK in line:
                try:
                    self.facts.append(json.loads(line.partition(MatchDevice.MARK)[2]) | {"heard": self.clock.monotonic()})
                except json.JSONDecodeError:
                    self.damaged += 1

    def of(self, kind: str) -> list[dict]:
        """The facts of a kind, in the order in which the device wrote them, each with the moment in which it was `heard`."""
        with self.heard:
            return [fact for fact in self.facts if fact["kind"] == kind]

    def between(self, kind: str, first: dict, last: list[dict]) -> list[dict]:
        """The facts of a kind that the device wrote after the first fact and before the last one, when there is one."""
        return [fact for fact in self.of(kind) if fact["heard"] >= first["heard"] and all(fact["heard"] < end["heard"] for end in last)]

    def wait(self, answer: Callable[[], object], what: str, seconds: float) -> object:
        """Waits until the device wrote what `answer` looks for, and fails with its last lines when it ends before or takes longer."""
        end = self.clock.monotonic() + seconds
        while True:
            ended = not self.reader.is_alive()
            found = answer()
            if found:
                return found
            if ended or self.clock.monotonic() > end:
                how = "ended" if ended else f"ran for {seconds:g} seconds"
                raise BuildError(f'The device "{self.name}" {how} and {what}. Its last lines follow, and `{self.log}` holds all of them.', details="\n".join(self.last))
            self.clock.sleep(0.1)

    def wait_for(self, kind: str, what: str, seconds: float) -> dict:
        return self.wait(lambda: self.of(kind), what, seconds)[0]

    def stop(self) -> None:
        """Ends the command as Ctrl+C does, which ends the app that it started too."""
        self.child.interrupt()
        if self.child.wait(MatchDevice.STOP_SECONDS) is None:
            self.child.stop(MatchDevice.STOP_SECONDS)
        self.crash()

    def crash(self) -> None:
        """Ends the command at once, so the app says goodbye to nobody."""
        self.child.kill()
        self.reader.join(MatchDevice.STOP_SECONDS)
