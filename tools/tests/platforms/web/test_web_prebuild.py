import dataclasses
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.model.selected_sdk import SelectedSdk
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.platforms.web.web_prebuild import WebPrebuild
from tests.support.tooling_fixture import ToolingFixture


class WebPrebuildTest:
    """The side module of a plugin imports only what the dynamic runtime exports, so its build takes the list of the slice of the dynamic runtime that the SDK holds next to the slice that apps link."""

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
