import json
from pathlib import Path

from haylen.content.asset_ids import AssetIds
from haylen.core.repository import Repository
from haylen.model.package_layout import PackageLayout
from tests.support.tracked_files import TrackedFiles


class AssetIdsTest:
    """No id of an asset repeats in a package of the samples, the app with every plugin it lists, and every id follows the rule of ids and belongs to an asset, so the ids of a sample build as `haylen app run` joins them."""

    @staticmethod
    def package(manifest: Path) -> PackageLayout:
        """The package of a sample: its folder with the folders of the plugins that its `haylen.json` lists by a path or keeps in its folder `plugins`."""
        app = manifest.parent
        listed = json.loads(manifest.read_text(encoding="utf-8")).get("plugins", {})
        plugins = {identifier: (app / entry["path"]).resolve() if "path" in entry else app / "plugins" / identifier for identifier, entry in listed.items() if "git" not in entry}
        return PackageLayout.of(app, plugins, True)

    def test_no_package_of_the_samples_repeats_an_id(self):
        for name in TrackedFiles.names("samples/*/haylen.json", "samples/*/*/haylen.json"):
            AssetIds.collect(AssetIdsTest.package(Repository.ROOT / name))
