from pathlib import Path

from haylen.cmake.shader_stages import ShaderStages
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.model.app_manifest import AppManifest
from haylen.model.built_in_plugins import BuiltInPlugins
from haylen.model.package_layout import PackageLayout
from haylen.shaders.app_shaders import AppShaders
from haylen.toolchains.shader_compiler import ShaderCompiler


class HlslBytecode:
    """Gives the shader packages of a protected release for Windows the bytecode of their HLSL, so Direct3D 11 compiles none of them on the machine of the person who runs the app. The shader compiler makes it with the compiler of Direct3D that only Windows holds, so a release that another system builds keeps the HLSL alone, which the device compiles. The packages of 3D of the engine and the material graphs that list no `features` carry the variants of every feature of 3D in an app without `graphics3d.features`, whose bytecode would take the build hours, so they wait for that list, and every other shader always gets it."""

    SYSTEM = "windows"
    SUFFIX = ".shader"
    STEP_NOTE = "The first release compiles every shader once, which takes some minutes by the features of 3D that the app lists, and a later one takes them from the cache and compiles only those that changed."

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def add(self, app: AppManifest, layout: PackageLayout, package: Path) -> None:
        """Adds the bytecode to the shader packages of a staged package of a layout, and notes which ones go without it and why."""
        shaders = sorted(package.rglob(f"*{HlslBytecode.SUFFIX}"))
        if not shaders:
            return
        if Host.system() != HlslBytecode.SYSTEM:
            self.context.terminal.note(
                "The release carries no bytecode of Direct3D 11, which only a build on Windows makes, so Direct3D 11 compiles its shaders the first time the app draws with them."
            )
            return

        if BuiltInPlugins.draws_3d(app) and "features" not in app.section("graphics3d"):
            engine = package / PackageLayout.SHADERS
            graphs = [shader for shader in shaders if HlslBytecode.is_unlisted_graph(shader, layout.prepared / shader.relative_to(package))]
            named = f" and the material graphs {', '.join(f'"{graph.relative_to(package).with_suffix("").as_posix()}"' for graph in graphs)}" if graphs else ""
            self.context.terminal.note(
                f'The shaders of 3D of the engine{named} go without the bytecode of Direct3D 11, since they carry the variants of every feature of 3D, so Direct3D 11 compiles each one the first time the app draws with it. List the features that the app draws with in "graphics3d.features" of `haylen.json`.'
            )
            shaders = [shader for shader in shaders if shader not in graphs and not shader.is_relative_to(engine)]
        if not shaders:
            return

        self.context.terminal.step(f'Compiling the shaders of "{app.name}" for Direct3D 11')
        self.context.terminal.note(HlslBytecode.STEP_NOTE)
        for shader in shaders:
            self.context.process.run([ShaderCompiler.path(self.context), shader, "--output", shader, "--hlsl-bytecode", *ShaderStages.app_arguments(self.context)])

    @staticmethod
    def is_unlisted_graph(shader: Path, prepared: Path) -> bool:
        """Whether a staged shader package comes from a material graph that lists no `features`, which is the staged graph beside it or the material of a model, the one kind of shader among the prepared assets."""
        graph = shader.with_suffix(AppShaders.GRAPH)
        return AppShaders.graph_features(graph) is None if graph.is_file() else prepared.is_file()
