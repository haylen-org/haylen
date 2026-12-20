from pathlib import Path

from haylen.core.errors.haylen_error import HaylenError
from haylen.core.process import Process
from haylen.model.tool_status import ToolStatus
from haylen.platforms.apple.xcodegen import XcodeGen
from haylen.toolchains.build_tools import BuildTools


class XcodeTools:
    """Finds the tools of Xcode that the Apple backend and engine port need on this Mac without changing anything: xcodebuild with its version, the SDK of a platform, which Xcode installs with the platform, CMake and Ninja for the engine and native libraries, and the pinned XcodeGen once a preparation downloaded it."""

    XCODE_HINT = 'Install Xcode from the App Store and select it with "sudo xcode-select --switch /Applications/Xcode.app".'

    # The tools of Xcode answer in under a second, so the bound only tells a command that hangs from one that a busy machine starts slowly.
    ANSWER_SECONDS = 60

    @staticmethod
    def capture(process: Process, command: list[str]) -> Process.Answer | str:
        """Runs a tool of Xcode, or tells in a sentence why it gave no answer: it is missing, it did not start, or it did not answer within the bound."""
        try:
            return process.attempt(command, seconds=XcodeTools.ANSWER_SECONDS)
        except HaylenError as error:
            return error.message

    @staticmethod
    def xcode(process: Process) -> ToolStatus:
        completed = XcodeTools.capture(process, ["xcodebuild", "-version"])
        if isinstance(completed, str):
            return ToolStatus(name="Xcode", role=ToolStatus.Role.HOST, version=None, path=None, problem=f"{completed} {XcodeTools.XCODE_HINT}")
        if completed.code != 0:
            said = completed.error_text.strip().splitlines()
            reason = f', and it says "{said[0]}"' if said else ""
            return ToolStatus(name="Xcode", role=ToolStatus.Role.HOST, version=None, path=None, problem=f'The command "xcodebuild -version" failed{reason}. {XcodeTools.XCODE_HINT}')

        lines = completed.text.strip().splitlines()
        developer = XcodeTools.capture(process, ["xcode-select", "--print-path"])
        folder = developer.text.strip() if isinstance(developer, Process.Answer) else ""
        return ToolStatus(name="Xcode", role=ToolStatus.Role.HOST, version=lines[0] if lines else None, path=Path(folder) if folder else None, problem=None)

    @staticmethod
    def sdk(process: Process, name: str, platform: str) -> ToolStatus:
        """The SDK of Xcode that builds for a platform, such as `iphonesimulator`, which Xcode installs with the platform."""
        version = XcodeTools.capture(process, ["xcrun", "--sdk", name, "--show-sdk-version"])
        if isinstance(version, str):
            return ToolStatus(name=f"SDK {name}", role=ToolStatus.Role.TARGET, version=None, path=None, problem=version)
        path = XcodeTools.capture(process, ["xcrun", "--sdk", name, "--show-sdk-path"])
        if isinstance(path, str):
            return ToolStatus(name=f"SDK {name}", role=ToolStatus.Role.TARGET, version=None, path=None, problem=path)

        folder = path.text.strip()
        if version.code != 0 or path.code != 0 or not folder:
            problem = f'Xcode has no SDK "{name}". Install the platform "{platform}" in the components of the settings of Xcode, or with "xcodebuild -downloadPlatform {platform}".'
            return ToolStatus(name=f"SDK {name}", role=ToolStatus.Role.TARGET, version=None, path=None, problem=problem)
        return ToolStatus(name=f"SDK {name}", role=ToolStatus.Role.TARGET, version=version.text.strip(), path=Path(folder), problem=None)

    @staticmethod
    def host_tools(process: Process) -> list[ToolStatus]:
        """CMake and Ninja, and XcodeGen once it is in `.tools`, since the first preparation of an Apple project downloads the pinned release."""
        tools = [BuildTools.CMAKE.status(process), BuildTools.NINJA.status(process)]
        xcodegen = XcodeGen.status()
        if xcodegen.ready:
            tools.append(xcodegen)
        return tools
