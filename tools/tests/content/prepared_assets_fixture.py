import json
import sys
from pathlib import Path

import pytest

from haylen.content.model_tool import ModelTool
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from tests.support.tooling_fixture import ToolingFixture


class PreparedAssetsFixture:
    """An app in a folder of its own with a model tool of the tests, which writes the options it received and the bytes of the image as its texture, records each run and refuses an image that holds "bad" as the real tool refuses a damaged one."""

    TOOL = (
        "import json, pathlib, sys\n"
        "arguments = sys.argv[1:]\n"
        "image = pathlib.Path(arguments[arguments.index('--input') + 1])\n"
        "output = pathlib.Path(arguments[arguments.index('--output') + 1])\n"
        "options = arguments[arguments.index('--formats'):]\n"
        "with open(pathlib.Path(sys.argv[0]).with_name('runs.txt'), 'a') as runs:\n"
        "    runs.write(json.dumps([image.name, *options]) + '\\n')\n"
        "if image.read_bytes() == b'bad':\n"
        "    sys.exit(f'Error: The image \"{image}\" is damaged.')\n"
        "output.write_bytes(' '.join(options).encode() + b' ' + image.read_bytes())\n"
    )

    def __init__(self, folder: Path, monkeypatch: pytest.MonkeyPatch, manifest: dict[str, object]) -> None:
        self.tooling = ToolingFixture(folder)
        monkeypatch.setattr(Repository, "APPS", self.tooling.folder / "apps")
        self.runs = self.tooling.folder / "runs.txt"
        self.executable = self.tooling.folder / "haylen-model"
        self.write_tool("")
        self.app = self.tooling.app(manifest)
        self.assets = PreparedAssets(self.tooling.context, ModelTool(self.tooling.context, self.executable))

    def write_tool(self, note: str) -> None:
        """Writes the model tool, whose note makes it another build of the same tool."""
        self.executable.write_text(f"#!{sys.executable}\n{PreparedAssetsFixture.TOOL}# {note}\n", encoding="utf-8")
        self.executable.chmod(0o755)

    def image(self, path: str, data: bytes = b"pixels") -> Path:
        """Writes an image into the content of the app."""
        file = self.app / "content" / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(data)
        return file

    def layout(self, platform: str | None = None, plugins: dict[str, Path] | None = None) -> PackageLayout:
        return PackageLayout.of_app(AppManifest.load(self.app, None), plugins or {}, platform=platform)

    def taken(self) -> list[list[str]]:
        """Returns the image and the options of each run of the tool since the last call."""
        text = self.runs.read_text(encoding="utf-8") if self.runs.exists() else ""
        self.runs.unlink(missing_ok=True)
        return [json.loads(line) for line in text.splitlines()]
