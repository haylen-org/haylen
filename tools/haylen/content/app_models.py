import functools
import shutil
import tempfile
from collections.abc import Mapping
from pathlib import Path, PurePosixPath

from haylen.content.asset_task import AssetTask
from haylen.content.gltf_references import GltfReferences
from haylen.content.model_tool import ModelTool
from haylen.core.frozen import Frozen
from haylen.model.app_manifest import AppManifest
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.package_layout import PackageLayout
from haylen.shaders.app_shaders import AppShaders


class AppModels:
    """The glTF files of the content of an app and of its plugins that the model tool prepares. A model takes the profile of the first rule of `models.rules` of `haylen.json` that matches its asset path, and keeps its package path and its form: a GLB file stays one file, and a `.gltf` file takes one buffer beside it in place of the buffers that it named, which leave the package unless another `.gltf` file of the package still reads them. The images beside a model stay where they are and take the profiles of `textures` by their own paths, while the profile of `textures` that the model names encodes the images inside it. The material graphs that the tool makes of the procedural graphs of a model compile beside it, as the graphs of the content do. A model that Blender converted from another format takes the profile of the file that the developer saved. A model without a profile, or whose profile only says how it converts, reaches the package as it is."""

    MODELS = frozenset({".glb", ".gltf"})
    # The files whose change prepares a model again: the models and the buffers beside them.
    PARTS = frozenset({*MODELS, ".bin"})
    BUFFER = ".bin"
    # The keys of a profile that decide how Blender converts a model of another format, which the model tool does not read.
    CONVERSION = frozenset({"convert", "scale"})
    # The key of a profile that turns the procedural graphs of a model into surface shaders, which an app that draws nothing in 3D does without.
    SHADERS = "proceduralShaders"

    def __init__(self, tool: ModelTool, shaders: AppShaders) -> None:
        self.tool = tool
        self.shaders = shaders

    @staticmethod
    def takes(path: str) -> bool:
        """Whether a file is a part of a model that a rule may name, by its package path."""
        return PackageLayout.asset_path(path) is not None and PurePosixPath(path).suffix in AppModels.PARTS

    def tasks(self, app: AppManifest, layout: PackageLayout) -> list[AssetTask]:
        """The models of the package that the model tool prepares for its platform."""
        section = app.section("models")
        files = layout.unprepared()
        models = {path: file for path, file in files.items() if AppModels.takes(path) and file.suffix in AppModels.MODELS}
        saved = {output: path for path, entry in layout.conversions().items() for output in entry["outputs"]}
        found = {path: AssetProfiles.of_asset(section, PackageLayout.asset_path(saved.get(path, path))) for path in models}
        profiles = {path: profile for path, profile in found.items() if profile is not None and (not profile or profile.keys() - AppModels.CONVERSION)}
        if not profiles:
            return []

        documents = {path: GltfReferences.read(file) for path, file in models.items()}
        buffers = {path: GltfReferences.paths(document, path, "buffers") for path, document in documents.items()}
        shared = {buffer for path in models if path not in profiles for buffer in buffers[path]}
        tasks = []
        for path, profile in profiles.items():
            parts = {part: files[part] for part in (*buffers[path], *GltfReferences.paths(documents[path], path, "images")) if part in files}
            options = self.options(app, profile, layout.platform)
            materials = documents[path].get("materials", []) if AppModels.SHADERS in options else []
            tasks.append(
                AssetTask(
                    path,
                    models[path],
                    path,
                    options,
                    functools.partial(self.prepare, path, {path: models[path], **parts}, options),
                    parts=tuple(files[buffer] for buffer in buffers[path] if buffer in files),
                    companions=(*([path + AppModels.BUFFER] if models[path].suffix == ".gltf" else []), *(f"{path}.material-{place}.shader" for place in range(len(materials)))),
                    replaces=tuple(buffer for buffer in buffers[path] if buffer in files and buffer not in shared),
                )
            )
        return tasks

    def options(self, app: AppManifest, profile: Mapping[str, object], platform: str | None) -> dict[str, object]:
        """The keys of a model profile with the texture profile that it names in place of its name, in the formats of the platform, and with what decides the shaders of its materials in place of the key that asks for them."""
        options = {key: value for key, value in Frozen.thaw(profile).items() if key not in AppModels.CONVERSION}
        if "textures" in profile:
            textures = Frozen.thaw(app.section("textures")["profiles"][profile["textures"]])
            options["textures"] = {**textures, "formats": list(AssetProfiles.formats(textures, platform))}
        if options.pop(AppModels.SHADERS, False) and self.shaders.features.draws3d:
            options[AppModels.SHADERS] = self.shaders.graph_digest()
        return options

    def prepare(self, path: str, files: Mapping[str, Path], options: Mapping[str, object], target: Path) -> None:
        """Prepares a model from a folder that holds it with the files that it names at their package paths, since a tool extension may have written some of them and the app the others."""
        with tempfile.TemporaryDirectory(prefix="haylen-model-") as folder:
            for name, file in files.items():
                place = Path(folder) / name
                place.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(file, place)
            self.tool.prepare(Path(folder), PackageLayout.asset_path(path), target, options)
        for graph in sorted(target.parent.glob(f"*{AppShaders.GRAPH}")):
            self.shaders.compile_graph(graph, f' of the model "{path}"', path)
