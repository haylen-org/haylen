import json
import sys
from pathlib import Path

import pytest

from haylen.content.model_tool import ModelTool
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from tests.support.tooling_fixture import ToolingFixture


class PreparedAssetsFixture:
    """An app in a folder of its own with a model tool of the tests, which writes the options it received and the bytes of the image or the model as its result, records each run and refuses a file that holds "bad" as the real tool refuses a damaged one. A `.gltf` file that names buffers takes one beside it with their bytes, a model that holds "layers" keeps its first image and a model with the option of the shaders gets the material graph of its first material. The sounds that a `.gltf` file names lie beside it as in the app, as the real tool reads them."""

    TOOL = """
import json, pathlib, sys, urllib.parse

command, *arguments = sys.argv[1:]
given = {name: arguments[arguments.index(name) + 1] for name in ("--input", "--app", "--model", "--output") if name in arguments}
taken = {part for pair in given.items() for part in pair}
options = [part for part in arguments if part not in taken]
image = command == "texture"
source = pathlib.Path(given["--input"]) if image else pathlib.Path(given["--app"]) / "content" / given["--model"]
if not image and given["--model"].startswith("@"):
    plugin, asset = given["--model"][1:].split("/", 1)
    source = pathlib.Path(given["--app"]) / "plugins" / plugin / "content" / asset
output = pathlib.Path(given["--output"])
data = source.read_bytes()
with open(pathlib.Path(sys.argv[0]).with_name("runs.txt"), "a") as runs:
    runs.write(json.dumps([source.name if image else given["--model"], *options]) + "\\n")
if data == b"bad":
    sys.exit(f'Error: The file "{source if image else given["--model"]}" is damaged.')
output.write_bytes(" ".join(options).encode() + b" " + data)
if output.suffix == ".gltf":
    document = json.loads(data)
    for sound in document.get("extensions", {}).get("KHR_audio_emitter", {}).get("audio", []):
        (source.parent / sound["uri"]).read_bytes()
    buffers = [(source.parent / urllib.parse.unquote(buffer["uri"])).read_bytes() for buffer in document.get("buffers", [])]
    if buffers:
        output.with_name(output.name + ".bin").write_bytes(b"".join(buffers))
if "--procedural-shaders" in options:
    output.with_name(output.name + ".material-0.materialgraph").write_text("graph")
if b"layers" in data:
    print("Kept the image 0 as it is, since the engine reads its pixels.")
"""

    def __init__(self, folder: Path, monkeypatch: pytest.MonkeyPatch, manifest: dict[str, object]) -> None:
        self.tooling = ToolingFixture(folder)
        monkeypatch.setattr(Repository, "APPS", self.tooling.folder / "apps")
        self.runs = self.tooling.folder / "runs.txt"
        self.executable = self.tooling.folder / "haylen-model"
        self.write_tool("")
        self.app = self.tooling.app(manifest)
        self.assets = self.assets_with(ShaderFeatures(True, ()))

    def assets_with(self, features: ShaderFeatures) -> PreparedAssets:
        """Returns the preparation of the assets of the app with these features of 3D."""
        return PreparedAssets(self.tooling.context, ModelTool(self.tooling.context, self.executable), AppShaders(self.tooling.context, features))

    def write_tool(self, note: str) -> None:
        """Writes the model tool, whose note makes it another build of the same tool."""
        self.executable.write_text(f"#!{sys.executable}\n{PreparedAssetsFixture.TOOL}# {note}\n", encoding="utf-8")
        self.executable.chmod(0o755)

    def file(self, path: str, data: bytes = b"pixels") -> Path:
        """Writes an image, a model or a buffer into the content of the app."""
        file = self.app / "content" / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(data)
        return file

    def layout(self, platform: str | None = None, plugins: dict[str, Path] | None = None) -> PackageLayout:
        return PackageLayout.of_app(AppManifest.load(self.app, None), plugins or {}, platform=platform)

    def taken(self) -> list[list[str]]:
        """Returns the image or the model and the options of each run of the tool since the last call."""
        text = self.runs.read_text(encoding="utf-8") if self.runs.exists() else ""
        self.runs.unlink(missing_ok=True)
        return [json.loads(line) for line in text.splitlines()]
