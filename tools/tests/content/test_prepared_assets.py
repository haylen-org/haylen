import json
import sys
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.content.model_tool import ModelTool
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.errors.build_error import BuildError
from haylen.model.prepared_record import PreparedRecord
from haylen.model.product_folders import ProductFolders
from tests.content.prepared_assets_fixture import PreparedAssetsFixture


@pytest.mark.skipif(sys.platform == "win32", reason="The model tool of the test is a script with a shebang.")
class PreparedAssetsTest:
    """The assets that the model tool prepares take the place of their sources in the package of a platform, and run again only when what they are made from changed."""

    MANIFEST: ClassVar[dict[str, object]] = {
        "textures": {
            "profiles": {"sprites": {"formats": {"ios": ["astc"]}}},
            "rules": [{"match": "ui/**", "profile": "sprites"}],
        }
    }

    @pytest.mark.parametrize("name", ["studio.exr", "studio.EXR"])
    def test_an_openexr_image_becomes_a_texture_beside_its_name_without_a_profile(self, tmp_path, monkeypatch, name):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {})
        fixture.file(f"skies/{name}", b"studio")
        layout = fixture.layout()

        assert fixture.assets.update(layout) == [f"content/skies/{name}"]
        assert fixture.taken() == [[name, "--formats", "none", "--mipmaps"]]
        assert layout.files()["content/skies/studio.ktx2"].read_bytes() == b"--formats none --mipmaps studio"
        assert f"content/skies/{name}" not in layout.files()
        assert not (fixture.app / "content" / "skies" / "studio.ktx2").exists()

    def test_an_asset_runs_again_only_when_it_its_profile_its_result_or_the_tool_changed(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, PreparedAssetsTest.MANIFEST)
        image = fixture.file("ui/panel.png", b"panel")
        layout = fixture.layout("ios")
        prepared = ProductFolders.prepared(fixture.app, "ios") / "content" / "ui" / "panel.png"
        assert fixture.assets.update(layout) == ["content/ui/panel.png"]
        assert layout.files()["content/ui/panel.png"] == prepared
        assert layout.to_disk("content/ui/panel.png") == prepared
        assert layout.to_package(prepared) == "content/ui/panel.png"
        assert fixture.assets.update(layout) == []

        image.write_bytes(b"night")
        assert fixture.assets.update(layout) == ["content/ui/panel.png"]
        assert prepared.read_bytes() == b"--formats astc night"

        prepared.write_bytes(b"other")
        assert fixture.assets.update(layout) == ["content/ui/panel.png"]
        assert prepared.read_bytes() == b"--formats astc night"

        fixture.write_tool("Another build.")
        assert fixture.assets.update(layout) == ["content/ui/panel.png"]

        manifest = json.loads((fixture.app / "haylen.json").read_text(encoding="utf-8"))
        manifest["textures"]["profiles"]["sprites"]["mipmaps"] = True
        (fixture.app / "haylen.json").write_text(json.dumps(manifest), encoding="utf-8")
        assert fixture.assets.update(fixture.layout("ios")) == ["content/ui/panel.png"]
        assert prepared.read_bytes() == b"--formats astc --mipmaps night"

    def test_an_asset_that_no_rule_names_any_more_reaches_the_package_as_it_is(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, PreparedAssetsTest.MANIFEST)
        image = fixture.file("ui/panel.png")
        fixture.assets.update(fixture.layout("ios"))

        manifest = json.loads((fixture.app / "haylen.json").read_text(encoding="utf-8"))
        manifest["textures"]["rules"] = []
        (fixture.app / "haylen.json").write_text(json.dumps(manifest), encoding="utf-8")
        layout = fixture.layout("ios")
        assert fixture.assets.update(layout) == []
        assert layout.files()["content/ui/panel.png"] == image
        assert json.loads(PreparedRecord.file(layout.prepared).read_text(encoding="utf-8")) == {}

    def test_platforms_with_the_same_formats_share_one_encoding(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, PreparedAssetsTest.MANIFEST)
        fixture.file("ui/panel.png")
        assert fixture.assets.update(fixture.layout("android")) == ["content/ui/panel.png"]
        assert fixture.assets.update(fixture.layout("windows")) == []
        assert fixture.assets.update(fixture.layout("ios")) == ["content/ui/panel.png"]
        assert [run[2] for run in fixture.taken()] == ["uastc,none", "astc"]
        for platform, formats in {"android": b"uastc,none", "windows": b"uastc,none", "ios": b"astc"}.items():
            assert fixture.layout(platform).files()["content/ui/panel.png"].read_bytes() == b"--formats " + formats + b" pixels"

    def test_an_image_that_the_tool_refuses_stops_the_build_and_keeps_the_assets_before_it(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, PreparedAssetsTest.MANIFEST)
        fixture.file("ui/frame.png")
        broken = fixture.file("ui/panel.png", b"bad")
        with pytest.raises(BuildError) as raised:
            fixture.assets.update(fixture.layout("ios"))
        assert raised.value.message == f'The file "{broken.resolve()}" is damaged.'

        broken.write_bytes(b"panel")
        assert fixture.assets.update(fixture.layout("ios")) == ["content/ui/panel.png"]

    @staticmethod
    def encode_passing(tool: ModelTool, image: Path, texture: Path, *, formats: list[str], profile: dict[str, object]) -> None:
        """Encodes an image that the developer changes for a moment while the tool reads it and then saves as it was before."""
        before = image.read_bytes()
        image.write_bytes(b"passing")
        texture.write_bytes(image.read_bytes())
        image.write_bytes(before)

    def test_an_image_that_changes_while_the_tool_reads_it_encodes_again(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, PreparedAssetsTest.MANIFEST)
        fixture.file("ui/panel.png", b"panel")
        layout = fixture.layout("ios")
        with monkeypatch.context() as patched:
            patched.setattr(ModelTool, "texture", PreparedAssetsTest.encode_passing)
            fixture.assets.update(layout)
        assert layout.files()["content/ui/panel.png"].read_bytes() == b"passing"

        assert fixture.assets.update(layout) == ["content/ui/panel.png"]
        assert layout.files()["content/ui/panel.png"].read_bytes().endswith(b" panel")
        assert fixture.assets.update(layout) == []

    def test_a_texture_that_would_replace_another_file_stops_the_build(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {})
        fixture.file("skies/studio.exr")
        fixture.file("skies/studio.ktx2")
        with pytest.raises(BuildError, match=r"becomes the file `content/skies/studio\.ktx2` of the package, which .* takes too"):
            fixture.assets.update(fixture.layout())

    def test_the_digest_of_the_sources_follows_the_images_and_the_manifest(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, PreparedAssetsTest.MANIFEST)
        layout = fixture.layout("ios")
        before = PreparedAssets.source_stamp(layout)
        fixture.file("ui/panel.png")
        changed = PreparedAssets.source_stamp(layout)
        assert changed != before
        fixture.assets.update(layout)
        assert PreparedAssets.source_stamp(layout) == changed
