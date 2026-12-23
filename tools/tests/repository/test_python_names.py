import ast
import functools
from pathlib import Path

from haylen.core.repository import Repository
from tests.support.tracked_files import TrackedFiles


class PythonNamesTest:
    """Every name that a Python file of the repository takes from a module of the repository exists there, so no script of the samples or the tools fails on a name that a change of a module removed: the names it imports, the attributes it reads of a module it imports, and the attributes it reads of a class of the repository, its own included."""

    @staticmethod
    def module(script: Path, dotted: str) -> Path | None:
        """Returns the file of a module that a Python file imports, which lies beside the file, in a folder above it or in `tools`, or nothing for a module from outside the repository."""
        relative = Path(*dotted.split(".")).with_suffix(".py")
        for folder in [*script.parents, Repository.ROOT / "tools"]:
            if not folder.is_relative_to(Repository.ROOT):
                break
            if (folder / relative).is_file():
                return folder / relative
        return None

    @staticmethod
    def names(body: list[ast.stmt]) -> dict[str, ast.stmt]:
        """Returns the names that a module or a class body defines, each with the statement that defines it."""
        found: dict[str, ast.stmt] = {}
        for node in body:
            if isinstance(node, ast.FunctionDef | ast.AsyncFunctionDef | ast.ClassDef):
                found[node.name] = node
            elif isinstance(node, ast.Assign):
                found.update({element.id: node for target in node.targets for element in ast.walk(target) if isinstance(element, ast.Name)})
            elif isinstance(node, ast.AnnAssign) and isinstance(node.target, ast.Name):
                found[node.target.id] = node
            elif isinstance(node, ast.Import | ast.ImportFrom):
                found.update({(alias.asname or alias.name).split(".")[0]: node for alias in node.names})
        return found

    @staticmethod
    @functools.cache
    def defined(source: Path) -> dict[str, ast.stmt]:
        """Returns the names that a module defines, which many files import."""
        return PythonNamesTest.names(ast.parse(source.read_text(encoding="utf-8")).body)

    @staticmethod
    def problems(name: str) -> list[str]:
        """Returns the names that a Python file takes from the repository and that do not exist there."""
        script = Repository.ROOT / name
        tree = ast.parse(script.read_text(encoding="utf-8"))
        modules: dict[str, dict[str, ast.stmt]] = {}
        classes: dict[str, dict[str, ast.stmt]] = {node.name: PythonNamesTest.names(node.body) for node in tree.body if isinstance(node, ast.ClassDef) and not node.bases}
        found = []
        for node in tree.body:
            if isinstance(node, ast.ImportFrom) and node.module and node.level == 0:
                source = PythonNamesTest.module(script, node.module)
                if source is None:
                    continue
                defined = PythonNamesTest.defined(source)
                for alias in node.names:
                    if alias.name not in defined:
                        found.append(f"{name}:{node.lineno} imports {alias.name} from {node.module}, which does not define it")
                    elif isinstance(defined[alias.name], ast.ClassDef) and not defined[alias.name].bases:
                        classes[alias.asname or alias.name] = PythonNamesTest.names(defined[alias.name].body)
            elif isinstance(node, ast.Import):
                for alias in node.names:
                    source = PythonNamesTest.module(script, alias.name)
                    if source is not None and alias.asname is None and "." not in alias.name:
                        modules[alias.name] = PythonNamesTest.defined(source)
        owners = {**modules, **classes}
        for node in ast.walk(tree):
            if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Name) and node.value.id in owners and node.attr not in owners[node.value.id]:
                found.append(f"{name}:{node.lineno} reads {node.value.id}.{node.attr}, which does not exist")
        return found

    def test_every_name_a_python_file_takes_from_the_repository_exists(self):
        names = TrackedFiles.names("*.py")
        assert names
        assert [problem for name in names for problem in PythonNamesTest.problems(name)] == []
