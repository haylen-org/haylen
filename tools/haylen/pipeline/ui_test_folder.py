from collections.abc import Sequence
from pathlib import Path

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.model.product_folders import ProductFolders


class UiTestFolder:
    """The folder `ui-tests` of an app, which holds the tests of each runner in a folder of its own, such as the Swift tests of `ui-tests/apple`, and the folder of each run in the build folder of the app, where the run keeps the screenshots of the tests."""

    FOLDER = "ui-tests"

    @staticmethod
    def tests(app_folder: Path, runner: str, language: str, pattern: str) -> Path:
        """The folder of the tests of a runner in an app, which must hold at least one file of the pattern, a test in the language of the runner."""
        tests = app_folder / UiTestFolder.FOLDER / runner
        if not any(tests.glob(pattern)):
            raise InvalidManifestError(
                f'The app `{Repository.shown(app_folder)}` has no UI tests for "{runner}". Write them in {language} in `{Repository.shown(tests)}`, as the guide of testing describes for "haylen app test".'
            )
        return tests

    @staticmethod
    def optional(app_folder: Path, runner: str, pattern: str) -> Path | None:
        """The folder of the tests of a runner that an app may leave out, such as the tests of the watch app of a companion, or None when it holds no test."""
        tests = app_folder / UiTestFolder.FOLDER / runner
        return tests if any(tests.glob(pattern)) else None

    @staticmethod
    def owned(tests: Path, suffix: str, classes: Sequence[str]) -> tuple[str, ...]:
        """The classes of a run that a folder of tests holds, by the file named after each class, where the part of a name before a slash is the class of one test."""
        return tuple(name for name in classes if (tests / f"{name.split('/')[0]}{suffix}").is_file())

    @staticmethod
    def output(app_folder: Path, name: str) -> Path:
        """The empty folder of a run in the build folder of the app, which a run of the same name before it left."""
        output = ProductFolders.app_folder(app_folder) / UiTestFolder.FOLDER / name
        Folders.remove(output)
        output.mkdir(parents=True)
        return output

    @staticmethod
    def farm_output(app_folder: Path, name: str) -> Path:
        """The folder of the results of a run on Device Farm in the build folder of the app."""
        return ProductFolders.app_folder(app_folder) / UiTestFolder.FOLDER / name
