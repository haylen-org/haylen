import dataclasses
import sys
from pathlib import Path

import pytest

from haylen.cmake.cmake_tree import CMakeTree
from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.engine.android_library_tests import AndroidLibraryTests
from haylen.engine.android_test_device import AndroidTestDevice
from haylen.toolchains.gradle import Gradle
from tests.support.tooling_fixture import ToolingFixture


class AndroidLibraryTestsTest:
    """The run of the tests of the Android libraries fails when Gradle ends with an error, as it does when one of them failed, so a red test never passes as green."""

    def test_a_gradle_that_ends_with_an_error_fails_the_run(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        sdk = tmp_path / "sdk"
        (sdk / "ndk" / "30.0.16248370").mkdir(parents=True)
        (sdk / "platform-tools").mkdir()
        monkeypatch.setattr(AndroidTestDevice, "abi", lambda device: "x86_64")
        monkeypatch.setattr(AndroidTestDevice, "__enter__", lambda device: "emulator-5554")
        monkeypatch.setattr(AndroidTestDevice, "__exit__", lambda device, *_: None)
        monkeypatch.setattr(EngineTree, "command", lambda tree, configuration, *options: ["cmake"])
        monkeypatch.setattr(EngineTree, "ensure", lambda tree, command, env=None: None)
        monkeypatch.setattr(EngineTree, "build", lambda tree, targets, configuration, *arguments: None)
        monkeypatch.setattr(CMakeTree, "cache_value", lambda tree, name: "/sources/varn")
        # Python knows no option "-p", with which the command of Gradle starts, so it ends with an error at once on every system.
        monkeypatch.setattr(Gradle, "path", lambda context: Path(sys.executable))
        fixture = ToolingFixture(tmp_path)
        context = dataclasses.replace(fixture.context, environment={"ANDROID_HOME": str(sdk)})

        with pytest.raises(BuildError, match="failed with exit code"):
            AndroidLibraryTests(context).run("Debug", None)
        assert "passed" not in fixture.output.getvalue()
