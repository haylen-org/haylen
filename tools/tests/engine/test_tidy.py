import json
import re
from pathlib import Path

import pytest

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.engine.suite_shard import SuiteShard
from haylen.engine.tidy import Tidy
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.llvm import Llvm
from tests.support.recorded_commands import RecordedCommands


class TidyTest:
    """The check of the rules of the code with clang-tidy: it covers the sources of the engine, of its Lua layer and of its host tools that the tree of this machine compiles, or the chosen ones among them, once the build made what they include."""

    @pytest.fixture
    def tree(self, tmp_path, monkeypatch) -> Path:
        monkeypatch.setattr(Repository, "ROOT", tmp_path)
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "build")
        monkeypatch.setattr(EngineTree, "command", lambda self, configuration, *options: ["cmake", *options])
        monkeypatch.setattr(EngineTree, "ensure", lambda self, command, env=None: None)
        monkeypatch.setattr(type(BuildTools.NINJA), "require", lambda self: Path(f"/usr/bin/{self.name}"))
        monkeypatch.setattr(Llvm, "clang_tidy", staticmethod(lambda requested, environment: Path("/opt/llvm@22/bin/clang-tidy")))

        tree = tmp_path / "build" / EngineTree.host_name("Debug")
        tree.mkdir(parents=True)
        files = ("engine/src/core/Log.cpp", "engine/lua/src/My Folder/Stack.cpp", "engine/tests/core/LogTests.cpp", "build/generated.cpp")
        entries = [{"directory": str(tree), "file": str(tmp_path / file)} for file in files]
        (tree / "compile_commands.json").write_text(json.dumps(entries), encoding="utf-8")
        (tree / "build.ninja").write_text("build cmake_object_order_depends_target_haylen-engine: phony a.h\nbuild all: phony\n", encoding="utf-8")
        return tree

    def test_the_check_runs_every_source_of_the_engine_after_the_files_it_needs(self, tmp_path, tree):
        recorded = RecordedCommands(tmp_path)

        assert Tidy(recorded.context).run([], None) == {"tree": str(tree), "sources": 2, "shard": None}, "The tests and the generated sources stay out of the check."

        assert recorded.commands == [
            [str(Path("/usr/bin/ninja")), "-C", str(tree), "build.ninja"],
            [str(Path("/usr/bin/ninja")), "-C", str(tree), "-f", "tidy.ninja", "-j", "4", "-k", "0", "haylen-tidy"],
        ]
        assert (tree / "tidy.ninja").read_text(encoding="utf-8").splitlines() == [
            "# Written by the tooling for the check of the sources with clang-tidy.",
            "include build.ninja",
            "rule haylen_tidy",
            f"  command = {Path('/opt/llvm@22/bin/clang-tidy')} --quiet -p {tree} $source",
            "  description = Checking $source",
            "build haylen-tidy-prepared: phony cmake_object_order_depends_target_haylen-engine",
            "build haylen-tidy-0: haylen_tidy || haylen-tidy-prepared",
            f"  source = {Terminal.command_line([str(tmp_path.resolve() / 'engine/lua/src/My Folder/Stack.cpp')])}",
            "build haylen-tidy-1: haylen_tidy || haylen-tidy-prepared",
            f"  source = {tmp_path.resolve() / 'engine/src/core/Log.cpp'}",
            "build haylen-tidy: phony haylen-tidy-0 haylen-tidy-1",
        ]

    def test_the_shards_together_check_each_source_once(self, tmp_path, tree):
        checked = []
        for index in (1, 2):
            assert Tidy(RecordedCommands(tmp_path).context).run([], None, SuiteShard(index, 2))["sources"] == 1
            checked += [line for line in (tree / "tidy.ninja").read_text(encoding="utf-8").splitlines() if line.startswith("  source = ")]

        assert len(set(checked)) == 2

    def test_the_check_takes_the_chosen_files_and_folders_alone(self, tmp_path, tree):
        assert Tidy(RecordedCommands(tmp_path).context).run([str(tmp_path / "engine/src/core")], None)["sources"] == 1

        with pytest.raises(InvalidOptionError, match=re.escape("No source that this machine compiles lies in the given paths.")):
            Tidy(RecordedCommands(tmp_path).context).run([str(tmp_path / "engine/tests")], None)
