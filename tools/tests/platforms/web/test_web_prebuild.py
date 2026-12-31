import dataclasses
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.model.prebuild_request import PrebuildRequest
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.native.library_build import LibraryBuild
from haylen.platforms.web.web_prebuild import WebPrebuild
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class WebPrebuildTest:
    """The engine part of a plugin for the web holds everything that it calls in both of its forms, and its side module imports only what the dynamic runtime exports, so its build takes the list of the slice of the dynamic runtime that the SDK holds next to the slice that apps link."""

    TARGET = Target(name="fake-device", system="fakeos", environment=TargetEnvironment.DEVICE, architectures={"arm64": "fake-arm64"}, toolchain="fakecc", minimum_system_version="1.0")

    def test_takes_the_exports_of_the_slice_of_the_dynamic_runtime(self, tmp_path: Path):
        fixture = ToolingFixture(tmp_path)
        static = fixture.sdk(architectures=("arm64",))
        runtime = dataclasses.replace(fixture.sdk(architectures=("arm64",), linkage="dynamic").slices[0], files={"exports": "runtime/haylen-dynamic-exports.txt"})
        manifest = dataclasses.replace(static, slices=(*static.slices, runtime))

        exports = WebPrebuild.exports(SelectedSdk(manifest, manifest.slices[0]), WebPrebuildTest.TARGET)

        assert exports == static.folder / "runtime" / "haylen-dynamic-exports.txt"

    def test_asks_to_build_the_dynamic_runtime_without_its_slice(self, tmp_path: Path):
        fixture = ToolingFixture(tmp_path)
        static = fixture.sdk(architectures=("arm64",))

        with pytest.raises(BuildError, match="haylen sdk build --target web --dynamic-runtime --config Release"):
            WebPrebuild.exports(SelectedSdk(static, static.slices[0]), WebPrebuildTest.TARGET)

    def test_both_forms_take_the_static_libraries_that_the_part_links(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        recorded = RecordedCommands(tmp_path, answer=lambda command: "haylen_plugin_maps T 0 0\n")
        output = tmp_path / "out"
        output.mkdir()
        archive, codec = output / "libhaylen-plugin-maps.a", output / "libmaps-codec.a"
        for library in (archive, codec):
            library.write_bytes(b"!<arch>\n")
        monkeypatch.setattr(LibraryBuild, "build", staticmethod(lambda *arguments, **options: output))
        request = PrebuildRequest(id="maps", entries=("haylen_plugin_maps",), plugin=tmp_path, source=tmp_path, target="web", architectures=(), folder=tmp_path / "work", output=tmp_path / "binaries")
        prebuild = WebPrebuild(recorded.context)

        prebuild.build_static_library(request, request.folder, [], request.output)
        prebuild.build_side_module(request, request.folder, [])

        joined, _, _, module = recorded.commands
        assert joined[1:5] == ["-r", "--whole-archive", str(archive), "--no-whole-archive"]
        assert joined[5] == str(codec)
        place = module.index("-Wl,--whole-archive")
        assert module[place : place + 4] == ["-Wl,--whole-archive", str(archive), "-Wl,--no-whole-archive", str(codec)]
