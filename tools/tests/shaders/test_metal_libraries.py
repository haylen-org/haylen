import dataclasses
import json
import sys
from pathlib import Path

import pytest

from haylen.core.repository import Repository
from haylen.model.package_layout import PackageLayout
from haylen.model.product_folders import ProductFolders
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from haylen.shaders.metal_libraries import MetalLibraries
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
class MetalLibrariesTest:
    TV = "msl-ios=appletvos,air64-apple-tvos16.3"
    SIMULATOR = "msl-ios-simulator=appletvsimulator,air64-apple-tvos16.3-simulator"
    GLOW = "content/shaders/glow.shader"
    WAVE = "plugins/ocean-kit/content/shaders/wave.shader"
    CLOSED = "plugins/ocean-kit/content/shaders/closed.shader"
    FEATURES = ShaderFeatures(draws3d=True, left_out=("stereo",))
    # A compiler of the test that writes the text of the source and the arguments it took as its package.
    COMPILER = (
        "import json, sys\noutput = sys.argv[sys.argv.index('--output') + 1]\nopen(output, 'w', encoding='utf-8').write(json.dumps([open(sys.argv[1], encoding='utf-8').read(), *sys.argv[2:]]))\n"
    )

    @pytest.fixture
    def fixture(self, tmp_path, monkeypatch) -> ToolingFixture:
        compiler = tmp_path / "haylen-shaderc"
        compiler.write_text(f"#!{sys.executable}\n{MetalLibrariesTest.COMPILER}", encoding="utf-8")
        compiler.chmod(0o755)
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: compiler))
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        return ToolingFixture(tmp_path)

    @staticmethod
    def layout(fixture: ToolingFixture, product: str) -> PackageLayout:
        """The package of an app with a surface shader, and of a plugin with a shader and a package without its source, for a product."""
        app = fixture.app({"plugins": {"ocean-kit": {}}})
        plugin = fixture.folder / "ocean-kit"
        files = {
            app / "content/shaders/glow.glsl": "@include haylen/3d/surface3d.glsl\n",
            plugin / "content/shaders/wave.glsl": "@program wave haylen_vs wave_fs\n",
            plugin / "content/shaders/closed.shader": "closed",
        }
        for path, text in files.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        layout = PackageLayout.of(app, {"ocean-kit": plugin}, True)
        return dataclasses.replace(layout, device_shaders=ProductFolders.of(app, product).device_shaders)

    @staticmethod
    def update(context: RecordedCommands | ToolingFixture, layout: PackageLayout, library: str) -> list[str]:
        """Brings the packages up to date as a build does and returns the package paths of the shaders whose libraries compiled."""
        AppShaders(context.context, MetalLibrariesTest.FEATURES).update(layout)
        return [str(layout.to_package(source)) for source in MetalLibraries(context.context, MetalLibrariesTest.FEATURES).update(layout, library)]

    @staticmethod
    def library(package: Path) -> str | None:
        """The kind of device whose libraries a package asked the compiler for."""
        arguments = json.loads(package.read_text(encoding="utf-8"))
        return arguments[arguments.index("--metal-library") + 1] if "--metal-library" in arguments else None

    def test_each_product_carries_the_libraries_of_its_own_kind_of_device_and_the_import_cache_none(self, fixture):
        tv, simulator = MetalLibrariesTest.layout(fixture, "tvos-release"), MetalLibrariesTest.layout(fixture, "tvos-simulator-debug")
        for layout, library in ((tv, MetalLibrariesTest.TV), (simulator, MetalLibrariesTest.SIMULATOR)):
            assert MetalLibrariesTest.update(fixture, layout, library) == ["content/shaders/glow.glsl", "plugins/ocean-kit/content/shaders/wave.glsl"]

        for layout, library in ((tv, MetalLibrariesTest.TV), (simulator, MetalLibrariesTest.SIMULATOR)):
            files = layout.files()
            assert [MetalLibrariesTest.library(files[path]) for path in (MetalLibrariesTest.GLOW, MetalLibrariesTest.WAVE)] == [library, library]
            assert files[MetalLibrariesTest.CLOSED].read_text(encoding="utf-8") == "closed"
        assert MetalLibrariesTest.library(tv.imported / MetalLibrariesTest.GLOW) is None

        # The libraries hold the variants that the package of the app holds.
        assert [("--without" in json.loads(tv.files()[path].read_text(encoding="utf-8"))) for path in (MetalLibrariesTest.GLOW, MetalLibrariesTest.WAVE)] == [True, False]

    def test_only_the_libraries_of_a_shader_that_changed_compile_again_and_those_of_one_that_went_away_leave(self, fixture):
        layout = MetalLibrariesTest.layout(fixture, "tvos-release")
        MetalLibrariesTest.update(fixture, layout, MetalLibrariesTest.TV)
        assert MetalLibrariesTest.update(fixture, layout, MetalLibrariesTest.TV) == []

        glow = layout.folder / "content/shaders/glow.glsl"
        layout.files()[MetalLibrariesTest.WAVE].write_text("A package that a person replaced.", encoding="utf-8")
        assert MetalLibrariesTest.update(fixture, layout, MetalLibrariesTest.TV) == ["plugins/ocean-kit/content/shaders/wave.glsl"]
        glow.write_text("@include haylen/3d/surface3d.glsl\n// Another surface.\n", encoding="utf-8")
        assert "content/shaders/glow.glsl" in MetalLibrariesTest.update(fixture, layout, MetalLibrariesTest.TV)
        assert "Another surface" in layout.files()[MetalLibrariesTest.GLOW].read_text(encoding="utf-8")

        glow.unlink()
        MetalLibrariesTest.update(fixture, layout, MetalLibrariesTest.TV)
        assert MetalLibrariesTest.GLOW not in layout.files()

    def test_the_shader_that_the_tooling_made_from_the_material_of_a_model_carries_its_libraries_too(self, fixture):
        layout = MetalLibrariesTest.layout(fixture, "tvos-release")
        rock = "content/models/rock.glb.material-0"
        graph = layout.prepared / f"{rock}.materialgraph"
        graph.parent.mkdir(parents=True)
        graph.write_text("{}", encoding="utf-8")
        AppShaders(fixture.context, MetalLibrariesTest.FEATURES).compile_graph(graph, "", rock)

        assert f"{rock}.materialgraph" in MetalLibrariesTest.update(fixture, layout, MetalLibrariesTest.TV)

        files = layout.files()
        assert MetalLibrariesTest.library(files[f"{rock}.shader"]) == MetalLibrariesTest.TV
        assert f"{rock}.materialgraph" not in files

    def test_the_build_names_the_packages_whose_source_the_app_does_not_hold(self, fixture, tmp_path):
        layout = MetalLibrariesTest.layout(fixture, "tvos-release")
        AppShaders(fixture.context, MetalLibrariesTest.FEATURES).update(layout)
        recorded = RecordedCommands(tmp_path)

        MetalLibraries(recorded.context, MetalLibrariesTest.FEATURES).note_missing(layout, {MetalLibrariesTest.GLOW: {}, MetalLibrariesTest.WAVE: {}})

        note = " ".join(recorded.output.getvalue().split())
        assert MetalLibrariesTest.CLOSED in note
        assert MetalLibrariesTest.GLOW not in note
