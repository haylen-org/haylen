from pathlib import Path

from haylen.cmake.shader_stages import ShaderStages
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.toolchains.shader_compiler import ShaderCompiler


class HlslBytecode:
    """Gives the shader packages of a protected release for Windows the bytecode of their HLSL, those of 3D of the engine and those of the app and its plugins alike, so Direct3D 11 compiles none of them on the machine of the person who runs the app. The shader compiler makes it with the compiler of Direct3D that only Windows holds, so a release that another system builds keeps the HLSL alone, which the device compiles. An app that carries every variant of the shaders of 3D keeps the HLSL alone too, since the bytecode of all of them would take the build hours."""

    SYSTEM = "windows"
    SUFFIX = ".shader"
    # How the build ends when the release keeps the HLSL alone.
    CONSEQUENCE = "so Direct3D 11 compiles its shaders the first time the app draws with them, which takes up to minutes for the largest"

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def add(self, app: AppManifest, package: Path) -> None:
        """Adds the bytecode to every shader package of a staged package, or notes why the release goes without it."""
        shaders = sorted(package.rglob(f"*{HlslBytecode.SUFFIX}"))
        if not shaders:
            return
        if Host.system() != HlslBytecode.SYSTEM:
            self.context.terminal.note(f"The release carries no bytecode of Direct3D 11, which only a build on Windows makes, {HlslBytecode.CONSEQUENCE}.")
            return
        if "features" not in app.section("graphics3d"):
            self.context.terminal.note(
                f'The release carries no bytecode of Direct3D 11, since the app carries every variant of the shaders of 3D, {HlslBytecode.CONSEQUENCE}. List the features of 3D it draws with in "graphics3d.features" of `haylen.json`, or [] for an app without 3D.'
            )
            return

        self.context.terminal.step(f'Compiling the shaders of "{app.name}" for Direct3D 11')
        self.context.terminal.note("The first release compiles every shader and can take many minutes, and a later one compiles only those that changed.")
        for shader in shaders:
            self.context.process.run([ShaderCompiler.path(self.context), shader, "--output", shader, "--hlsl-bytecode", *ShaderStages.app_arguments(self.context)])
