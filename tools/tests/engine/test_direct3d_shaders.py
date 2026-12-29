import functools
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.engine.direct3d_shaders import Direct3DShaders
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands


class Direct3DShadersTest:
    @staticmethod
    def refuse(names: tuple[str, ...], command: list[object], **options: object) -> None:
        """The compiler of Direct3D of the tests, which refuses the packages of some shaders."""
        if "--hlsl-bytecode" in command and Path(command[1]).stem in names:
            raise BuildError("The loop never ends.")

    @pytest.fixture
    def engine(self, tmp_path, monkeypatch) -> Path:
        shaders = tmp_path / "shaders"
        for name in ("2d/glow.glsl", "3d/post/lens3d.glsl", "include/haylen/noise.glsl"):
            source = shaders / name
            source.parent.mkdir(parents=True, exist_ok=True)
            source.write_text("@program glow glow_vs glow_fs\n", encoding="utf-8")
        monkeypatch.setattr(Direct3DShaders, "SHADERS", shaders)
        monkeypatch.setattr(Direct3DShaders, "LIBRARY", shaders / "include")
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: Path("haylen-shaderc")))
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "windows"))
        return shaders

    def test_every_shader_goes_through_the_compiler_of_direct3d_and_one_refusal_hides_no_other(self, tmp_path, engine):
        recorded = RecordedCommands(tmp_path)
        assert Direct3DShaders(recorded.context).run() == {"shaders": 2}
        assert [Path(command[1]).name for command in recorded.commands] == ["glow.glsl", "glow.shader", "lens3d.glsl", "lens3d.shader"]
        assert recorded.commands[2][-4:] == ["--target", "hlsl5", "--without", "stereo"]

        recorded.context.process.run = functools.partial(Direct3DShadersTest.refuse, ("glow", "lens3d"))
        with pytest.raises(BuildError, match='refuses 2 of 2 shaders, "2d/glow", "3d/post/lens3d"'):
            Direct3DShaders(recorded.context).run()

    def test_another_system_names_the_one_that_holds_the_compiler(self, tmp_path, engine, monkeypatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        with pytest.raises(UnsupportedTargetError, match="Only Windows holds the compiler of Direct3D"):
            Direct3DShaders(RecordedCommands(tmp_path).context).run()
