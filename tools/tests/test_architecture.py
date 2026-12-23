import ast
import builtins
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class ArchitectureTest:
    """The rules of the code of the tooling that its design depends on: the imports form no cycle, every Python file of the repository follows the code rules, and the tooling starts its processes and waits only through `Process`, `Child` and `Clock`."""

    PACKAGE = Repository.ROOT / "tools" / "haylen"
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

    @staticmethod
    def modules(root: Path) -> dict[str, Path]:
        modules = {}
        for path in sorted(root.rglob("*.py")):
            relative = path.relative_to(root.parent).with_suffix("")
            modules[".".join(relative.parts)] = path
        return modules

    @staticmethod
    def imports(path: Path) -> set[str]:
        found = set()
        for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
            if isinstance(node, ast.ImportFrom) and node.module:
                found.add(node.module)
            elif isinstance(node, ast.Import):
                found.update(alias.name for alias in node.names)
        return {name for name in found if name.startswith("haylen")}

    @staticmethod
    def nested_functions(tree: ast.Module) -> list[str]:
        """The functions that a function of a module defines inside itself, where a method of its class belongs."""
        nested = []
        for node in ast.walk(tree):
            if not isinstance(node, ast.FunctionDef | ast.AsyncFunctionDef):
                continue
            nested += [inner.name for inner in ast.walk(node) if inner is not node and isinstance(inner, ast.FunctionDef | ast.AsyncFunctionDef)]
        return nested

    def test_the_imports_form_no_cycle(self):
        modules = ArchitectureTest.modules(ArchitectureTest.PACKAGE)
        graph = {module: {name for name in ArchitectureTest.imports(path) if name in modules} for module, path in modules.items()}
        state: dict[str, str] = {}
        cycles: list[str] = []
        for module in graph:
            if module not in state:
                ArchitectureTest.visit(module, [module], graph, state, cycles)
        assert cycles == []

    @staticmethod
    def visit(module: str, trail: list[str], graph: dict[str, set[str]], state: dict[str, str], cycles: list[str]) -> None:
        """Walks the imports of a module depth first and records each cycle that leads back to a module of the trail."""
        state[module] = "visiting"
        for name in sorted(graph[module]):
            if state.get(name) == "visiting":
                cycles.append(" -> ".join([*trail[trail.index(name) :], name]))
            elif name not in state:
                ArchitectureTest.visit(name, [*trail, name], graph, state, cycles)
        state[module] = "done"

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
    def rule_problems(name: str, text: str) -> list[str]:
        """Returns how a Python file breaks the code rules: an `__init__.py` holds nothing, and any other file holds its docstring, its imports, one class and the `__main__` guard that calls the static `main` of that class, with no `from __future__`, no `TYPE_CHECKING`, no import of a file of tests and no function inside a function."""
        if name.endswith("__init__.py"):
            return [f"{name} is not empty"] if text else []
        tree = ast.parse(text)
        problems = []
        if any(isinstance(node, ast.Name | ast.alias) and getattr(node, "id", getattr(node, "name", "")) == "TYPE_CHECKING" for node in ast.walk(tree)):
            problems.append(f"{name} uses TYPE_CHECKING")
        if any(isinstance(node, ast.ImportFrom) and node.module == "__future__" for node in tree.body):
            problems.append(f"{name} imports from __future__")
        modules = [node.module or "" for node in tree.body if isinstance(node, ast.ImportFrom)]
        problems += [f"{name} imports the tests of {module}, which pytest would run again" for module in modules if module.rpartition(".")[2].startswith("test_")]
        problems += [f"{name} nests the function {function}" for function in ArchitectureTest.nested_functions(tree)]
        problems += ArchitectureTest.import_time_folders(name, tree)
        classes = [node.name for node in tree.body if isinstance(node, ast.ClassDef)]
        if len(classes) != 1:
            problems.append(f"{name} holds the classes {classes} instead of one")
        for index, node in enumerate(tree.body):
            docstring = index == 0 and isinstance(node, ast.Expr) and isinstance(node.value, ast.Constant) and isinstance(node.value.value, str)
            if docstring or isinstance(node, ast.Import | ast.ImportFrom | ast.ClassDef):
                continue
            guard = isinstance(node, ast.If) and ast.unparse(node.test) == "__name__ == '__main__'" and not node.orelse
            if guard and len(classes) == 1 and len(node.body) == 1 and ast.unparse(node.body[0]) == f"{classes[0]}.main()":
                continue
            problems.append(f"{name}:{node.lineno} runs {ast.unparse(node).splitlines()[0]!r} outside its class")
        return problems

    def test_every_python_file_follows_the_code_rules(self):
        problems = []
        for name in TrackedFiles.names("*.py"):
            problems += ArchitectureTest.rule_problems(name, (Repository.ROOT / name).read_text(encoding="utf-8"))
        assert problems == []

    def test_expected_failures_are_typed_errors(self):
        # The doubles of the tests raise the failures of the system and the defects of the parts that they stand in for, so the tests stay out.
        names = [name for name in TrackedFiles.names("*.py") if not name.startswith("tools/tests/")]
        assert [problem for name in names for problem in ArchitectureTest.raised_builtins(name, (Repository.ROOT / name).read_text(encoding="utf-8"))] == []

    def test_processes_and_waits_go_through_the_process_and_the_clock(self):
        names = [name for name in TrackedFiles.names("*.py") if name.startswith(ArchitectureTest.PROCESS_FOLDERS) and name not in ArchitectureTest.PROCESS_MODULES]
        assert [problem for name in names for problem in ArchitectureTest.direct_processes(name, (Repository.ROOT / name).read_text(encoding="utf-8"))] == []

    def test_a_process_or_a_wait_outside_the_process_and_the_clock_is_found(self):
        source = "import subprocess\nimport time\nfrom time import sleep\n\nsubprocess.run([])\ntime.sleep(1)\ncommand = subprocess.list2cmdline([])\n"
        assert ArchitectureTest.direct_processes("tools/haylen/tool.py", source) == [
            "tools/haylen/tool.py:3 imports time.sleep",
            "tools/haylen/tool.py:5 uses subprocess.run",
            "tools/haylen/tool.py:6 uses time.sleep",
        ]

    def test_a_raise_of_a_built_in_exception_is_found(self):
        source = 'import argparse\n\nraise ValueError("A value.")\nraise argparse.ArgumentTypeError("A type.")\nraise SystemExit(1)\n'
        assert ArchitectureTest.raised_builtins("tools/script.py", source) == ["tools/script.py:3 raises ValueError", "tools/script.py:5 raises SystemExit"]
        assert ArchitectureTest.raised_builtins(ArchitectureTest.COMMAND_LINE, "raise SystemExit(1)\n") == []

    def test_a_class_constant_that_looks_up_the_home_folder_breaks_the_rules(self):
        source = 'from pathlib import Path\n\n\nclass Logs:\n    """Logs."""\n\n    FOLDER = Path.home() / "Library"\n    RELATIVE = Path("Library")\n'
        assert ArchitectureTest.rule_problems("tools/logs.py", source) == ["tools/logs.py:7 looks up a folder when the module is imported"]

    def test_a_script_that_runs_code_outside_its_class_breaks_the_rules(self):
        script = 'import sys\n\nsys.dont_write_bytecode = True\n\n\ndef main() -> None:\n    pass\n\n\nif __name__ == "__main__":\n    main()\n'
        problems = ArchitectureTest.rule_problems("samples/tool.py", script)
        assert problems == [
            "samples/tool.py holds the classes [] instead of one",
            "samples/tool.py:3 runs 'sys.dont_write_bytecode = True' outside its class",
            "samples/tool.py:6 runs 'def main() -> None:' outside its class",
            "samples/tool.py:10 runs \"if __name__ == '__main__':\" outside its class",
        ]
