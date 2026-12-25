import json
from pathlib import Path

from haylen.cmake.shader_stages import ShaderStages
from haylen.content.content_tool import ContentTool
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.toolchains.shader_compiler import ShaderCompiler


class HlslBytecode:
    """Gives the shader packages of a protected release for Windows the bytecode of their HLSL, so Direct3D 11 compiles none of them on the machine of the person who runs the app. The shader compiler makes it with the compiler of Direct3D that only Windows holds, so a release that another system builds keeps the HLSL alone, which the device compiles. What carries the variants of the features of 3D, the packages of 3D of the engine and a shader of the app or of a plugin with many of them, such as the material graph of a lit surface, gets it once those features are listed, in the app or in the graph itself, since the bytecode of every variant would take the build hours, and every other shader always gets it."""

    SYSTEM = "windows"
    SUFFIX = ".shader"
    LANGUAGE = "hlsl5"
    # The most stages of a shader with variants of 3D that gets its bytecode without a list of the features, more than any surface, sky or raw shader takes and far fewer than the graph of a lit surface.
    UNLISTED_STAGES = 100
    STEP_NOTE = "The first release compiles every shader once, which takes from a few minutes to about an hour by the features of 3D that the app lists, and a later one takes them from the cache and compiles only those that changed."

    def __init__(self, context: ToolingContext, tool: ContentTool) -> None:
        self.context = context
        self.tool = tool

    def add(self, app: AppManifest, package: Path) -> None:
        """Adds the bytecode to the shader packages of a staged package, and notes which ones go without it and why."""
        shaders = sorted(path.relative_to(package).as_posix() for path in package.rglob(f"*{HlslBytecode.SUFFIX}"))
        if not shaders:
            return
        if Host.system() != HlslBytecode.SYSTEM:
            self.context.terminal.note(
                "The release carries no bytecode of Direct3D 11, which only a build on Windows makes, so Direct3D 11 compiles its shaders the first time the app draws with them."
            )
            return
        if "features" not in app.section("graphics3d"):
            shaders = self.without_unlisted(package, shaders)
        if not shaders:
            return

        self.context.terminal.step(f'Compiling the shaders of "{app.name}" for Direct3D 11')
        self.context.terminal.note(HlslBytecode.STEP_NOTE)
        for shader in shaders:
            file = package / shader
            self.context.process.run([ShaderCompiler.path(self.context), file, "--output", file, "--hlsl-bytecode", *ShaderStages.app_arguments(self.context)])

    def without_unlisted(self, package: Path, shaders: list[str]) -> list[str]:
        """The shader packages of an app that lists no features of 3D without those that carry the variants of every feature, which a note names."""
        engine = [shader for shader in shaders if shader.startswith(f"{PackageLayout.SHADERS}/")]
        if engine:
            self.context.terminal.note(
                'The shaders of 3D of the engine go without the bytecode of Direct3D 11, since the app carries every variant of them, so Direct3D 11 compiles each one the first time the app draws with it, which takes more than a minute for the largest. List the features of 3D it draws with in "graphics3d.features" of `haylen.json`, or [] for an app without 3D.'
            )
        survey = json.loads(self.tool.capture(["variants", package, "--json"]))
        waiting = [entry["path"] for entry in survey if entry["path"] not in engine and HlslBytecode.waits(entry)]
        if waiting:
            names = ", ".join(f'"{path.removesuffix(HlslBytecode.SUFFIX)}"' for path in waiting)
            self.context.terminal.note(
                f'These shaders go without the bytecode of Direct3D 11, since they carry the variants of every feature of 3D: {names}. List the features they draw with in "graphics3d.features" of `haylen.json`, or in the "features" of a material graph.'
            )
        return [shader for shader in shaders if shader not in engine and shader not in waiting]

    @staticmethod
    def waits(entry: dict) -> bool:
        """Whether a shader waits for a list of the features of 3D, by what the content tool tells of its package."""
        return not entry["listed"] and entry["mixes"] > 1 and entry["stages"].get(HlslBytecode.LANGUAGE, 0) > HlslBytecode.UNLISTED_STAGES
