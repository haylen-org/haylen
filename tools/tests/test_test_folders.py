from pathlib import Path

from haylen.core.repository import Repository


class TestFoldersTest:
    """The folders of the tests of the tooling mirror its package: the tests of `tools/haylen/<package>/` live in `tools/tests/<package>/`, and a test file named after a module sits in the folder of that module. The top folder holds the rules of the code of the whole package, `repository/` the rules of the repository, and `support/` and `data/` the doubles and the files of the tests."""

    PACKAGE = Repository.ROOT / "tools" / "haylen"
    TESTS = Repository.ROOT / "tools" / "tests"
    # The folders of the tests that mirror no folder of the package.
    OWN = ("repository", "support", "data")

    @staticmethod
    def modules(package: Path) -> dict[str, set[str]]:
        """The folders of the package that hold a module of each name."""
        found: dict[str, set[str]] = {}
        for path in package.rglob("*.py"):
            if path.name != "__init__.py" and "__pycache__" not in path.parts:
                found.setdefault(path.stem, set()).add(path.parent.relative_to(package).as_posix())
        return found

    @staticmethod
    def problems(package: Path, tests: Path) -> list[str]:
        """Returns the test files that lie in a folder that mirrors no folder of the package, or outside the folder of the module they are named after."""
        modules = TestFoldersTest.modules(package)
        found = []
        for path in sorted(tests.rglob("test_*.py")):
            folder = path.parent.relative_to(tests)
            if folder.parts and folder.parts[0] in TestFoldersTest.OWN:
                continue
            shown = path.relative_to(tests).as_posix()
            owners = modules.get(path.stem.removeprefix("test_"), set())
            if owners and folder.as_posix() not in owners:
                places = ", ".join(f'"{owner}"' for owner in sorted(owners))
                found.append(f'The test "{shown}" is named after a module of {places} and lies outside its folder.')
            elif folder.parts and not (package / folder).is_dir():
                found.append(f'The test "{shown}" lies in a folder that mirrors no folder of the package.')
        return found

    def test_the_tests_mirror_the_package(self):
        assert TestFoldersTest.problems(TestFoldersTest.PACKAGE, TestFoldersTest.TESTS) == []

    def test_a_test_out_of_its_folder_is_found(self, tmp_path: Path):
        package = tmp_path / "haylen"
        tests = tmp_path / "tests"
        for folder in (package / "core", package / "model", tests / "core", tests / "plugins", tests / "support"):
            folder.mkdir(parents=True)
        (package / "core" / "process.py").write_text("", encoding="utf-8")
        (package / "model" / "app_manifest.py").write_text("", encoding="utf-8")
        for test in ("test_process.py", "test_app_manifest.py", "core/test_process.py", "core/test_app_manifest.py", "plugins/test_sources.py", "support/test_process.py"):
            (tests / test).write_text("", encoding="utf-8")

        assert TestFoldersTest.problems(package, tests) == [
            'The test "core/test_app_manifest.py" is named after a module of "model" and lies outside its folder.',
            'The test "plugins/test_sources.py" lies in a folder that mirrors no folder of the package.',
            'The test "test_app_manifest.py" is named after a module of "model" and lies outside its folder.',
            'The test "test_process.py" is named after a module of "core" and lies outside its folder.',
        ]
