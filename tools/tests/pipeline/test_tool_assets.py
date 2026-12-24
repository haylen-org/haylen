import re
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.host import Host
from haylen.model.resolved_product import ResolvedProduct
from haylen.pipeline.tool_assets import ToolAssets
from haylen.resolution.app_plugins import AppPlugins
from tests.support.fake_extension import FakeExtension
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(Host.system() == "windows", reason="Windows starts no script by the interpreter that its first line names, which the extension of the tests is.")
class ToolAssetsTest:
    """The importers and asset processors of tool extensions in the package of a product: the package carries what they wrote in place of their files, a second update of the same inputs runs nothing, and a changed or removed file runs again or leaves the package."""

    # An importer of `.tmx` files that writes a JSON map beside them, and an asset processor of `.txt` files that writes them in capitals.
    SCRIPT = """
import json, pathlib, sys
start = json.loads(sys.stdin.readline())
request = start["request"]
source = pathlib.Path(request["source"])
if source.read_text() == "damaged":
    print(json.dumps({"message": "failure", "text": "The file is damaged."}), flush=True)
elif start["kind"] == "importer":
    name = source.stem + ".json"
    (pathlib.Path(request["output"]) / name).write_text(json.dumps({"map": source.read_text()}))
    print(json.dumps({"message": "result", "result": {"files": [name]}}), flush=True)
else:
    pathlib.Path(request["output"]).write_text(source.read_text().upper())
    print(json.dumps({"message": "result", "result": {}}), flush=True)
"""

    def test_the_package_carries_what_the_extensions_wrote_and_runs_them_again_only_on_a_change(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"maps": {}, "words": {}}})
        FakeExtension.add(fixture, app, "maps", {"kinds": ["importer"], "files": [".tmx"]}, ToolAssetsTest.SCRIPT)
        FakeExtension.add(fixture, app, "words", {"kinds": ["assetProcessor"], "files": [".txt"]}, ToolAssetsTest.SCRIPT)
        (app / "content" / "maps").mkdir()
        (app / "content" / "maps" / "island.tmx").write_text("island", encoding="utf-8")
        (app / "content" / "hello.txt").write_text("hello", encoding="utf-8")
        product = fixture.resolve(app)
        assets = ToolAssets(fixture.context, product)

        assert sorted(assets.update(product.package)) == ["content/hello.txt", "content/maps/island.tmx"]
        files = product.package.files()
        assert "content/maps/island.tmx" not in files
        assert files["content/maps/island.json"].read_text(encoding="utf-8") == '{"map": "island"}'
        assert files["content/hello.txt"].read_text(encoding="utf-8") == "HELLO"
        assert assets.update(product.package) == []

        (app / "content" / "hello.txt").write_text("again", encoding="utf-8")
        (app / "content" / "maps" / "island.tmx").unlink()
        assert assets.update(product.package) == ["content/hello.txt"]
        files = product.package.files()
        assert "content/maps/island.json" not in files
        assert files["content/hello.txt"].read_text(encoding="utf-8") == "AGAIN"

        # An app that no longer lists the plugins takes its files as they are.
        AppPlugins(fixture.context, app).remove("maps")
        AppPlugins(fixture.context, app).remove("words")
        product = fixture.resolve(app)
        ToolAssets(fixture.context, product).update(product.package)
        assert product.package.files()["content/hello.txt"].read_text(encoding="utf-8") == "again"

    def test_a_file_that_ran_before_one_that_failed_runs_again_once_it_is_what_it_was(self, tmp_path):
        app, assets, product = self.maps(tmp_path, {"a.tmx": "first", "b.tmx": "island"})
        assets.update(product.package)
        (app / "content" / "a.tmx").write_text("second", encoding="utf-8")
        (app / "content" / "b.tmx").write_text("damaged", encoding="utf-8")
        with pytest.raises(BuildError, match=re.escape("The file is damaged.")):
            assets.update(product.package)
        (app / "content" / "a.tmx").write_text("first", encoding="utf-8")
        (app / "content" / "b.tmx").write_text("island", encoding="utf-8")
        assets.update(product.package)
        assert product.package.files()["content/a.json"].read_text(encoding="utf-8") == '{"map": "first"}'

    def test_two_files_of_the_package_never_share_one_path(self, tmp_path):
        app, assets, product = self.maps(tmp_path, {"a.tmx": "first", "a.tsx": "second"})
        with pytest.raises(BuildError, match=re.escape("The files `content/a.tmx` and `content/a.tsx` both convert into `content/a.json`")):
            assets.update(product.package)
        (app / "content" / "a.tsx").rename(app / "content" / "a.json")
        with pytest.raises(BuildError, match=re.escape("The file `content/a.tmx` converts into `content/a.json`, which the app or a plugin holds as a file of its own.")):
            assets.update(product.package)
        (app / "content" / "a.json").unlink()
        assert assets.update(product.package) == ["content/a.tmx"]

    def maps(self, tmp_path, contents: dict[str, str]) -> tuple[Path, ToolAssets, ResolvedProduct]:
        """An app with the files of the contents and a plugin that imports its maps."""
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"maps": {}}})
        FakeExtension.add(fixture, app, "maps", {"kinds": ["importer"], "files": [".tmx", ".tsx"]}, ToolAssetsTest.SCRIPT)
        for name, text in contents.items():
            (app / "content" / name).write_text(text, encoding="utf-8")
        product = fixture.resolve(app)
        return app, ToolAssets(fixture.context, product), product

    # An asset processor that reads a file which the developer changes for a moment and then saves as it was before.
    PASSING = """
import json, pathlib, sys
request = json.loads(sys.stdin.readline())["request"]
source = pathlib.Path(request["source"])
before = source.read_text()
if not pathlib.Path(__file__).with_name("saved").exists():
    pathlib.Path(__file__).with_name("saved").touch()
    source.write_text("passing")
pathlib.Path(request["output"]).write_text(source.read_text().upper())
source.write_text(before)
print(json.dumps({"message": "result", "result": {}}), flush=True)
"""

    def test_a_file_that_changes_while_an_extension_reads_it_runs_again(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"words": {}}})
        FakeExtension.add(fixture, app, "words", {"kinds": ["assetProcessor"], "files": [".txt"]}, ToolAssetsTest.PASSING)
        (app / "content" / "hello.txt").write_text("hello", encoding="utf-8")
        product = fixture.resolve(app)
        assets = ToolAssets(fixture.context, product)
        assets.update(product.package)
        assert product.package.files()["content/hello.txt"].read_text(encoding="utf-8") == "PASSING"
        assert assets.update(product.package) == ["content/hello.txt"]
        assert product.package.files()["content/hello.txt"].read_text(encoding="utf-8") == "HELLO"
