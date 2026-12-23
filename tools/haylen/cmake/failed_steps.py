import json
import re
from pathlib import Path

from haylen.core.repository import Repository


class FailedSteps:
    """The steps of a build of Ninja that failed, which it collects from the lines that Ninja writes as the build goes on after them."""

    FAILED = re.compile(r"FAILED: (?:\[code=-?\w+\] )?(.+)")

    def __init__(self, folder: Path) -> None:
        self.folder = folder
        self.outputs: list[str] = []

    def read(self, line: str) -> None:
        if failed := FailedSteps.FAILED.match(line.strip()):
            self.outputs.append(failed[1])

    def names(self) -> list[str]:
        """The source of every compile that failed and the output of every other step that did, such as a shader package or a program, each once in the order they failed."""
        sources = self.sources()
        return list(dict.fromkeys(sources.get(self.folder / output) or output.split(" ")[0] for output in self.outputs))

    def sources(self) -> dict[Path, str]:
        """Maps the object of each compile command of the tree to its source."""
        database = self.folder / "compile_commands.json"
        if not database.is_file():
            return {}
        entries = json.loads(database.read_text(encoding="utf-8"))
        return {self.folder / entry["output"]: Repository.shown(Path(entry["file"])) for entry in entries}
