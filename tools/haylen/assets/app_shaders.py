import contextlib
import json
import re
import subprocess
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.sdk.selected_sdk import SelectedSdk
from haylen.toolchains.shader_compiler import ShaderCompiler


class AppShaders:
    """Compiles the shaders under `content/shaders` of an app into `.shader` packages with every variant the engine draws with, which the shader library declares for a material of 2D with the vertex stage `haylen_vs`, a tone mapping of 3D with the vertex stage `haylen_output3d_vs`, a post material of 3D with the vertex stage `haylen_post3d_vs`, a surface of 3D that includes `haylen/surface3d.glsl`, whose library declares its program, or a raw shader of 3D that includes `haylen/raw3d.glsl` and declares the program `raw3d`, for every shader language of the engine, whenever a package is older than its source, the sources it may include, the shader library or the pin of the compiler. The compiler runs on the host, never on the target. When the SDK of the target is the SDK of a port with a shader tool, the host tool `port-shaders` of this machine, the compiler runs the tool on every stage of the language that the port reads and writes the code of the device of the port into the `port` target of the package."""

    LIBRARY = Repository.ENGINE / "shaders" / "include"
    # The vertex stages that name the kinds of sources, a material of 2D, a tone mapping of 3D and a post material of 3D, whose libraries declare the variants of the program of a source.
    KINDS: ClassVar[tuple[str, ...]] = ("haylen_vs", "haylen_output3d_vs", "haylen_post3d_vs")
    PROGRAM = re.compile(r"^\s*@program\s+(\w+)\s+(\w+)\s+(\w+)", re.MULTILINE)
    # The include of the surface contract of 3D, whose library declares the program of every surface shader.
    SURFACE = re.compile(r"^\s*@include\s+haylen/surface3d\.glsl\s*$", re.MULTILINE)
    # The include of the raw shaders of 3D, whose sources declare the program `raw3d`.
    RAW = re.compile(r"^\s*@include\s+haylen/raw3d\.glsl\s*$", re.MULTILINE)
    RAW_PROGRAM = "raw3d"
    # The name of the shader tool among the host tools of the SDK of a port, whatever the suffix of its file, and the file of the SDK that names the shader languages of the port, the first of which the tool reads.
    PORT_TOOL = "port-shaders"
    PORT_FILE = Path("share") / "haylen" / "haylen-port.json"

    def __init__(self, context: ToolingContext, sdk: SelectedSdk | None = None) -> None:
        self.context = context
        self.sdk = sdk

    @staticmethod
    def sources(app: Path) -> list[Path]:
        """Lists the sources that declare a program or include the surface contract of 3D, which compile, while the other sources are files they include."""
        sources = []
        for path in sorted((app / "content" / "shaders").rglob("*.glsl")):
            with contextlib.suppress(FileNotFoundError):
                text = path.read_text(encoding="utf-8")
                if re.search(r"^\s*@program\b", text, re.MULTILINE) or AppShaders.SURFACE.search(text):
                    sources.append(path)
        return sources

    @staticmethod
    def newest_input(app: Path) -> float:
        newest = ShaderCompiler.PIN.stat().st_mtime
        for path in [*(app / "content" / "shaders").rglob("*.glsl"), *AppShaders.LIBRARY.rglob("*.glsl")]:
            with contextlib.suppress(FileNotFoundError):
                newest = max(newest, path.stat().st_mtime)
        return newest

    def port_tool(self) -> Path | None:
        """The shader tool of the SDK of the target for this machine, or nothing when the SDK is no port SDK with one."""
        if self.sdk is None:
            return None
        for tool in self.sdk.manifest.host_tools:
            if Path(tool.name).stem == AppShaders.PORT_TOOL and tool.system == Host.system() and tool.architecture == Host.architecture():
                return self.sdk.manifest.path(tool.path)
        return None

    def update(self, app: Path, force: bool = False) -> list[Path]:
        """Compiles the shaders of an app that are out of date, or every one with `force`, and returns the compiled sources."""
        if not (app / "content" / "shaders").is_dir():
            return []
        newest = AppShaders.newest_input(app)
        port_tool = self.port_tool()
        compiled = []
        for source in AppShaders.sources(app):
            output = source.with_suffix(".shader")
            current = output.is_file() and output.stat().st_mtime >= newest
            if force or not current:
                self.compile(source, output, port_tool)
                compiled.append(source)
        return compiled

    def compile(self, source: Path, output: Path, port_tool: Path | None) -> None:
        try:
            text = source.read_text(encoding="utf-8")
        except FileNotFoundError:
            return
        declared = AppShaders.PROGRAM.findall(text)
        if AppShaders.SURFACE.search(text) and declared:
            raise BuildError(
                f'The surface shader `{Repository.shown(source)}` declares a "@program", while "haylen/surface3d.glsl" declares the program of every surface shader. Remove its "@program" line.'
            )
        raw = AppShaders.RAW.search(text) is not None
        if raw and (len(declared) != 1 or declared[0][0] != AppShaders.RAW_PROGRAM):
            raise BuildError(f'The raw shader `{Repository.shown(source)}` must declare exactly one "@program", named "raw3d", that pairs its vertex and fragment stages.')
        if not raw and not AppShaders.SURFACE.search(text) and (len(declared) != 1 or declared[0][1] not in AppShaders.KINDS):
            raise BuildError(
                f'The shader `{Repository.shown(source)}` must declare exactly one "@program" whose vertex shader is "haylen_vs" from "haylen/material.glsl", "haylen_output3d_vs" from "haylen/output3d.glsl" or "haylen_post3d_vs" from "haylen/post3d.glsl", include "haylen/surface3d.glsl" for a surface of 3D, or include "haylen/raw3d.glsl" and declare the program "raw3d" for a raw shader of 3D.'
            )
        port = self.port_arguments(port_tool) if port_tool is not None else []
        command = [str(ShaderCompiler.path(self.context)), str(source.resolve()), "--output", str(output.resolve()), "--include", str(AppShaders.LIBRARY), *port]
        compiled = subprocess.run(command, capture_output=True, text=True, encoding="utf-8", errors="replace", check=False)
        if compiled.returncode != 0:
            raise BuildError(f"The shader `{Repository.shown(source)}` does not compile, and the Haylen shader compiler names the lines below.", details=f"{compiled.stdout}{compiled.stderr}".strip())
        self.context.terminal.success(f"Compiled `{Repository.shown(source)}` into `{Repository.shown(output)}`.")

    def port_arguments(self, tool: Path) -> list[str]:
        """The arguments that run the shader tool of a port through the compiler, on the code of the first shader language of the port, as the build of the engine runs it: a CMake script through `cmake -P`, and any other tool as it is."""
        assert self.sdk is not None
        description = json.loads(self.sdk.manifest.path(AppShaders.PORT_FILE.as_posix()).read_text(encoding="utf-8"))
        command = ["cmake", "-P", str(tool)] if tool.suffix == ".cmake" else [str(tool)]
        return ["--port-from", str(description["shaderLanguages"][0]), *(part for argument in command for part in ("--port-command", argument))]
