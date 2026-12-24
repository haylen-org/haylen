import os
from pathlib import Path

import pytest

from haylen.toolchains.blender import Blender
from tests.support.recorded_commands import RecordedCommands


class BlenderTest:
    @pytest.fixture(autouse=True)
    def no_installed_blender(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        """Every test sees only the Blender that it names, never the one that this machine installed."""
        monkeypatch.setattr(Blender, "MACOS", tmp_path / "missing" / "Blender")

    @staticmethod
    def program(folder: Path, name: str = "blender") -> Path:
        program = folder / "bin" / (f"{name}.exe" if os.name == "nt" else name)
        program.parent.mkdir(parents=True, exist_ok=True)
        program.write_text("#!/bin/sh\n", encoding="utf-8")
        program.chmod(0o755)
        return program

    @staticmethod
    def recorded(folder: Path, environment: dict[str, str], printed: str) -> RecordedCommands:
        return RecordedCommands(folder, environment, answer=lambda command: printed)

    def test_the_variable_names_the_program_and_a_missing_one_finds_nothing(self, tmp_path: Path):
        program = BlenderTest.program(tmp_path, "my-blender")

        assert Blender.find({"HAYLEN_BLENDER": str(program), "PATH": ""}) == program
        assert Blender.find({"HAYLEN_BLENDER": str(tmp_path / "nothing"), "PATH": str(program.parent)}) is None

    def test_the_command_blender_of_the_path_is_found_without_the_variable(self, tmp_path: Path):
        program = BlenderTest.program(tmp_path)

        assert Blender.find({"PATH": str(program.parent)}) == program

    def test_the_status_holds_the_version_that_blender_prints(self, tmp_path: Path):
        program = BlenderTest.program(tmp_path)
        environment = {"HAYLEN_BLENDER": str(program)}
        recorded = BlenderTest.recorded(tmp_path, environment, "Blender 4.5.3 LTS\n\tbuild date: 2026-11-04\n")

        status = Blender.status(recorded.context.process, environment)

        assert (status.version, status.path, status.problem) == ("4.5.3", program, None)
        assert recorded.commands == [[str(program), "--version"]]

    def test_a_blender_older_than_the_importers_is_a_problem_that_names_both_versions(self, tmp_path: Path):
        program = BlenderTest.program(tmp_path)
        environment = {"HAYLEN_BLENDER": str(program)}
        recorded = BlenderTest.recorded(tmp_path, environment, "Blender 3.6.2\n")

        status = Blender.status(recorded.context.process, environment)

        assert status.problem == f"The Blender at `{program}` is version 3.6.2, and the conversion of models needs Blender 4.2 or later. {Blender.INSTALL}"

    def test_a_machine_without_blender_says_how_to_install_it(self, tmp_path: Path):
        recorded = BlenderTest.recorded(tmp_path, {"PATH": ""}, "")

        status = Blender.status(recorded.context.process, {"PATH": ""})

        assert (status.path, status.problem) == (None, f"No Blender was found, which converts models of other formats than glTF. {Blender.INSTALL}")
        assert recorded.commands == []
