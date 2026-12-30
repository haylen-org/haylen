import json
import shlex
import shutil
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import ClassVar

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.engine.cpp_example import CppExample
from haylen.engine.tidy import Tidy
from haylen.toolchains.build_tools import BuildTools


class CppExampleCheck:
    """Checks that the whole C++ examples of the docs compile against the public headers of the engine, of its Lua layer and of its test kit, with the compile command of a test of the tree of this machine and without building the engine, since the compiler only reads each example. An error names the page and the line of the docs."""

    DOCS: ClassVar = "docs"
    BUILD: ClassVar = "examples.ninja"
    TARGET: ClassVar = "haylen-examples"
    FOLDER: ClassVar = "examples"
    # The tests of the Lua layer compile against everything that an example may include.
    REFERENCE: ClassVar = "engine/lua/tests"
    PRIVATE: ClassVar = ("engine/src", "engine/lua/src", "engine/tools")
    HEADERS: ClassVar = ("engine/include", "engine/lua/include", "engine/test/include")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, paths: Sequence[str]) -> dict[str, object]:
        if Host.system() == "windows":
            raise UnsupportedTargetError("The examples of the docs compile with Clang or GCC. Run the command on a Mac or a Linux machine.")
        examples = CppExampleCheck.examples([Path(path).resolve() for path in paths])
        if not examples:
            raise InvalidOptionError('No page in the given paths holds a C++ example with its includes. Name pages or folders of "docs".')
        tree = EngineTree(self.context, EngineTree.host_name("Debug"))
        tree.ensure(tree.command("Debug", *EngineTree.host_options()))
        ninja = BuildTools.NINJA.require()
        self.context.process.run([ninja, "-C", tree.folder, "build.ninja"])

        folder = tree.folder / CppExampleCheck.FOLDER
        shutil.rmtree(folder, ignore_errors=True)
        files = [CppExampleCheck.write(folder, example) for example in examples]
        command = CppExampleCheck.command(json.loads((tree.folder / "compile_commands.json").read_text(encoding="utf-8")))
        (tree.folder / CppExampleCheck.BUILD).write_text(CppExampleCheck.ninja_file(tree.folder, command, files), encoding="utf-8")

        self.context.terminal.step(f"Checking {len(examples)} C++ examples of the docs")
        # The check goes on after an error, so one run reports every example that a change broke.
        self.context.process.run([ninja, "-C", tree.folder, "-f", CppExampleCheck.BUILD, "-j", str(self.context.jobs), "-k", "0", CppExampleCheck.TARGET])
        self.context.terminal.success(f"The {len(examples)} C++ examples of the docs compile.")
        return {"tree": str(tree.folder), "examples": len(examples)}

    @staticmethod
    def examples(chosen: Sequence[Path]) -> list[CppExample]:
        """The whole examples of every page of the docs, or of the pages in the chosen files and folders."""
        pages = sorted((Repository.ROOT / CppExampleCheck.DOCS).rglob("*.md"))
        taken = [page for page in pages if not chosen or any(page.resolve().is_relative_to(path) for path in chosen)]
        return [example for page in taken for example in CppExample.read(page.relative_to(Repository.ROOT).as_posix(), page.read_text(encoding="utf-8"))]

    @staticmethod
    def write(folder: Path, example: CppExample) -> Path:
        """Writes an example into the folder of its page, next to the files that the examples of the page include."""
        page = folder / Path(example.page).with_suffix("")
        for name, text in {example.name: example.source(), **example.files()}.items():
            file = page / name
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text, encoding="utf-8")
        return page / example.name

    @staticmethod
    def command(database: Sequence[Mapping[str, str]]) -> list[str]:
        """The compiler with the options that a test of the Lua layer compiles with, without its files, its warnings and what makes an object, since an example only has to compile."""
        reference = Repository.ROOT / CppExampleCheck.REFERENCE
        entry = next(entry for entry in database if entry["file"].endswith(".cpp") and Path(entry["directory"], entry["file"]).is_relative_to(reference))
        arguments = shlex.split(entry["command"])
        # The compiler cache may stand before the compiler.
        compiler = next(place for place, argument in enumerate(arguments) if "++" in Path(argument).name)
        # An example never reaches the private headers that a test sees.
        own = tuple(f"-I{Repository.ROOT / sources}" for sources in CppExampleCheck.PRIVATE)
        kept = [arguments[compiler]]
        rest = iter(arguments[compiler + 1 :])
        for argument in rest:
            if argument in ("-o", "-c", "-MF", "-MT", "-MQ"):
                next(rest, None)
            elif not argument.startswith(("-W", "-MD", "-g", *own)):
                kept.append(argument)
        return [*kept, *(f"-I{Repository.ROOT / headers}" for headers in CppExampleCheck.HEADERS), "-Werror", "-Wno-pragma-once-outside-header", "-fsyntax-only"]

    @staticmethod
    def ninja_file(folder: Path, command: Sequence[str], files: Sequence[Path]) -> str:
        """The Ninja file that compiles each example once the build made the files that the headers need. The outputs of its steps never exist, so every run checks every example."""
        prepared = [line.removeprefix("build ").split(":")[0] for line in (folder / "build.ninja").read_text(encoding="utf-8").splitlines() if line.startswith(Tidy.PREPARED)]
        lines = [
            "# Written by the tooling for the check of the examples of the docs.",
            "include build.ninja",
            "rule haylen_example",
            f"  command = {Terminal.command_line(list(command)).replace('$', '$$')} -I$page $source",
            "  description = Checking $source",
            f"build haylen-examples-prepared: phony {' '.join(sorted(prepared))}",
        ]
        for index, file in enumerate(files):
            source, page = (Terminal.command_line([str(path)]).replace("$", "$$") for path in (file, file.parent))
            lines += [f"build haylen-example-{index}: haylen_example || haylen-examples-prepared", f"  source = {source}", f"  page = {page}"]
        lines += [f"build {CppExampleCheck.TARGET}: phony {' '.join(f'haylen-example-{index}' for index in range(len(files)))}", ""]
        return "\n".join(lines)
