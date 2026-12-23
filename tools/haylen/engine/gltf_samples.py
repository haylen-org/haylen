import json
from collections.abc import Mapping
from dataclasses import dataclass
from pathlib import Path

from haylen.content.gltf_references import GltfReferences
from haylen.content.model_conversion import ModelConversion
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.download import Download


class GltfSamples:
    """The official sample models of glTF at a pinned commit, which the proof of glTF loads, draws, prepares and writes again. The archive of the commit unpacks into `.tools/gltf-samples-<commit>/content`, so the folder of the samples is the folder of an app, and nothing of it ever enters the repository, since each model has a license of its own."""

    COMMIT = "6927e3f720516e33929f0361d564a2c075f4b3d2"
    SHA256 = "7a5da730b9cee39419542faea148812ab13560797ca1aa892a006b397e365690"
    URL = f"https://github.com/KhronosGroup/glTF-Sample-Assets/archive/{COMMIT}.zip"
    FOLDER = Repository.TOOLS / f"gltf-samples-{COMMIT[:12]}"
    # The folder of the models inside the archive, and the file there that names every model with its official image.
    MODELS = "Models"
    INDEX = "model-index.json"
    SUFFIXES = frozenset({".glb", ".gltf"})
    # The models that the engine refuses, each with its folder, the reason and a part of the sentence of the engine, which the test program expects.
    REFUSED = Repository.ENGINE / "tests" / "data" / "gltf" / "refused-samples.json"

    @dataclass(frozen=True)
    class Model:
        """One model of the samples, with the asset paths of its glTF files, one for each variant, in the order in which the tests draw them."""

        label: str
        screenshot: Path
        files: tuple[str, ...]

    def __init__(self, folder: Path) -> None:
        self.folder = folder

    @staticmethod
    def download(context: ToolingContext) -> GltfSamples:
        """The samples, which the first call downloads."""
        samples = GltfSamples(GltfSamples.FOLDER)
        if not samples.index.is_file():
            Download.archive(GltfSamples.URL, GltfSamples.SHA256, samples.content, samples.index, f"glTF-Sample-Assets-{GltfSamples.COMMIT}", context.terminal, runnable=False)
        return samples

    @property
    def content(self) -> Path:
        return self.folder / "content"

    @property
    def index(self) -> Path:
        return self.content / GltfSamples.MODELS / GltfSamples.INDEX

    def models(self) -> list[GltfSamples.Model]:
        entries = json.loads(self.index.read_text(encoding="utf-8"))
        return [self.model(entry) for entry in sorted(entries, key=lambda entry: entry["name"])]

    def model(self, entry: Mapping[str, object]) -> GltfSamples.Model:
        folder = self.content / GltfSamples.MODELS / entry["name"]
        # The index leaves some files out, so the files come from the folders of the variants.
        files = (file for file in folder.glob("*/*") if file.suffix in GltfSamples.SUFFIXES)
        return GltfSamples.Model(entry["label"], folder / entry["screenshot"], tuple(sorted(file.relative_to(self.content).as_posix() for file in files)))

    @staticmethod
    def is_refused(file: str) -> bool:
        """Whether the engine refuses the file, as the list of the refused models says."""
        return any(file.startswith(entry["folder"]) for entry in json.loads(GltfSamples.REFUSED.read_text(encoding="utf-8")))

    def is_archived(self, file: str) -> bool:
        """Whether a file requires the extension that glTF archived, so the engine refuses it and Blender converts it for an app."""
        return ModelConversion.requires_archived(GltfReferences.read(self.content / file))
