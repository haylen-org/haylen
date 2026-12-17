import functools
import json
import re
import shutil
import subprocess
import sys
from collections.abc import Callable, Iterator
from pathlib import Path

import pytest

from haylen.assets.app_shaders import AppShaders
from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.sdk.sdk_manifest import SdkManifest
from haylen.sdk.selected_sdk import SelectedSdk
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.tooling_fixture import ToolingFixture


class AppShadersTest:
    """The shaders of an app compile with the shader compiler and, for the target of a port, through the shader tool that the SDK of the port carries, which here is the one of the test port."""

    # A compiler of the tests that writes the arguments it took as its package, so the tests read what the tooling asked for.
    COMPILER = "import json, sys\noutput = sys.argv[sys.argv.index('--output') + 1]\nopen(output, 'w', encoding='utf-8').write(json.dumps(sys.argv[1:]))\n"

    @staticmethod
    def app(fixture: ToolingFixture, monkeypatch: pytest.MonkeyPatch) -> Path:
        compiler = fixture.folder / "haylen-shaderc"
        compiler.write_text(f"#!{sys.executable}\n{AppShadersTest.COMPILER}", encoding="utf-8")
        compiler.chmod(0o755)
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(lambda context: compiler))
        app = fixture.app({})
        (app / "content" / "shaders").mkdir(parents=True)
        (app / "content" / "shaders" / "glow.glsl").write_text("@program glow haylen_vs glow_fs\n", encoding="utf-8")
        return app

    @staticmethod
    def port_sdk(fixture: ToolingFixture) -> SelectedSdk:
        folder = fixture.folder / "port-sdk"
        (folder / "bin").mkdir(parents=True)
        shutil.copy2(Repository.ENGINE / "tests" / "data" / "port" / "port-shaders.cmake", folder / "bin" / "port-shaders.cmake")
        slice_entry = {
            "system": "test-port",
            "environment": "host",
            "architectures": [Host.architecture()],
            "abi": f"test-port-{Host.architecture()}",
            "toolchain": "test-port-cc",
            "runtime": "host-c++",
            "minimumSystemVersion": "1.0",
            "graphicsApis": ["port"],
            "capabilities": [],
            "libraries": {"haylen": "lib/libhaylen.a", "haylen-runtime": "lib/libhaylen-runtime.a", "haylen-lua": "lib/libhaylen-lua.a", "haylen-player": "lib/haylen-player.o"},
        }
        tool = {"name": "port-shaders.cmake", "system": Host.system(), "architecture": Host.architecture(), "path": "bin/port-shaders.cmake"}
        document = {
            "format": 1,
            "port": "test-port",
            "portVersion": "1.0.0",
            "engineVersion": Repository.engine_version(),
            "revision": ToolingFixture.REVISION,
            "configuration": "Debug",
            "slices": [slice_entry],
            "hostTools": [tool],
        }
        (folder / SdkManifest.FILE).write_text(json.dumps(document), encoding="utf-8")
        (folder / AppShaders.PORT_FILE).parent.mkdir(parents=True)
        (folder / AppShaders.PORT_FILE).write_text(json.dumps({"shaderLanguages": ["spirv"]}), encoding="utf-8")
        manifest = SdkManifest.load(folder)
        return SelectedSdk(manifest, manifest.slices[0])

    @staticmethod
    def arguments(app: Path) -> list[str]:
        return json.loads((app / "content" / "shaders" / "glow.shader").read_text(encoding="utf-8"))

    @pytest.mark.skipif(sys.platform == "win32", reason="The compiler of the test is a script with a shebang.")
    def test_the_shader_tool_of_a_port_runs_through_the_compiler_on_the_language_of_the_port(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = AppShadersTest.app(fixture, monkeypatch)
        AppShaders(fixture.context).update(app)
        assert "--port-from" not in AppShadersTest.arguments(app)

        port = AppShadersTest.port_sdk(fixture)
        assert AppShaders(fixture.context, port).update(app, force=True) == [app / "content" / "shaders" / "glow.glsl"]
        arguments = AppShadersTest.arguments(app)
        assert arguments[arguments.index("--port-from") + 1] == "spirv"
        command = [arguments[index + 1] for index, part in enumerate(arguments) if part == "--port-command"]
        assert command == ["cmake", "-P", str(port.manifest.folder / "bin" / "port-shaders.cmake")]

    @staticmethod
    def rglob_with_gone(folder: Path, listed: Callable, shaders: Path, gone: Path, pattern: str) -> Iterator[Path]:
        """Lists a folder as the system does, and lists a source of the shaders that goes away right after."""
        yield from listed(folder, pattern)
        if folder == shaders:
            yield gone

    @staticmethod
    def compiler(*arguments: object, **options: object) -> None:
        raise AssertionError("The compiler ran for a source that went away.")

    def test_a_source_that_goes_away_while_the_folder_is_read_is_skipped_and_never_compiles(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        shaders = app / "content" / "shaders"
        shaders.mkdir(parents=True)
        (shaders / "glow.glsl").write_text("@program glow haylen_vs glow_fs\n", encoding="utf-8")
        gone = shaders / "gone.glsl"
        listed = Path.rglob
        monkeypatch.setattr(Path, "rglob", functools.partialmethod(AppShadersTest.rglob_with_gone, listed, shaders, gone))
        monkeypatch.setattr(subprocess, "run", AppShadersTest.compiler)

        assert AppShaders.sources(app) == [shaders / "glow.glsl"]
        assert AppShaders.newest_input(app) >= (shaders / "glow.glsl").stat().st_mtime
        AppShaders(fixture.context).compile(gone, gone.with_suffix(".shader"), None)
        assert not gone.with_suffix(".shader").exists()

    @staticmethod
    def compiler_path(context: object) -> Path:
        return Path("haylen-shaderc")

    @staticmethod
    def record_command(recorded: list, command: list, **options: object) -> subprocess.CompletedProcess:
        """Keeps the command of the compiler, and writes no package."""
        recorded.extend(command)
        return subprocess.CompletedProcess(command, 0, "", "")

    def test_a_material_a_tone_mapping_a_post_material_a_surface_and_a_raw_shader_compile_the_variants_that_their_library_declares(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        shaders = app / "content" / "shaders"
        shaders.mkdir(parents=True)
        (shaders / "soft.glsl").write_text("@program soft haylen_output3d_vs soft_fs\n", encoding="utf-8")
        (shaders / "glow.glsl").write_text("@program glow haylen_vs glow_fs\n", encoding="utf-8")
        (shaders / "lines.glsl").write_text("@include haylen/post3d.glsl\n@program lines haylen_post3d_vs lines_fs\n", encoding="utf-8")
        (shaders / "other.glsl").write_text("@program other screen_vs other_fs\n", encoding="utf-8")
        (shaders / "lava.glsl").write_text("@include haylen/surface3d.glsl\n@block surface_fragment\n@end\n", encoding="utf-8")
        (shaders / "twice.glsl").write_text("@include haylen/surface3d.glsl\n@program twice haylen_vs twice_fs\n", encoding="utf-8")
        (shaders / "stars.glsl").write_text("@include haylen/raw3d.glsl\n@program raw3d stars_vs stars_fs\n", encoding="utf-8")
        (shaders / "misnamed.glsl").write_text("@include haylen/raw3d.glsl\n@program sky sky_vs sky_fs\n", encoding="utf-8")
        recorded: list[str] = []
        monkeypatch.setattr(subprocess, "run", functools.partial(AppShadersTest.record_command, recorded))
        monkeypatch.setattr(ShaderCompiler, "path", staticmethod(AppShadersTest.compiler_path))

        assert AppShaders.sources(app) == [shaders / name for name in ("glow.glsl", "lava.glsl", "lines.glsl", "misnamed.glsl", "other.glsl", "soft.glsl", "stars.glsl", "twice.glsl")]
        for name in ("soft", "glow", "lines", "lava", "stars"):
            recorded.clear()
            AppShaders(fixture.context).compile(shaders / f"{name}.glsl", shaders / f"{name}.shader", None)
            assert recorded[recorded.index("--include") + 1] == str(AppShaders.LIBRARY)
            assert "--variant" not in recorded
        with pytest.raises(BuildError, match=re.escape('"haylen_post3d_vs" from "haylen/post3d.glsl"')):
            AppShaders(fixture.context).compile(shaders / "other.glsl", shaders / "other.shader", None)
        with pytest.raises(BuildError, match=re.escape('"haylen/surface3d.glsl" declares the program of every surface shader')):
            AppShaders(fixture.context).compile(shaders / "twice.glsl", shaders / "twice.shader", None)
        with pytest.raises(BuildError, match=re.escape('must declare exactly one "@program", named "raw3d"')):
            AppShaders(fixture.context).compile(shaders / "misnamed.glsl", shaders / "misnamed.shader", None)
