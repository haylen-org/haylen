import collections
from collections.abc import Mapping

from haylen.core.terminal import Terminal


class LabeledTerminal(Terminal):
    """The terminal of a run that plays beside the one that the developer follows, such as the server beside its client: every line prints through the terminal of the command with a label in front, above the line that the developer types, and the last lines stay for the error of a run that fails."""

    # The lines that an error shows of the run.
    TAIL_LINES = 20

    def __init__(self, origin: Terminal, environment: Mapping[str, str], label: str) -> None:
        """Takes the terminal of the command, whose streams, log and verbosity the run shares, the environment that decides the color and the label of the run."""
        super().__init__(origin.stdout, origin.stderr, environment, origin.log, structured=origin.structured)
        self.verbose = origin.verbose
        self.origin = origin
        self.label = label
        self.tail: collections.deque[str] = collections.deque(maxlen=LabeledTerminal.TAIL_LINES)

    def write(self, text: str, error: bool = False) -> None:
        lines = text.split("\n")
        self.tail.extend(Terminal.ESCAPE.sub("", line) for line in lines)
        shown = Terminal.paint(f"[{self.label}]", self.stderr_color if error else self.stdout_color, Terminal.LABEL)
        self.origin.write("\n".join(f"{shown} {line}".rstrip() for line in lines), error)

    def progress(self, line: str) -> None:
        self.origin.progress(line)

    def end_progress(self) -> None:
        self.origin.end_progress()
