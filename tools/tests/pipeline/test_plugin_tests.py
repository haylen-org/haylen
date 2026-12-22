import json
import re
from pathlib import Path

import pytest

from haylen.core.clock import Clock
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.sdk_manifest import SdkManifest
from haylen.native.library_build import LibraryBuild
from haylen.pipeline.plugin_tests import PluginTests
from haylen.sdk.sdk_catalog import SdkCatalog
from tests.support.fake_backend import FakeBackend
from tests.support.tooling_fixture import ToolingFixture


class PluginTestsTest:
    """The command `haylen plugin test` builds the CMake project of the folder `tests` of a plugin against the desktop SDK of this machine and runs its program, whose exit status decides."""

    class Recorder:
        """A build that writes the program of the tests and a run that answers `status`, which record what they receive."""

        def __init__(self, status: int) -> None:
            self.status = status
            self.calls: list[dict[str, object]] = []

        def build(self, context, source, target, title, folder, options, *, static, web=False, compilers=None) -> Path:
            output = folder / "out"
            output.mkdir(parents=True, exist_ok=True)
            (output / Host.executable(target)).write_text("", encoding="utf-8")
            self.calls.append({"source": source, "target": target, "static": static, "options": options})
            return output

        def stream(self, command, **options) -> int:
            self.calls.append({"command": [str(part) for part in command], **options})
            return self.status

    @staticmethod
    def runner(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch, status: int) -> tuple[PluginTests, PluginTestsTest.Recorder]:
        """The tests of the plugins of the fixture on its fake target, with the build and the run of a recorder."""
        monkeypatch.setattr(Repository, "engine_revision", staticmethod(lambda: ToolingFixture.REVISION))
        monkeypatch.setattr(PluginTests, "TARGET", "fake")
        monkeypatch.setattr(Host, "architecture", staticmethod(lambda: "arm64"))
        sdk = fixture.sdk()
        document = json.loads((sdk.folder / SdkManifest.FILE).read_text(encoding="utf-8"))
        for entry in document["slices"]:
            entry["files"]["cmake"] = "lib/cmake/haylen"
        (sdk.folder / SdkManifest.FILE).write_text(json.dumps(document), encoding="utf-8")
        recorder = PluginTestsTest.Recorder(status)
        monkeypatch.setattr(LibraryBuild, "build", staticmethod(recorder.build))
        environment = {SdkCatalog.VARIABLE: str(sdk.folder)}
        context = ToolingContext(fixture.context.terminal, fixture.context.process, Clock(), 1, environment)
        context.process.stream = recorder.stream
        return PluginTests(context, fixture.registry([FakeBackend])), recorder

    @staticmethod
    def plugin(fixture: ToolingFixture, tests: bool) -> Path:
        folder = fixture.plugin(fixture.folder / "work", "maps", {"parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_maps"}}})
        if tests:
            (folder / "tests").mkdir()
            (folder / "tests" / "CMakeLists.txt").write_text("project(maps-tests)\n", encoding="utf-8")
        return folder

    def test_builds_the_tests_of_the_plugin_against_the_sdk_and_runs_their_program(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        tests, recorder = PluginTestsTest.runner(fixture, monkeypatch, 0)
        plugin = PluginTestsTest.plugin(fixture, tests=True)

        result = tests.run(plugin)

        build, run = recorder.calls
        assert (build["source"], build["target"], build["static"]) == (plugin.resolve() / "tests", "haylen-plugin-maps-tests", True)
        assert any(str(option).startswith("-Dhaylen_DIR=") for option in build["options"])
        assert run["command"] == [str(result.program)]
        assert (run["cwd"], run["seconds"]) == (plugin.resolve() / "tests", PluginTests.RUN_SECONDS)
        assert result.id == "maps"

    def test_fails_without_tests_and_with_a_test_that_fails(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        tests, _ = PluginTestsTest.runner(fixture, monkeypatch, 1)

        with pytest.raises(InvalidManifestError, match=re.escape('The plugin "maps" has no tests, since its folder `tests` holds no "CMakeLists.txt".')):
            tests.run(PluginTestsTest.plugin(fixture, tests=False))
        plugin = fixture.folder / "work" / "plugins" / "maps"
        (plugin / "tests").mkdir()
        (plugin / "tests" / "CMakeLists.txt").write_text("project(maps-tests)\n", encoding="utf-8")
        with pytest.raises(BuildError, match=re.escape('The tests of the plugin "maps" failed with exit code 1, and their output above shows which.')):
            tests.run(plugin)
