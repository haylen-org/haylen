import json

import pytest

from haylen.content.asset_ids import AssetIds
from haylen.core.errors.invalid_asset_id_error import InvalidAssetIdError
from haylen.core.repository import Repository
from haylen.model.package_layout import PackageLayout
from haylen.model.product_folders import ProductFolders
from tests.support.tooling_fixture import ToolingFixture


class AssetIdsTest:
    """The files `<asset>.id` of an app and of its plugins join into the index of the ids that the package carries in place of them, which names the file that the package carries and refuses what no app could load by its id."""

    @staticmethod
    def write(folder, path: str, content: bytes, identifier: str) -> None:
        asset = folder / "content" / path
        asset.parent.mkdir(parents=True, exist_ok=True)
        asset.write_bytes(content)
        asset.with_name(f"{asset.name}.id").write_text(f"{identifier}\n", encoding="utf-8")

    def test_the_ids_of_the_app_and_its_plugins_join_into_the_index_that_the_package_carries(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "APPS", fixture.folder / "apps")
        app = fixture.app({})
        plugin = fixture.plugin(app, "kit", {})
        AssetIdsTest.write(app, "units/tank.png", b"tank", "tank")
        AssetIdsTest.write(app, "skies/studio.exr", b"studio", "studio-sky")
        AssetIdsTest.write(plugin, "glow.png", b"glow", "kit.glow")
        package = PackageLayout.of(app, {"kit": plugin}, True)
        index = ProductFolders.imported(app) / PackageLayout.ASSET_IDS

        assert AssetIds.update(package)
        assert json.loads(index.read_text(encoding="utf-8")) == {"ids": {"kit.glow": "@kit/glow.png", "studio-sky": "skies/studio.ktx2", "tank": "units/tank.png"}}
        assert not AssetIds.update(package)

        files = package.files()
        assert files[PackageLayout.ASSET_IDS] == index
        assert "content/units/tank.png" in files
        assert not any(path.endswith(PackageLayout.ID_SUFFIX) for path in files)

        # A changed id moves the index, and a package whose last id left carries none.
        digest = AssetIds.source_stamp(package)
        (app / "content" / "units" / "tank.png.id").write_text("heavy-tank\n", encoding="utf-8")
        assert AssetIds.source_stamp(package) != digest
        assert AssetIds.update(package)
        assert json.loads(index.read_text(encoding="utf-8"))["ids"]["heavy-tank"] == "units/tank.png"
        for path in [app / "content" / "units" / "tank.png.id", app / "content" / "skies" / "studio.exr.id", plugin / "content" / "glow.png.id"]:
            path.unlink()
        assert AssetIds.update(package)
        assert not index.exists()

    def test_the_asset_of_an_id_that_came_first_moves_the_stamp(self, tmp_path):
        app = ToolingFixture(tmp_path).app({})
        package = PackageLayout.of(app, {}, True)
        (app / "content" / "tank.png.id").write_text("tank\n", encoding="utf-8")
        stamp = AssetIds.source_stamp(package)
        with pytest.raises(InvalidAssetIdError, match="which does not exist"):
            AssetIds.update(package)
        (app / "content" / "tank.png").write_bytes(b"tank")
        assert AssetIds.source_stamp(package) != stamp

    @pytest.mark.parametrize(
        ("files", "message"),
        [
            ({"a.png": "1 tank"}, 'holds "1 tank", which is no id of an asset'),
            ({"a.png": "-tank"}, 'holds "-tank", which is no id of an asset'),
            ({"a.png": "tank", "b.png": "tank"}, 'give two assets the id "tank"'),
        ],
    )
    def test_an_id_that_breaks_the_rule_or_repeats_stops_with_its_files(self, tmp_path, monkeypatch, files, message):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "APPS", fixture.folder / "apps")
        app = fixture.app({})
        for path, identifier in files.items():
            AssetIdsTest.write(app, path, b"image", identifier)

        with pytest.raises(InvalidAssetIdError, match=message):
            AssetIds.update(PackageLayout.of(app, {}, True))

    def test_an_id_without_its_asset_or_for_a_converted_file_stops(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        monkeypatch.setattr(Repository, "APPS", fixture.folder / "apps")
        app = fixture.app({})
        (app / "content" / "gone.png.id").write_text("gone\n", encoding="utf-8")

        with pytest.raises(InvalidAssetIdError, match=r"gives an id to `.*gone\.png`, which does not exist"):
            AssetIds.update(PackageLayout.of(app, {}, True))

        (app / "content" / "gone.png.id").unlink()
        AssetIdsTest.write(app, "maps/level.tmx", b"map", "level")
        package = PackageLayout(app, {}, True, app / PackageLayout.MANIFEST, converted=frozenset({".tmx"}))
        with pytest.raises(InvalidAssetIdError, match="gives an id to a file that a tool extension converts"):
            AssetIds.update(package)
