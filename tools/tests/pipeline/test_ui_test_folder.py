import re

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.pipeline.ui_test_folder import UiTestFolder


class UiTestFolderTest:
    """Each runner takes the tests of its own folder in `ui-tests` of the app, which must hold a test in the language of the runner, or which an app may leave out, and the classes of a run whose files the folder holds."""

    def test_each_runner_takes_the_tests_of_its_own_folder(self, tmp_path):
        with pytest.raises(InvalidManifestError, match=re.escape('has no UI tests for "apple". Write them in Swift')):
            UiTestFolder.tests(tmp_path, "apple", "Swift", "*.swift")
        (tmp_path / "ui-tests" / "apple").mkdir(parents=True)
        (tmp_path / "ui-tests" / "apple" / "AppTests.swift").write_text("", encoding="utf-8")
        assert UiTestFolder.tests(tmp_path, "apple", "Swift", "*.swift") == tmp_path / "ui-tests" / "apple"
        with pytest.raises(InvalidManifestError, match=re.escape('has no UI tests for "windows". Write them in Python')):
            UiTestFolder.tests(tmp_path, "windows", "Python", "test_*.py")

    def test_a_runner_that_an_app_may_leave_out_takes_the_classes_of_a_run_whose_files_its_folder_holds(self, tmp_path):
        assert UiTestFolder.optional(tmp_path, "watchos", "*.swift") is None
        tests = tmp_path / "ui-tests" / "watchos"
        tests.mkdir(parents=True)
        (tests / "WatchMessageTests.swift").write_text("", encoding="utf-8")
        assert UiTestFolder.optional(tmp_path, "watchos", "*.swift") == tests
        assert UiTestFolder.owned(tests, ".swift", ["BackTests", "WatchMessageTests/testTheReplyComesFromLua", "WatchMessageTests"]) == (
            "WatchMessageTests/testTheReplyComesFromLua",
            "WatchMessageTests",
        )
