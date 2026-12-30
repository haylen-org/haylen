import os

import pytest

from haylen.cmake.cmake_tree import CMakeTree
from haylen.core.host import Host
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class CMakeTreeTest:
    """The environment that the tools of a tree run with. The Microsoft compiler of a Windows machine writes its messages in English in every tree, whatever the language of its installation, so the prefix of the headers that Ninja reads the dependencies of each object from is the one that the configure of the tree detected, and a compiler cache serves the compiles of a tree and never the probes that ask the compiler for its folders."""

    def test_the_tools_of_a_tree_on_windows_run_with_the_messages_of_the_compiler_in_english(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "windows"))
        recorded = RecordedCommands(tmp_path, {"PATH": "tools"})
        tree = CMakeTree(recorded.context, tmp_path / "tree")

        tree.configure(["cmake", "-B", tree.folder], {"PATH": "tools", "CC": "cl"})
        tree.build(["app"], "Debug")
        tree.install("app", tmp_path / "installed", "Debug")
        assert recorded.options == [{"env": {"PATH": "tools", "CC": "cl", "VSLANG": "1033"}}, {"env": {"PATH": "tools", "VSLANG": "1033"}}, {"env": {"PATH": "tools", "VSLANG": "1033"}}]

    def test_the_tools_of_a_tree_on_other_systems_run_with_the_environment_of_the_command(self, tmp_path, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        recorded = RecordedCommands(tmp_path, {"PATH": "tools"})
        tree = CMakeTree(recorded.context, tmp_path / "tree")

        tree.configure(["cmake", "-B", tree.folder])
        tree.build(["app"], "Debug")
        assert recorded.options == [{"env": None}, {"env": None}]

    @pytest.mark.skipif(Host.system() == "windows", reason="Windows starts no script by the interpreter that its first line names, which the launcher of the test is.")
    def test_the_launcher_of_the_compiles_never_sees_a_probe_of_the_compiler(self, tmp_path):
        project = tmp_path / "project"
        project.mkdir()
        (project / "island.c").write_text("int island(void) { return 1; }\n", encoding="utf-8")
        (project / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 4.0)\nproject(island C)\ninclude(CheckIncludeFile)\ncheck_include_file(stdlib.h HAS_STDLIB)\nadd_library(island STATIC island.c)\n", encoding="utf-8"
        )
        launched = tmp_path / "launched.txt"
        launcher = tmp_path / "launcher.sh"
        launcher.write_text(f'#!/bin/sh\necho "$*" >> "{launched}"\nexec "$@"\n', encoding="utf-8")
        launcher.chmod(0o755)
        fixture = ToolingFixture(tmp_path)
        tree = CMakeTree(fixture.context, tmp_path / "tree")
        environment = {**os.environ, "CMAKE_C_COMPILER_LAUNCHER": str(launcher), "CMAKE_CXX_COMPILER_LAUNCHER": str(launcher)}

        tree.configure(["cmake", "-S", project, "-B", tree.folder, *CMakeTree.generator()], environment)
        assert not launched.exists()
        assert "Manually-specified variables" not in fixture.context.terminal.log.read_text(encoding="utf-8")

        tree.build(["island"], "Debug")
        assert [line.split()[-1].rsplit("/", 1)[-1] for line in launched.read_text(encoding="utf-8").splitlines()] == ["island.c"]
