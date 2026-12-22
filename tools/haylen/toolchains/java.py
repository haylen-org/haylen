import shutil
from collections.abc import Mapping
from pathlib import Path

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.model.tool_status import ToolStatus


class Java:
    """The JDK that Gradle and the Android tools use: the one of `JAVA_HOME`, or else the one on the path."""

    # The JDK answers its version in under a second, so the bound only tells a command that hangs from one that a busy machine starts slowly.
    ANSWER_SECONDS = 60

    def __init__(self, environment: Mapping[str, str]) -> None:
        self.environment = environment

    def find(self, name: str) -> Path | None:
        home = self.environment.get("JAVA_HOME")
        if home and (Path(home) / "bin" / Host.executable(name)).is_file():
            return Path(home) / "bin" / Host.executable(name)
        found = shutil.which(name, path=self.environment.get("PATH"))
        return Path(found) if found else None

    def tool(self, name: str) -> Path:
        """A command of the JDK, such as `java` or `keytool`."""
        found = self.find(name)
        if found is None:
            raise MissingToolchainError(f'The command "{name}" of the JDK was not found. Install JDK 17 or newer and set "JAVA_HOME" to its folder.')
        return found

    def version(self, process: Process) -> str | None:
        """The first line that the JDK writes about its version, such as `openjdk version "21.0.2"`, or nothing without a JDK."""
        found = self.find("java")
        if found is None:
            return None
        answer = process.attempt([found, "-version"], seconds=Java.ANSWER_SECONDS)
        lines = answer.error_text.strip().splitlines() or answer.text.strip().splitlines()
        return lines[0] if answer.code == 0 and lines else None

    def status(self) -> ToolStatus:
        found = self.find("java")
        problem = None if found else 'No JDK was found. Install JDK 17 or newer and set "JAVA_HOME" to its folder.'
        return ToolStatus(name="JDK", role=ToolStatus.Role.HOST, version=None, path=found, problem=problem)
