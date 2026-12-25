from pathlib import Path

import pytest

from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.shaders.hlsl_bytecode import HlslBytecode
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class HlslBytecodeTest:
    # The packages that always get their bytecode, a shader, a graph that lists its features and a package without its source, and those that wait for the features of the app.
    ALWAYS = ("content/shaders/glow.shader", "content/shaders/rock.shader", "plugins/ocean-kit/content/shaders/closed.shader")
    WAITING = ("content/models/ship.glb.material-0.shader", "haylen-shaders/mesh3d.shader", "plugins/ocean-kit/content/shaders/wave.shader")
    SOURCES = (("content/shaders/glow.glsl", "@program"), ("content/shaders/rock.materialgraph", '{"features": []}'), ("plugins/ocean-kit/content/shaders/wave.materialgraph", "{}"))

    @pytest.mark.parametrize(
        ("system", "document", "compiled", "note"),
        [
            ("windows", {"graphics3d": {"features": ["shadows"]}}, (*ALWAYS, *WAITING), HlslBytecode.STEP_NOTE),
            ("windows", {}, ALWAYS, 'the material graphs "content/models/ship.glb.material-0", "plugins/ocean-kit/content/shaders/wave" go without'),
            ("linux", {"graphics3d": {"features": ["shadows"]}}, (), "which only a build on Windows makes"),
        ],
    )
    def test_a_release_gives_its_shader_packages_the_bytecode_in_their_place_and_says_which_go_without_it(self, tmp_path, monkeypatch, system, document, compiled, note):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: system))
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: Path("haylen-shaderc")))
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        app = AppManifest.load(ToolingFixture(tmp_path).app(document))
        layout = PackageLayout.of_app(app, {}, platform="windows")
        package = tmp_path / "package"
        shaders = [(path, "shader") for path in (*HlslBytecodeTest.ALWAYS, *HlslBytecodeTest.WAITING)]
        for file, text in [*((package / path, text) for path, text in (*shaders, *HlslBytecodeTest.SOURCES)), (layout.prepared / HlslBytecodeTest.WAITING[0], "shader")]:
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text, encoding="utf-8")
        recorded = RecordedCommands(tmp_path)

        HlslBytecode(recorded.context).add(app, layout, package)

        assert [command[:5] for command in recorded.commands] == [["haylen-shaderc", str(package / path), "--output", str(package / path), "--hlsl-bytecode"] for path in sorted(compiled)]
        assert all("--cache" in command for command in recorded.commands)
        assert " ".join(note.split()) in " ".join(recorded.output.getvalue().split())
