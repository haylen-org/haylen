import json
from collections.abc import Sequence
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.engine.suite_shard import SuiteShard
from haylen.toolchains.build_tools import BuildTools
from haylen.toolchains.llvm import Llvm


class Tidy:
    """Checks the sources of the engine, of its Lua layer and of its host tools, and the headers they include, against the rules of the code that `.clang-tidy` lists, such as the names of types and members, with clang-tidy and the compile commands of the tree of this machine. Every finding is an error."""

    ROOTS = ("engine/src", "engine/lua/src", "engine/tools")
    BUILD = "tidy.ninja"
    TARGET = "haylen-tidy"
    # CMake gives each target a phony target that makes what its sources need before they compile, such as generated headers.
    PREPARED = "build cmake_object_order_depends_target_"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, paths: Sequence[str], llvm: str | None, shard: SuiteShard | None = None) -> dict[str, object]:
        clang_tidy = Llvm.clang_tidy(llvm, self.context.environment)
        tree = EngineTree(self.context, EngineTree.host_name("Debug"))
        tree.ensure(tree.command("Debug", *EngineTree.host_options()))
        ninja = BuildTools.NINJA.require()
        self.context.process.run([ninja, "-C", tree.folder, "build.ninja"])

        sources = Tidy.sources(tree.folder, [Path(path).resolve() for path in paths])
        if not sources:
            raise InvalidOptionError('No source that this machine compiles lies in the given paths. Name files or folders of "engine/src", "engine/lua/src" or "engine/tools".')
        if shard is not None:
            sources = [source for place, source in enumerate(sources) if shard.takes(place)]
        (tree.folder / Tidy.BUILD).write_text(Tidy.ninja_file(tree.folder, clang_tidy, sources), encoding="utf-8")

        self.context.terminal.step(f"Checking {len(sources)} sources of the engine with clang-tidy")
        # The check goes on after a finding, so one run reports every finding of a change.
        self.context.process.run([ninja, "-C", tree.folder, "-f", Tidy.BUILD, "-j", str(self.context.jobs), "-k", "0", Tidy.TARGET])
        self.context.terminal.success(f"The {len(sources)} sources follow the rules of the code.")
        return {"tree": str(tree.folder), "sources": len(sources), "shard": shard.describe() if shard else None}

    @staticmethod
    def sources(folder: Path, chosen: Sequence[Path]) -> list[Path]:
        """The sources of the compile commands of a tree that the check covers, or those of them that lie in the chosen files and folders."""
        roots = [Repository.ROOT / root for root in Tidy.ROOTS]
        database = json.loads((folder / "compile_commands.json").read_text(encoding="utf-8"))
        files = {Path(entry["directory"], entry["file"]).resolve() for entry in database}
        covered = [file for file in files if any(file.is_relative_to(root) for root in roots)]
        return sorted(file for file in covered if not chosen or any(file.is_relative_to(path) for path in chosen))

    @staticmethod
    def ninja_file(folder: Path, clang_tidy: Path, sources: Sequence[Path]) -> str:
        """The Ninja file that checks each source once the build made the files that the sources of its targets need. The outputs of its steps never exist, so every run checks every source."""
        prepared = [line.removeprefix("build ").split(":")[0] for line in (folder / "build.ninja").read_text(encoding="utf-8").splitlines() if line.startswith(Tidy.PREPARED)]
        command = Terminal.command_line([str(clang_tidy), "--quiet", "-p", str(folder)]).replace("$", "$$")
        lines = [
            "# Written by the tooling for the check of the sources with clang-tidy.",
            "include build.ninja",
            "rule haylen_tidy",
            f"  command = {command} $source",
            "  description = Checking $source",
            f"build haylen-tidy-prepared: phony {' '.join(sorted(prepared))}",
        ]
        for index, source in enumerate(sources):
            lines += [f"build haylen-tidy-{index}: haylen_tidy || haylen-tidy-prepared", f"  source = {Terminal.command_line([str(source)]).replace('$', '$$')}"]
        lines += [f"build {Tidy.TARGET}: phony {' '.join(f'haylen-tidy-{index}' for index in range(len(sources)))}", ""]
        return "\n".join(lines)
