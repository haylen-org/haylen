from collections.abc import Sequence
from pathlib import Path

import pytest

from haylen.cli.application import Application
from haylen.cli.command_session import CommandSession
from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.engine.engine_tests import EngineTests
from haylen.engine.skipped_tests import SkippedTests
from tests.support.recorded_commands import RecordedCommands


class SkippedTestsTest:
    """A run of the tests names the ones that skipped, each with its sentence, and fails on those that a package of the system would run only when it is asked to."""

    LIMIT = "The device draws no pass of two views."
    PACKAGE = 'Videos play on Linux through GStreamer, which this system lacks. Install GStreamer 1, such as the package "gstreamer1.0-libav".'

    @staticmethod
    def case(suite: str, name: str, reason: str, properties: str = "") -> str:
        """A skipped test as GoogleTest writes it, with the place in the code before the sentence."""
        message = reason.replace('"', "&quot;")
        return f'<testcase name="{name}" status="run" result="skipped" classname="{suite}"><skipped message="engine/tests/Tests.cpp:29&#x0A;{message}&#x0A;"></skipped>{properties}</testcase>'

    @staticmethod
    def write(folder: Path) -> None:
        """What two programs of one run write, one of them with a test that lacks a package."""
        limit = [SkippedTestsTest.case("Devices/GpuPassTest", name, SkippedTestsTest.LIMIT) for name in ("DrawsBothEyes/vulkan", "ClearsBothEyes/vulkan")]
        missing = '<properties><property name="missingPackage" value="true"/></properties>'
        passed = '<testcase name="PlaysASound" status="run" result="completed" classname="AudioTest"/>'
        package = SkippedTestsTest.case("LinuxVideoDecoderTest", "DecodesAClip", SkippedTestsTest.PACKAGE, missing)
        for name, cases in (("a", [*limit, passed]), ("b", [package])):
            (folder / f"{name}.xml").write_text(f'<?xml version="1.0"?><testsuites><testsuite>{"".join(cases)}</testsuite></testsuites>', encoding="utf-8")

    @staticmethod
    def recorded(tmp_path, monkeypatch, fails: bool = False) -> RecordedCommands:
        """A context whose test programs are built and write their results into the folder that the run names."""
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "trees")
        recorded = RecordedCommands(tmp_path)
        tree = EngineTree(recorded.context, EngineTree.host_name("Debug", None))
        for program in EngineTests.TARGETS:
            tree.binary(program).parent.mkdir(parents=True, exist_ok=True)
            tree.binary(program).touch()

        def run(command: Sequence[object], **options: object) -> None:
            SkippedTestsTest.write(Path(options["env"][SkippedTests.VARIABLE]))
            if fails:
                raise BuildError("A test failed.")

        recorded.context.process.run = run
        return recorded

    @staticmethod
    def run(recorded: RecordedCommands, *words: str) -> object:
        parser, commands = Application.parser()
        arguments = parser.parse_args(["engine", "test", *words])
        return commands[arguments.command_path].run(arguments, CommandSession(recorded.context, False))

    def test_a_run_names_each_skipped_test_once_with_its_sentence(self, tmp_path, monkeypatch):
        recorded = SkippedTestsTest.recorded(tmp_path, monkeypatch)
        result = SkippedTestsTest.run(recorded, "--run-only")
        assert result["skipped"] == [
            {"reason": SkippedTestsTest.PACKAGE, "missingPackage": True, "tests": ["LinuxVideoDecoderTest.DecodesAClip"]},
            {"reason": SkippedTestsTest.LIMIT, "missingPackage": False, "tests": ["Devices/GpuPassTest.ClearsBothEyes/vulkan", "Devices/GpuPassTest.DrawsBothEyes/vulkan"]},
        ]
        shown = recorded.output.getvalue()
        assert "Skipped tests  3" in shown
        assert shown.count(SkippedTestsTest.LIMIT) == 1
        assert "PlaysASound" not in shown

    def test_a_run_that_failed_names_the_skipped_tests_too(self, tmp_path, monkeypatch):
        recorded = SkippedTestsTest.recorded(tmp_path, monkeypatch, fails=True)
        with pytest.raises(BuildError, match=r"A test failed\."):
            SkippedTestsTest.run(recorded, "--run-only")
        assert "LinuxVideoDecoderTest.DecodesAClip" in recorded.output.getvalue()

    def test_a_machine_that_installs_everything_fails_on_a_missing_package_alone(self, tmp_path, monkeypatch):
        recorded = SkippedTestsTest.recorded(tmp_path, monkeypatch)
        with pytest.raises(BuildError, match="lacks packages that 1 of the tests need") as failure:
            SkippedTestsTest.run(recorded, "--run-only", "--require-packages")
        assert "LinuxVideoDecoderTest.DecodesAClip" in str(failure.value)
        assert "GpuPassTest" not in str(failure.value)

    def test_a_run_of_other_checks_takes_no_look_at_the_packages(self, tmp_path, monkeypatch):
        recorded = SkippedTestsTest.recorded(tmp_path, monkeypatch)
        for words in (["--build-only"], ["--gltf"], ["--target", "web"]):
            with pytest.raises(UnsupportedTargetError, match='The option "--require-packages" looks at the engine tests and the GPU tests'):
                SkippedTestsTest.run(recorded, "--require-packages", *words)
