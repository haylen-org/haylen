import functools
import subprocess
from pathlib import Path

import pytest

from haylen.core.process import Process
from haylen.toolchains.xcode_tools import XcodeTools
from tests.support.tooling_fixture import ToolingFixture


class XcodeToolsTest:
    @staticmethod
    def run(answers: dict[str, object], command: list, **options: object) -> subprocess.CompletedProcess:
        outcome = answers[command[0]]
        if isinstance(outcome, BaseException):
            raise outcome
        return outcome

    @staticmethod
    def process(folder: Path) -> Process:
        return ToolingFixture(folder).context.process

    @staticmethod
    def answer(monkeypatch: pytest.MonkeyPatch, answers: dict[str, object]) -> None:
        """Answers each tool of Xcode by its name with a completed process, or raises the error that its answer holds."""
        monkeypatch.setattr(subprocess, "run", functools.partial(XcodeToolsTest.run, answers))

    def test_reads_the_version_of_xcode_and_its_folder(self, monkeypatch, tmp_path):
        XcodeToolsTest.answer(
            monkeypatch,
            {
                "xcodebuild": subprocess.CompletedProcess([], 0, b"Xcode 27.2\nBuild version 27C5\n", (b"")),
                "xcode-select": subprocess.CompletedProcess([], 0, b"/Applications/Xcode.app/Contents/Developer\n", (b"")),
            },
        )

        status = XcodeTools.xcode(XcodeToolsTest.process(tmp_path))

        assert (status.version, status.path, status.problem) == ("Xcode 27.2", Path("/Applications/Xcode.app/Contents/Developer"), None)

    def test_an_xcodebuild_that_does_not_answer_in_time_is_reported_with_the_bound(self, monkeypatch, tmp_path):
        XcodeToolsTest.answer(monkeypatch, {"xcodebuild": subprocess.TimeoutExpired(["xcodebuild", "-version"], XcodeTools.ANSWER_SECONDS)})

        status = XcodeTools.xcode(XcodeToolsTest.process(tmp_path))

        expected = f'The command "xcodebuild" did not end within {XcodeTools.ANSWER_SECONDS} seconds, so it was stopped. {XcodeTools.XCODE_HINT}'
        assert status.problem == expected

    def test_an_xcodebuild_that_does_not_start_is_reported_with_the_reason_of_the_system(self, monkeypatch, tmp_path):
        XcodeToolsTest.answer(monkeypatch, {"xcodebuild": FileNotFoundError(2, "No such file or directory")})

        status = XcodeTools.xcode(XcodeToolsTest.process(tmp_path))

        assert status.problem == f'The command "xcodebuild" was not found. Install it, or add its folder to "PATH". {XcodeTools.XCODE_HINT}'

    def test_an_xcodebuild_that_fails_is_reported_with_what_it_says(self, monkeypatch, tmp_path):
        said = "xcode-select: error: tool 'xcodebuild' requires Xcode, but active developer directory '/Library/Developer/CommandLineTools' is a command line tools instance"
        XcodeToolsTest.answer(monkeypatch, {"xcodebuild": subprocess.CompletedProcess([], 1, b"", (said + "\n").encode())})

        status = XcodeTools.xcode(XcodeToolsTest.process(tmp_path))

        assert status.problem == f'The command "xcodebuild -version" failed, and it says "{said}". {XcodeTools.XCODE_HINT}'

    def test_an_xcrun_that_does_not_start_is_not_taken_for_a_missing_sdk(self, monkeypatch, tmp_path):
        XcodeToolsTest.answer(monkeypatch, {"xcrun": PermissionError(13, "Permission denied")})

        status = XcodeTools.sdk(XcodeToolsTest.process(tmp_path), "iphonesimulator", "iOS")

        assert status.problem == 'The command "xcrun" does not start, and the system says "Permission denied".'

    def test_a_missing_sdk_names_the_platform_to_install(self, monkeypatch, tmp_path):
        XcodeToolsTest.answer(monkeypatch, {"xcrun": subprocess.CompletedProcess([], 1, b"", (b'xcrun: error: SDK "xros" cannot be located\n'))})

        status = XcodeTools.sdk(XcodeToolsTest.process(tmp_path), "xros", "visionOS")

        assert status.problem == 'Xcode has no SDK "xros". Install the platform "visionOS" in the components of the settings of Xcode, or with "xcodebuild -downloadPlatform visionOS".'

    def test_an_xcode_without_the_metal_toolchain_names_the_command_that_installs_it(self, monkeypatch, tmp_path):
        said = b"error: cannot execute tool 'metal' due to missing Metal Toolchain; use: xcodebuild -downloadComponent MetalToolchain\n"
        XcodeToolsTest.answer(monkeypatch, {"xcrun": subprocess.CompletedProcess([], 1, b"", said)})

        status = XcodeTools.metal(XcodeToolsTest.process(tmp_path), "macosx")

        assert (
            status.problem
            == 'Xcode has no Metal toolchain for the SDK "macosx", which precompiles the shaders of the engine and of apps. Install it with "xcodebuild -downloadComponent MetalToolchain".'
        )
