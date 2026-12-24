import json
import tempfile
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.model.tool_status import ToolStatus


class ShaderCompiler:
    """The Haylen shader compiler, a host tool: the build that `HAYLEN_SHADER_COMPILER` names, or the release that `engine/cmake/haylen-shader-compiler.json` pins, which the script of the engine downloads into `.tools` where the release has a binary for this machine and builds from its commit elsewhere."""

    NAME = "haylen-shaderc"
    VARIABLE = "HAYLEN_SHADER_COMPILER"
    SCRIPT = Repository.ENGINE / "cmake" / "haylen-shader-compiler.cmake"
    PIN = Repository.ENGINE / "cmake" / "haylen-shader-compiler.json"
    # The compiler that this command found, which the script of the engine looks up once per command.
    found: ClassVar[dict[str, Path]] = {}

    @staticmethod
    def path(context: ToolingContext) -> Path:
        if "compiler" not in ShaderCompiler.found:
            ShaderCompiler.found["compiler"] = ShaderCompiler.locate(context)
        return ShaderCompiler.found["compiler"]

    @staticmethod
    def source_cache(context: ToolingContext) -> Path:
        """The folder of the sources of the dependencies, which every tree shares."""
        return Path(context.environment.get("CPM_SOURCE_CACHE", str(Repository.ROOT / ".cache" / "cpm")))

    @staticmethod
    def identity(context: ToolingContext) -> bytes:
        """What names the compiler that compiles: the bytes of the build that `HAYLEN_SHADER_COMPILER` names, or the pin of the release, which names its commit and the SHA-256 of its binaries."""
        named = context.environment.get(ShaderCompiler.VARIABLE)
        if named:
            return ShaderCompiler.path(context).read_bytes()
        return ShaderCompiler.PIN.read_bytes()

    @staticmethod
    def locate(context: ToolingContext) -> Path:
        named = context.environment.get(ShaderCompiler.VARIABLE)
        if named:
            compiler = Path(named)
            if not compiler.is_file():
                raise MissingToolchainError(
                    f'The variable "{ShaderCompiler.VARIABLE}" names `{named}`, which is not a build of the Haylen shader compiler. Point it at the executable "haylen-shaderc" or unset it.'
                )
            return compiler.resolve()
        with tempfile.TemporaryDirectory() as folder:
            result = Path(folder) / "compiler"
            context.process.run(
                [
                    "cmake",
                    f"-DHAYLEN_SHADERC_CACHE={Repository.TOOLS.as_posix()}",
                    f"-DHAYLEN_SHADERC_RESULT={result.as_posix()}",
                    f"-DCPM_SOURCE_CACHE={ShaderCompiler.source_cache(context).as_posix()}",
                    "-P",
                    ShaderCompiler.SCRIPT,
                ]
            )
            return Path(result.read_text(encoding="utf-8"))

    @staticmethod
    def status(context: ToolingContext) -> ToolStatus:
        """Tells whether the pinned compiler is in `.tools` without fetching it, or whether the build that `HAYLEN_SHADER_COMPILER` names is there. A missing pinned compiler is no problem, since the first build fetches it."""
        if context.environment.get(ShaderCompiler.VARIABLE):
            try:
                return ToolStatus(name=ShaderCompiler.NAME, role=ToolStatus.Role.HOST, version=None, path=ShaderCompiler.locate(context), problem=None)
            except MissingToolchainError as error:
                return ToolStatus(name=ShaderCompiler.NAME, role=ToolStatus.Role.HOST, version=None, path=None, problem=error.message)

        # The script of the engine keeps each commit in a folder named after its first seven characters.
        pin = json.loads(ShaderCompiler.PIN.read_text(encoding="utf-8"))
        executable = Repository.TOOLS / f"{ShaderCompiler.NAME}-{pin['commit'][:7]}" / Host.executable(ShaderCompiler.NAME)
        return ToolStatus(name=ShaderCompiler.NAME, role=ToolStatus.Role.HOST, version=pin["version"], path=executable if executable.exists() else None, problem=None)
