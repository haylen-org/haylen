from pathlib import Path

import pytest

from haylen.core.host import Host
from haylen.model.app_manifest import AppManifest
from haylen.shaders.hlsl_bytecode import HlslBytecode
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands
from tests.support.tooling_fixture import ToolingFixture


class HlslBytecodeTest:
    PACKAGES = ("content/shaders/glow.shader", "haylen-shaders/mesh3d.shader", "plugins/ocean-kit/content/shaders/wave.shader")

    @staticmethod
    def add(tmp_path: Path, monkeypatch: pytest.MonkeyPatch, system: str, document: dict) -> tuple[RecordedCommands, Path]:
        monkeypatch.setattr(Host, "system", staticmethod(lambda: system))
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: Path("haylen-shaderc")))
        package = tmp_path / "package"
        for name in (*HlslBytecodeTest.PACKAGES, "content/shaders/glow.glsl"):
            (package / name).parent.mkdir(parents=True, exist_ok=True)
            (package / name).write_bytes(b"shader")
        recorded = RecordedCommands(tmp_path)
        HlslBytecode(recorded.context).add(AppManifest.load(ToolingFixture(tmp_path).app(document)), package)
        return recorded, package

    def test_every_shader_package_of_the_release_gets_its_bytecode_in_its_place(self, tmp_path, monkeypatch):
        recorded, package = HlslBytecodeTest.add(tmp_path, monkeypatch, "windows", {"graphics3d": {"features": ["shadows"]}})

        expected = [["haylen-shaderc", str(package / name), "--output", str(package / name), "--hlsl-bytecode"] for name in HlslBytecodeTest.PACKAGES]
        assert [command[:5] for command in recorded.commands] == expected
        assert all("--cache" in command for command in recorded.commands)

    @pytest.mark.parametrize(
        ("system", "document", "reason"),
        [
            ("linux", {"graphics3d": {"features": []}}, "which only a build on Windows makes"),
            ("windows", {}, 'List the features of 3D it draws with in "graphics3d.features"'),
        ],
    )
    def test_a_release_without_the_bytecode_says_why(self, tmp_path, monkeypatch, system, document, reason):
        recorded, _ = HlslBytecodeTest.add(tmp_path, monkeypatch, system, document)

        assert recorded.commands == []
        assert reason in " ".join(recorded.output.getvalue().split())
