from pathlib import Path

from haylen.cmake.shader_stages import ShaderStages
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.toolchains.shader_compiler import ShaderCompiler


class HlslBytecode:
    """Gives the shader packages of a protected release for Windows the bytecode of their HLSL, so Direct3D 11 compiles none of them on the machine of the person who runs the app. The shader compiler makes it with the compiler of Direct3D that only Windows holds, so a release that another system builds keeps the HLSL alone, which the device compiles. The shaders of the app and of its plugins always get it, and the packages of 3D of the engine once the app lists the features of 3D that it draws with, since the bytecode of every variant of them would take the build many hours."""

    SYSTEM = "windows"
    SUFFIX = ".shader"
    STEP_NOTE = "The first release compiles every shader once, which takes from a few minutes to about an hour by the features of 3D that the app lists, and a later one takes them from the cache and compiles only those that changed."

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def add(self, app: AppManifest, package: Path) -> None:
        """Adds the bytecode to the shader packages of a staged package, and notes which ones go without it and why."""
        shaders = sorted(package.rglob(f"*{HlslBytecode.SUFFIX}"))
        if not shaders:
            return
        if Host.system() != HlslBytecode.SYSTEM:
            self.context.terminal.note(
                "The release carries no bytecode of Direct3D 11, which only a build on Windows makes, so Direct3D 11 compiles its shaders the first time the app draws with them."
            )
            return

        engine = package / PackageLayout.SHADERS
        if "features" not in app.section("graphics3d") and engine.is_dir():
            self.context.terminal.note(
                'The shaders of 3D of the engine go without the bytecode of Direct3D 11, since the app carries every variant of them, so Direct3D 11 compiles each one the first time the app draws with it, which takes more than a minute for the largest. List the features of 3D it draws with in "graphics3d.features" of `haylen.json`, or [] for an app without 3D.'
            )
            shaders = [shader for shader in shaders if not shader.is_relative_to(engine)]
        if not shaders:
            return

        self.context.terminal.step(f'Compiling the shaders of "{app.name}" for Direct3D 11')
        self.context.terminal.note(HlslBytecode.STEP_NOTE)
        for shader in shaders:
            self.context.process.run([ShaderCompiler.path(self.context), shader, "--output", shader, "--hlsl-bytecode", *ShaderStages.app_arguments(self.context)])
