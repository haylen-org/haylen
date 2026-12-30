import ast
import builtins
import re
import sys
import tomllib
from importlib.metadata import packages_distributions

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class ArchitectureTest:
    """The rules of the Python of the repository whose breach a person meets: a module that fails to import without a home folder, a failure that reaches them as a trace instead of a sentence, and a process or a wait without a bound."""

    # The entry point of the command line, which ends the process with its status.
    COMMAND_LINE = "tools/haylen/cli/application.py"
    # What starts a process or waits, which only the modules of `PROCESS_MODULES` use, and the code of the tooling and of the backend of the test port, which reach them through those modules.
    DIRECT = frozenset(
        {
            *(("subprocess", name) for name in ("run", "Popen", "call", "check_call", "check_output", "getoutput", "getstatusoutput")),
            ("os", "system"),
            ("os", "popen"),
            ("time", "sleep"),
            ("time", "monotonic"),
        }
    )
    PROCESS_MODULES = frozenset({"tools/haylen/core/process.py", "tools/haylen/core/child.py", "tools/haylen/core/clock.py"})
    PROCESS_FOLDERS = ("tools/haylen/", "engine/tests/data/port/testport/")
    # The Python of Blender, whose own interpreter runs the scripts that import it.
    BLENDER = frozenset({"bpy", "pxr"})

    @staticmethod
    def raised_builtins(name: str, text: str) -> list[str]:
        """Returns the raises of a Python file that name a built-in exception instead of a typed error of `haylen.core.errors`, apart from the `SystemExit` with which the command line ends."""
        found = []
        for node in ast.walk(ast.parse(text)):
            if not isinstance(node, ast.Raise) or node.exc is None:
                continue
            raised = node.exc.func if isinstance(node.exc, ast.Call) else node.exc
            if not isinstance(raised, ast.Name) or not isinstance(getattr(builtins, raised.id, None), type):
                continue
            if raised.id == "SystemExit" and name == ArchitectureTest.COMMAND_LINE:
                continue
            found.append(f"{name}:{node.lineno} raises {raised.id}")
        return found

    @staticmethod
    def import_time_folders(name: str, tree: ast.Module) -> list[str]:
        """Returns the class constants that look up the home or the current folder, which runs when the module is imported, so a process without a home folder, such as one that a program starts with a bare environment on Windows, fails to import the tooling."""
        found = []
        for node in (node for node in tree.body if isinstance(node, ast.ClassDef)):
            for statement in (statement for statement in node.body if isinstance(statement, ast.Assign | ast.AnnAssign) and statement.value is not None):
                calls = (call for call in ast.walk(statement.value) if isinstance(call, ast.Call))
                if any(ast.unparse(call.func) in ("Path.home", "Path.cwd") for call in calls):
                    found.append(f"{name}:{statement.lineno} looks up a folder when the module is imported")
        return found

    @staticmethod
    def direct_processes(name: str, text: str) -> list[str]:
        """Returns the places of a Python file that start a process or wait without `Process`, `Child` and `Clock`, through which every process starts with its bounds and every wait takes its time, which tests move themselves."""
        found = []
        for node in ast.walk(ast.parse(text)):
            if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Name) and (node.value.id, node.attr) in ArchitectureTest.DIRECT:
                found.append(f"{name}:{node.lineno} uses {node.value.id}.{node.attr}")
            elif isinstance(node, ast.ImportFrom) and node.module is not None:
                found += [f"{name}:{node.lineno} imports {node.module}.{alias.name}" for alias in node.names if (node.module, alias.name) in ArchitectureTest.DIRECT]
        return found

    @staticmethod
    def imported_modules(text: str) -> set[str]:
        """Returns the first names of the modules that a Python file imports, wherever it does."""
        names = set()
        for node in ast.walk(ast.parse(text)):
            if isinstance(node, ast.Import):
                names |= {alias.name.split(".")[0] for alias in node.names}
            elif isinstance(node, ast.ImportFrom) and node.module is not None:
                names.add(node.module.split(".")[0])
        return names

    def test_the_tooling_imports_only_the_packages_that_an_installation_brings(self):
        project = tomllib.loads((Repository.ROOT / "pyproject.toml").read_text(encoding="utf-8"))["project"]
        installed = {re.split(r"[=;\s]", entry, maxsplit=1)[0] for entry in project["dependencies"]}
        packages = packages_distributions()
        found = []
        for name in (name for name in TrackedFiles.names("*.py") if name.startswith("tools/haylen/")):
            foreign = ArchitectureTest.imported_modules((Repository.ROOT / name).read_text(encoding="utf-8")) - sys.stdlib_module_names - ArchitectureTest.BLENDER - {"haylen"}
            found += [f"{name} imports {module}" for module in sorted(foreign) if installed.isdisjoint(packages.get(module, []))]
        assert found == []

    def test_no_python_file_breaks_at_import_or_runs_the_tests_of_another_file(self):
        problems = []
        for name in TrackedFiles.names("*.py"):
            tree = ast.parse((Repository.ROOT / name).read_text(encoding="utf-8"))
            modules = [node.module or "" for node in tree.body if isinstance(node, ast.ImportFrom)]
            problems += [f"{name} imports the tests of {module}, which pytest would run again" for module in modules if module.rpartition(".")[2].startswith("test_")]
            problems += ArchitectureTest.import_time_folders(name, tree)
        assert problems == []

    def test_expected_failures_are_typed_errors(self):
        # The doubles of the tests raise the failures of the system and the defects of the parts that they stand in for, so the tests stay out.
        names = [name for name in TrackedFiles.names("*.py") if not name.startswith("tools/tests/")]
        assert [problem for name in names for problem in ArchitectureTest.raised_builtins(name, (Repository.ROOT / name).read_text(encoding="utf-8"))] == []

    def test_processes_and_waits_go_through_the_process_and_the_clock(self):
        names = [name for name in TrackedFiles.names("*.py") if name.startswith(ArchitectureTest.PROCESS_FOLDERS) and name not in ArchitectureTest.PROCESS_MODULES]
        assert [problem for name in names for problem in ArchitectureTest.direct_processes(name, (Repository.ROOT / name).read_text(encoding="utf-8"))] == []
