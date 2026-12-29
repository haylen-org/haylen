import hashlib
import json
from pathlib import Path

from haylen.core.folders import Folders
from haylen.core.staged_files import StagedFiles
from haylen.core.tooling_context import ToolingContext
from haylen.model.package_layout import PackageLayout
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from haylen.toolchains.shader_compiler import ShaderCompiler


class MetalLibraries:
    """Gives the shader packages of an app and its plugins the Metal libraries of their stages for an Apple product, so the Metal device loads them as it loads those of the engine, instead of compiling their Metal code the first time the app runs. A library belongs to one kind of device, such as an Apple TV or a simulator, while every target of the app shares the import cache, so each product keeps its own packages in its build folder, which its package carries in place of those of the cache. A package that comes without its source, such as the one of a closed plugin, keeps the Metal code alone, which the device compiles."""

    SUFFIX = ".shader"
    # The record of the packages with their libraries, next to their folder, with the digest of the package of the import cache that each one repeats and of the file itself.
    RECORD = "haylen-metal-libraries.json"

    def __init__(self, context: ToolingContext, features: ShaderFeatures) -> None:
        self.context = context
        self.shaders = AppShaders(context, features)

    def update(self, layout: PackageLayout, library: str) -> list[Path]:
        """Compiles the shaders of a package whose libraries are out of date, for the kind of device that `library` names to the shader compiler, such as `msl-ios=appletvos,air64-apple-tvos16.3`, and returns their sources. The import cache holds the current packages by then, whose stages the compiler kept, so only the libraries compile."""
        folder = layout.device_shaders
        assert folder is not None
        record_file = folder.parent / MetalLibraries.RECORD
        record = AppShaders.read_record(record_file)
        folders = AppShaders.folders(layout)
        shared = hashlib.sha256(library.encode() + b"\0" + ShaderCompiler.identity(self.context)).hexdigest()
        kept = {}
        compiled = []
        for source, written in MetalLibraries.sources(layout):
            package = AppShaders.file_digest(written)
            if package is None:
                continue
            path = Path(str(layout.to_package(source))).with_suffix(MetalLibraries.SUFFIX).as_posix()
            output = folder / path
            entry = {"inputs": hashlib.sha256(f"{shared}:{package}".encode()).hexdigest(), "package": AppShaders.file_digest(output)}
            if entry["package"] is None or record.get(path) != entry:
                if not compiled:
                    self.context.terminal.step("Compiling the shaders of the app into Metal libraries")
                prefix = next((prefix for prefix, shaders in folders if source.is_relative_to(shaders)), "")
                with StagedFiles.folder(folder) as staging:
                    staged = staging / output.name
                    self.shaders.compile(source, staged, None, AppShaders.owner(prefix), str(layout.to_package(source)), library)
                    StagedFiles.place(staged, output)
                entry["package"] = AppShaders.file_digest(output)
                compiled.append(source)
            kept[path] = entry

        if kept != record:
            StagedFiles.write(record_file, json.dumps(kept, indent=2, sort_keys=True) + "\n")
        Folders.keep_only(folder, kept)
        self.note_missing(layout, kept)
        return compiled

    @staticmethod
    def sources(layout: PackageLayout) -> list[tuple[Path, Path]]:
        """Every shader source of the app and its plugins and every material graph that the tooling made from a model, each with the package that it compiled into without libraries."""
        graphs = sorted(layout.prepared.rglob(f"*{AppShaders.GRAPH}"))
        return [*((source, AppShaders.output(layout, source)) for source in AppShaders.sources(layout)), *((graph, graph.with_suffix(MetalLibraries.SUFFIX)) for graph in graphs)]

    def note_missing(self, layout: PackageLayout, kept: dict[str, dict[str, str | None]]) -> None:
        """Names the shader packages of the content that go without libraries, since the tooling has no source of them."""
        missing = [path for path in layout.files() if path.endswith(MetalLibraries.SUFFIX) and PackageLayout.asset_path(path) is not None and path not in kept]
        if missing:
            named = ", ".join(f"`{path}`" for path in missing)
            self.context.terminal.note(f"The app holds no source of the shaders {named}, so Metal compiles them on the device the first time the app draws with them.")
