import json
import re
from pathlib import Path
from types import MappingProxyType

import pytest

from haylen.contract.contract_description import ContractDescription
from haylen.core.clock import Clock
from haylen.core.engine_revision import EngineRevision
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.missing_operation_error import MissingOperationError
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.operation import Operation
from haylen.model.platform_description import PlatformDescription
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.prebuilt_library import PrebuiltLibrary
from haylen.pipeline.plugin_packaging import PluginPackaging
from haylen.sdk.sdk_catalog import SdkCatalog
from tests.support.fake_backend import FakeBackend
from tests.support.tooling_fixture import ToolingFixture


class PluginPackagingTest:
    """The command `haylen plugin package` writes a copy of a plugin whose engine part names the binaries that the backend of each target builds instead of the source of the part, and an app takes that copy like any plugin."""

    class PrebuildBackend(FakeBackend):
        """The fake backend with a `prebuild` that writes the architecture of each binary as its bytes."""

        def describe(self) -> PlatformDescription:
            described = super().describe()
            return PlatformDescription(
                name=described.name,
                contract=described.contract,
                version=described.version,
                targets=described.targets,
                operations=described.operations | {Operation.PREBUILD},
                tools=described.tools,
                contribution_types=described.contribution_types,
                plugin_parts=MappingProxyType(dict(described.plugin_parts)),
                override_sections=described.override_sections,
            )

        def prebuild(self, request: PrebuildRequest) -> tuple[PrebuiltLibrary, ...]:
            built = []
            for target, _ in request.architectures:
                library = request.output / f"fake-{target.architecture}" / f"libhaylen-plugin-{request.id}.a"
                library.parent.mkdir(parents=True, exist_ok=True)
                library.write_bytes(target.architecture.encode())
                built.append(PrebuiltLibrary(PrebuiltEnginePart.Kind.STATIC, target, library))
            return tuple(built)

    @staticmethod
    def packaging(fixture: ToolingFixture, backend: type, monkeypatch: pytest.MonkeyPatch) -> PluginPackaging:
        monkeypatch.setattr(EngineRevision, "read", lambda revision: ToolingFixture.REVISION)
        fixture.sdk()
        environment = {SdkCatalog.VARIABLE: str(fixture.sdks[0].folder)}
        context = ToolingContext(fixture.context.terminal, fixture.context.process, Clock(), 1, environment)
        return PluginPackaging(context, fixture.registry([backend]))

    @staticmethod
    def plugin(fixture: ToolingFixture) -> Path:
        folder = fixture.plugin(fixture.folder / "work", "maps", {"parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_maps"}}})
        (folder / "engine").mkdir()
        (folder / "engine" / "CMakeLists.txt").write_text("project(maps)\n", encoding="utf-8")
        (folder / "README.md").write_text("# Maps\n", encoding="utf-8")
        return folder

    def test_writes_the_plugin_with_the_binaries_in_place_of_the_source_and_adds_the_slices_of_later_runs(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        packaging = PluginPackagingTest.packaging(fixture, PluginPackagingTest.PrebuildBackend, monkeypatch)
        plugin = PluginPackagingTest.plugin(fixture)
        output = tmp_path / "maps-prebuilt"

        packaging.package(plugin, ("fake",), None, output)
        binaries = packaging.package(plugin, ("fake",), ("x86_64",), output)

        assert sorted(path.name for path in output.iterdir()) == ["README.md", "engine", "plugin.json", "source"]
        assert not (output / "engine" / "CMakeLists.txt").exists()
        assert json.loads((output / "plugin.json").read_text(encoding="utf-8"))["parts"]["engine"] == {"prebuilt": "engine", "entry": "haylen_plugin_maps"}
        assert binaries.contract == ContractDescription.recorded_version(Repository.ENGINE / "contract")
        assert [slice.text for slice in PrebuiltEnginePart.load(output / "engine").slices] == ["fakeos-arm64-device static", "fakeos-x86_64-device static"]

        app = fixture.app({"plugins": {"maps": {"path": str(output)}}})
        both = fixture.resolve(app, architectures=("arm64", "x86_64"))
        files = [part.path(library.file).read_bytes() for project in both.projects for part in project.engine_parts for library in part.slices]
        assert files == [b"arm64", b"x86_64"]

    def test_an_entry_that_the_plugin_gains_replaces_the_binaries_that_lack_it(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        packaging = PluginPackagingTest.packaging(fixture, PluginPackagingTest.PrebuildBackend, monkeypatch)
        plugin = PluginPackagingTest.plugin(fixture)
        output = tmp_path / "maps-prebuilt"
        packaging.package(plugin, ("fake",), None, output)

        document = json.loads((plugin / "plugin.json").read_text(encoding="utf-8"))
        document["parts"]["engine"]["processEntry"] = "haylen_plugin_maps_process"
        (plugin / "plugin.json").write_text(json.dumps(document), encoding="utf-8")
        packaging.package(plugin, ("fake",), None, output)

        (part,) = fixture.resolve(fixture.app({"plugins": {"maps": {"path": str(output)}}})).primary.engine_parts
        assert part.process_entry == "haylen_plugin_maps_process"

    def test_refuses_an_output_inside_the_plugin_and_a_backend_that_builds_no_binaries(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        plugin = PluginPackagingTest.plugin(fixture)

        with pytest.raises(InvalidOptionError, match="lies in the plugin"):
            PluginPackagingTest.packaging(fixture, PluginPackagingTest.PrebuildBackend, monkeypatch).package(plugin, ("fake",), None, plugin / "out")
        with pytest.raises(MissingOperationError, match=re.escape('The target "fake" does not build prebuilt engine parts.')):
            PluginPackagingTest.packaging(fixture, FakeBackend, monkeypatch).package(plugin, ("fake",), None, tmp_path / "out")

    def test_refuses_a_plugin_written_for_a_newer_contract_and_names_both_versions(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = ToolingFixture(tmp_path)
        engine = ContractDescription.recorded_version(Repository.ENGINE / "contract")
        plugin = PluginPackagingTest.plugin(fixture)
        document = json.loads((plugin / "plugin.json").read_text(encoding="utf-8"))
        document["contract"] = engine + 1
        (plugin / "plugin.json").write_text(json.dumps(document), encoding="utf-8")

        expected = f'The plugin "maps" was written for version {engine + 1} of the plugin contract, and this Haylen has version {engine}.'
        with pytest.raises(InvalidManifestError, match=re.escape(expected)):
            PluginPackagingTest.packaging(fixture, PluginPackagingTest.PrebuildBackend, monkeypatch).package(plugin, ("fake",), None, tmp_path / "out")
        assert not (tmp_path / "out").exists()
