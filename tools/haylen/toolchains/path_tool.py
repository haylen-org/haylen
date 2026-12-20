import shutil
from dataclasses import dataclass
from pathlib import Path

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.process import Process
from haylen.model.tool_status import ToolStatus


@dataclass(frozen=True)
class PathTool:
    """A build tool that this machine provides on its path, such as CMake, Ninja or clang-format, which the tooling finds and never installs. The install hint says how to get it."""

    # The first start of a tool takes under a second even on the cold disk of a fresh CI runner, so the bound only tells a command that hangs from one that a busy machine starts slowly.
    VERSION_SECONDS = 60

    name: str
    install: str

    def find(self) -> Path | None:
        found = shutil.which(self.name)
        return Path(found) if found else None

    def require(self) -> Path:
        found = self.find()
        if found is None:
            raise MissingToolchainError(f'The command "{self.name}" was not found. {self.install}')
        return found

    def status(self, process: Process) -> ToolStatus:
        """Tells whether the tool is on the path and its version, which the first line of `--version` names, or why it does not answer."""
        found = self.find()
        if found is None:
            return ToolStatus(name=self.name, role=ToolStatus.Role.HOST, version=None, path=None, problem=f'The command "{self.name}" was not found. {self.install}')
        try:
            answer = process.attempt([found, "--version"], seconds=PathTool.VERSION_SECONDS)
        except HaylenError as error:
            return ToolStatus(name=self.name, role=ToolStatus.Role.HOST, version=None, path=found, problem=error.message)
        lines = answer.text.strip().splitlines()
        return ToolStatus(name=self.name, role=ToolStatus.Role.HOST, version=lines[0] if lines else None, path=found, problem=None)
