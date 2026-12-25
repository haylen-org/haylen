import json
from pathlib import Path

import pytest

from haylen.content.content_tool import ContentTool
from haylen.content.hlsl_bytecode import HlslBytecode
from haylen.core.host import Host
from haylen.model.app_manifest import AppManifest
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class HlslBytecodeTest:
    # What the content tool tells of the packages of the app: the stages of their HLSL, the mixes of the features of 3D among their variants and whether their graph lists those features.
    SHADERS = (
        ("content/shaders/glow.shader", 15, 1, False),
        ("content/shaders/lava.shader", 42, 7, False),
        ("content/shaders/many.shader", 300, 1, False),
        ("content/shaders/rock.shader", 604, 392, True),
        ("content/shaders/wall.shader", 604, 392, False),
        ("haylen-shaders/mesh3d.shader", 5382, 900, False),
        ("plugins/ocean-kit/content/shaders/wave.shader", 604, 392, False),
    )
    EVERY = tuple(path for path, *_ in SHADERS)

    @pytest.mark.parametrize(
        ("system", "document", "compiled", "note"),
        [
            ("windows", {"graphics3d": {"features": ["shadows"]}}, EVERY, HlslBytecode.STEP_NOTE),
            ("windows", {}, EVERY[:4], 'every feature of 3D: "content/shaders/wall", "plugins/ocean-kit/content/shaders/wave". List'),
            ("linux", {"graphics3d": {"features": ["shadows"]}}, (), "which only a build on Windows makes"),
        ],
    )
    def test_a_release_gives_its_shader_packages_the_bytecode_in_their_place_and_says_which_go_without_it(self, tmp_path, monkeypatch, system, document, compiled, note):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: system))
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: Path("haylen-shaderc")))
        package = tmp_path / "package"
        for path in HlslBytecodeTest.EVERY:
            (package / path).parent.mkdir(parents=True, exist_ok=True)
            (package / path).write_bytes(b"shader")
        survey = [{"path": path, "stages": {"hlsl5": stages, "spirv": 2 * stages}, "mixes": mixes, "listed": listed} for path, stages, mixes, listed in HlslBytecodeTest.SHADERS]
        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps(survey))

        HlslBytecode(recorded.context, ContentTool(recorded.context, Path("haylen-content"))).add(AppManifest.load(ToolingFixture(tmp_path).app(document)), package)

        commands = [command for command in recorded.commands if command[0] == "haylen-shaderc"]
        assert [command[:5] for command in commands] == [["haylen-shaderc", str(package / path), "--output", str(package / path), "--hlsl-bytecode"] for path in compiled]
        assert all("--cache" in command for command in commands)
        assert " ".join(note.split()) in " ".join(recorded.output.getvalue().split())
