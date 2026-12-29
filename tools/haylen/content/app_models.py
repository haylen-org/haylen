import functools
import shutil
import tempfile
from collections.abc import Mapping
from pathlib import Path
from typing import ClassVar

from haylen.content.asset_task import AssetTask
from haylen.content.gltf_clouds import GltfClouds
from haylen.content.gltf_meshes import GltfMeshes
from haylen.content.gltf_references import GltfReferences
from haylen.content.model_tool import ModelTool
from haylen.core.file_suffix import FileSuffix
from haylen.core.frozen import Frozen
from haylen.model.app_manifest import AppManifest
from haylen.model.asset_profiles import AssetProfiles
from haylen.model.model_formats import ModelFormats
from haylen.model.package_layout import PackageLayout
from haylen.shaders.app_shaders import AppShaders


class AppModels:
    """The glTF files of the content of an app and of its plugins that the model tool prepares. A model takes the profile of the first rule of `models.rules` of `haylen.json` that matches its asset path, and keeps its package path and its form: a GLB file stays one file, and a `.gltf` file takes one buffer beside it in place of the buffers that it named, which leave the package unless another `.gltf` file of the package still reads them. The images beside a model stay where they are and take the profiles of `textures` by their own paths, while the profile of `textures` that the model names encodes the images inside it. The material graphs that the tool makes of the procedural graphs of a model compile beside it, as the graphs of the content do. A model that Blender converted from another format takes the profile of the file that the developer saved. A model without a profile, or whose profile only says how it converts, reaches the package as it is, unless it holds a large cloud of points, which gains an octree by itself, or a mesh with triangles enough to gain levels of detail, which the tool adds to the file and leaves the rest of it as it is. A rule without a profile keeps its models as they are."""

    # The files whose change prepares a model again: the models and the buffers beside them.
    PARTS = frozenset({*ModelFormats.GLTF, ".bin"})
    BUFFER = ".bin"
    # The keys of a profile that decide how Blender converts a model of another format, which the model tool does not read.
    CONVERSION = frozenset({"convert", "scale"})
    # The key of a profile that turns the procedural graphs of a model into surface shaders, which an app that draws nothing in 3D does without.
    SHADERS = "proceduralShaders"
    # The key of a profile that gives the clouds of points of a model an octree or leaves them as they are, and the count of points above which a cloud gains one without the key, since every view would otherwise draw all of them.
    OCTREE = "octree"
    LARGE_CLOUD = 100_000
    # The key of a profile that gives the meshes of a model levels of detail: a list of the shares of their triangles, or on and off for those that the tool finds by their geometry, which a model gains without the key. The fewest triangles of a mesh that may gain one spare a run of the tool for every small model, and the tool decides for the others.
    LEVELS = "levels"
    AUTOMATIC_LEVELS = "automaticLevels"
    FEWEST_TRIANGLES = 400
    # The profile of a model that no rule matches, which asks for nothing.
    UNMATCHED: ClassVar[dict[str, object]] = {"convert": True}

    def __init__(self, tool: ModelTool, shaders: AppShaders) -> None:
        self.tool = tool
        self.shaders = shaders

    @staticmethod
    def takes(path: str) -> bool:
        """Whether a file is a part of a model that a rule may name, by its package path."""
        return PackageLayout.asset_path(path) is not None and FileSuffix.of(path) in AppModels.PARTS

    def tasks(self, app: AppManifest, layout: PackageLayout) -> list[AssetTask]:
        """The models of the package that the model tool prepares for its platform."""
        section = app.section("models")
        files = layout.unprepared()
        models = {path: file for path, file in files.items() if ModelFormats.is_gltf(path) and AppModels.takes(path)}
        saved = {output: path for path, entry in layout.conversions().items() for output in entry["outputs"]}
        documents = {path: GltfReferences.read(file) for path, file in models.items()}
        found = {path: AssetProfiles.of_asset(section, PackageLayout.asset_path(saved.get(path, path)), AppModels.UNMATCHED) for path in models}
        profiles = {path: profile for path, profile in found.items() if profile is not None and self.prepares(profile, documents[path])}
        if not profiles:
            return []

        buffers = {path: GltfReferences.paths(document, path, "buffers") for path, document in documents.items()}
        shared = {buffer for path in models if path not in profiles for buffer in buffers[path]}
        tasks = []
        for path, profile in profiles.items():
            parts = {part: files[part] for part in GltfReferences.files(documents[path], path) if part in files}
            options = self.options(app, profile, documents[path], layout.platform)
            materials = documents[path].get("materials", []) if AppModels.SHADERS in options else []
            # A file that only gains levels keeps its buffers.
            rewritten = options.keys() != {AppModels.AUTOMATIC_LEVELS}
            tasks.append(
                AssetTask(
                    path,
                    models[path],
                    path,
                    options,
                    functools.partial(self.prepare, path, {path: models[path], **parts}, options),
                    parts=tuple(files[buffer] for buffer in buffers[path] if buffer in files),
                    companions=(
                        *([path + AppModels.BUFFER] if rewritten and FileSuffix.of(path) != ModelFormats.GLB else []),
                        *(f"{path}.material-{place}{suffix}" for place in range(len(materials)) for suffix in (".shader", AppShaders.GRAPH)),
                    ),
                    replaces=tuple(buffer for buffer in buffers[path] if rewritten and buffer in files and buffer not in shared),
                )
            )
        return tasks

    def prepares(self, profile: Mapping[str, object], document: Mapping[str, object]) -> bool:
        """Whether a profile asks the model tool for something, or the model holds a cloud of points that gains an octree or a mesh that may gain levels of detail. An empty profile writes the model again as it is."""
        asks = not profile or bool(profile.keys() - AppModels.CONVERSION - {AppModels.OCTREE, AppModels.LEVELS}) or isinstance(profile.get(AppModels.LEVELS), (list, tuple))
        return asks or AppModels.fewest_points(profile, document) is not None or self.gains_levels(profile, document)

    def gains_levels(self, profile: Mapping[str, object], document: Mapping[str, object]) -> bool:
        """Whether the model tool looks for the levels of detail of a model by its geometry, which an app that draws nothing in 3D does without."""
        return profile.get(AppModels.LEVELS, True) is True and self.shaders.features.draws3d and GltfMeshes.largest(document) >= AppModels.FEWEST_TRIANGLES

    @staticmethod
    def fewest_points(profile: Mapping[str, object], document: Mapping[str, object]) -> int | None:
        """The count of points above which the clouds of a model gain an octree, or none for a model whose clouds stay as they are."""
        asked = profile.get(AppModels.OCTREE)
        fewest = 0 if asked else AppModels.LARGE_CLOUD
        return fewest if asked is not False and GltfClouds.largest(document) > fewest else None

    def options(self, app: AppManifest, profile: Mapping[str, object], document: Mapping[str, object], platform: str | None) -> dict[str, object]:
        """The keys of a model profile with the texture profile that it names in place of its name, in the formats of the platform, with what decides the shaders of its materials in place of the key that asks for them, with the count of points above which its clouds gain an octree in place of the key of the octrees, and with whether the tool looks for its levels of detail."""
        options = {key: value for key, value in Frozen.thaw(profile).items() if key not in AppModels.CONVERSION}
        if "textures" in profile:
            textures = Frozen.thaw(app.section("textures")["profiles"][profile["textures"]])
            options["textures"] = {**textures, "formats": list(AssetProfiles.formats(textures, platform))}
        if options.pop(AppModels.SHADERS, False) and self.shaders.features.draws3d:
            options[AppModels.SHADERS] = self.shaders.graph_digest()
        if isinstance(options.get(AppModels.LEVELS), bool):
            options.pop(AppModels.LEVELS)
        if self.gains_levels(profile, document):
            options[AppModels.AUTOMATIC_LEVELS] = True
        options.pop(AppModels.OCTREE, None)
        fewest = AppModels.fewest_points(profile, document)
        if fewest is not None:
            options[AppModels.OCTREE] = fewest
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
