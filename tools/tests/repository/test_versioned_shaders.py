import io
import json
import os
import shutil
from pathlib import Path

from haylen.core.clock import Clock
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from tests.support.tracked_files import TrackedFiles


class VersionedShadersTest:
    """Every `.shader` package that the repository keeps is what the pinned compiler makes of its source and of the shader library as they are now, so a change of the library or of the pin that leaves a package behind fails here, with the package and the command that makes it again, before a device refuses the package."""

    @staticmethod
    def app_of(package: Path) -> Path:
        """The app whose `content/shaders` holds a package."""
        for folder in package.parents:
            if (folder / AppManifest.FILE).is_file() and (folder / "content" / "shaders") in package.parents:
                return folder
        raise AssertionError(f"The package `{package}` lies in no folder `content/shaders` of an app.")

    def test_every_versioned_package_is_what_the_pinned_compiler_makes_of_its_source(self, tmp_path):
        packages = [Repository.ROOT / name for name in TrackedFiles.names("*.shader")]
        assert packages != []
        terminal = Terminal(io.StringIO(), io.StringIO(), {}, tmp_path / "logs" / "test.log")
        context = ToolingContext(terminal, Process(terminal), Clock(), 1, dict(os.environ))

        stale = []
        for package in packages:
            app = VersionedShadersTest.app_of(package)
            manifest = json.loads((app / AppManifest.FILE).read_text(encoding="utf-8"))
            assert "graphics3d" not in manifest, (
                f"The app `{app.relative_to(Repository.ROOT).as_posix()}` names the features of 3D, which only the content tool reads, while this test compares the packages of apps that keep every variant."
            )

            # The compiler writes into a copy of the shaders of the app, so the packages of the repository stay as they are.
            copy = tmp_path / app.relative_to(Repository.ROOT)
            if not copy.exists():
                shutil.copytree(app / "content" / "shaders", copy / "content" / "shaders")
            source = copy / package.relative_to(app).with_suffix(".glsl")
            assert source.is_file(), f"The package `{package.relative_to(Repository.ROOT).as_posix()}` has no source beside it."
            compiled = source.with_suffix(".shader")
            compiled.unlink()
            AppShaders(context, ShaderFeatures(draws3d=True, left_out=())).compile(source, compiled, None, "")
            if compiled.read_bytes() != package.read_bytes():
                stale.append(package.relative_to(Repository.ROOT).as_posix())

        folders = sorted({VersionedShadersTest.app_of(Repository.ROOT / name).relative_to(Repository.ROOT).as_posix() for name in stale})
        assert stale == [], (
            f"The packages {stale} differ from what the pinned compiler makes of their sources. Make them again with " + ", ".join(f'"haylen app shaders {folder} --force"' for folder in folders) + "."
        )
