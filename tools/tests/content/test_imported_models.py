import functools
import json
import sys
from collections.abc import Callable
from pathlib import Path

import pytest

from haylen.content.asset_ids import AssetIds
from haylen.content.imported_models import ImportedModels
from haylen.content.model_conversion import ModelConversion
from haylen.content.model_tool import ModelTool
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.package_layout import PackageLayout
from haylen.model.prepared_record import PreparedRecord
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from haylen.toolchains.blender import Blender
from tests.support.fake_blender import FakeBlender
from tests.support.tooling_fixture import ToolingFixture


@pytest.mark.skipif(sys.platform == "win32", reason="The Blender of the test is a script with a shebang.")
class ImportedModelsTest:
    """The build of an app converts the models of other formats than glTF into GLB files, which the package carries in place of them, only when what they are made from changed."""

    @pytest.fixture(autouse=True)
    def app(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Repository, "APPS", tmp_path / "apps")
        monkeypatch.setattr(Blender, "MACOS", tmp_path / "missing" / "Blender")
        self.tooling = ToolingFixture(tmp_path)
        self.blender = FakeBlender(tmp_path)
        self.tooling.context.environment["HAYLEN_BLENDER"] = str(self.blender.path)
        self.folder = self.tooling.app({})

    def manifest(self, document: dict[str, object]) -> None:
        self.folder = self.tooling.app(document)

    def file(self, path: str, text: str = "model") -> Path:
        file = self.folder / "content" / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")
        return file

    def layout(self, plugins: dict[str, Path] | None = None, loaded: frozenset[str] = frozenset(), converted: frozenset[str] = frozenset()) -> PackageLayout:
        return PackageLayout.of_app(AppManifest.load(self.folder, None), plugins or {}, loaded=loaded, converted=converted)

    def update(self, layout: PackageLayout) -> list[str]:
        return ImportedModels(self.tooling.context).update(layout)

    @staticmethod
    def saved_meanwhile(conversion: ModelConversion, convert: Callable[..., list[Path]], model: Path, *arguments: object, saved: str) -> list[Path]:
        """A conversion while whose Blender runs the developer saves a file beside the model, or the model itself, as it was."""
        named = convert(conversion, model, *arguments)
        file = model.with_name(saved)
        text = file.read_text(encoding="utf-8")
        file.write_text("moved", encoding="utf-8")
        file.write_text(text, encoding="utf-8")
        return named

    def test_the_package_carries_the_glb_file_of_a_model_of_the_app_and_of_a_plugin_in_place_of_it(self):
        plugin = self.tooling.plugin(self.folder, "kit", {})
        (plugin / "content").mkdir()
        (plugin / "content" / "buoy.stl").write_text("buoy", encoding="utf-8")
        self.file("models/ship.FBX", "ship")
        self.file("models/crate.glb", "crate")
        layout = self.layout({"kit": plugin})

        assert self.update(layout) == ["content/models/ship.FBX", "plugins/kit/content/buoy.stl"]
        assert self.blender.taken() == [["import", "ship.FBX", "1.0"], ["import", "buoy.stl", "1.0"]]

        files = layout.files()
        assert [path for path in files if path not in ("haylen.json", "source/main.lua", "plugins/kit/plugin.json", "plugins/kit/source/init.lua")] == [
            "content/models/crate.glb",
            "content/models/ship.glb",
            "plugins/kit/content/buoy.glb",
        ]
        document = FakeBlender.document(files["content/models/ship.glb"])
        assert document["nodes"] == [{"name": "ship"}]
        assert document["extensions"]["KHR_xmp_json_ld"]["packets"][0]["dc:source"] == "models/ship.FBX"
        assert layout.to_disk("content/models/ship.glb") == files["content/models/ship.glb"]
        assert not (self.folder / "content" / "models" / "ship.glb").exists()

        # Another build profile of the app without the plugin shares the cache and carries nothing of the plugin.
        assert "plugins/kit/content/buoy.glb" not in self.layout().files()
        assert self.update(self.layout()) == []
        assert self.update(layout) == []

    def test_a_model_converts_again_only_when_it_what_it_reads_its_scale_or_blender_changed(self):
        source = self.file("rock.obj", "rock\nnames rock.mtl\nnames paint.png")
        material = self.file("rock.mtl", "gray")
        layout = self.layout()
        stamp = ImportedModels.source_stamp(layout)
        assert self.update(layout) == ["content/rock.obj"]
        assert "paint.png, which does not exist, so its GLB file lacks it." in self.tooling.output.getvalue()
        assert self.update(layout) == []
        assert "content/rock.mtl" not in layout.files()

        material.write_text("stone", encoding="utf-8")
        assert ImportedModels.source_stamp(layout) != stamp
        assert self.update(layout) == ["content/rock.obj"]
        self.file("paint.png", "paint")
        assert self.update(layout) == ["content/rock.obj"]
        source.write_text("larger rock", encoding="utf-8")
        assert self.update(layout) == ["content/rock.obj"]
        self.blender.write("Another version.")
        assert self.update(layout) == ["content/rock.obj"]
        (layout.imported / "content" / "rock.glb").write_bytes(b"other")
        assert self.update(layout) == ["content/rock.obj"]

        self.blender.taken()
        self.manifest({"models": {"profiles": {"centimeters": {"scale": 0.01}}, "rules": [{"match": "**/*.obj", "profile": "centimeters"}]}})
        assert self.update(self.layout()) == ["content/rock.obj"]
        assert self.blender.taken() == [["import", "rock.obj", "0.01"]]

    def test_the_glb_file_of_a_model_that_went_away_leaves_the_package(self):
        source = self.file("rock.obj", "rock\nnames rock.mtl")
        self.file("rock.mtl", "gray")
        layout = self.layout()
        self.update(layout)
        source.unlink()

        assert "content/rock.glb" not in layout.files()
        assert self.update(layout) == []
        assert not (layout.imported / "content" / "rock.glb").exists()
        assert PreparedRecord.read(PreparedRecord.file(layout.imported)) == {}
        assert "content/rock.mtl" in layout.files()

    @pytest.mark.parametrize("saved", ["rock.obj", "rock.mtl"])
    def test_a_model_converts_again_when_it_or_a_file_it_names_was_saved_while_blender_read_it(self, monkeypatch, saved):
        self.file("rock.obj", "rock\nnames rock.mtl")
        self.file("rock.mtl", "gray")
        monkeypatch.setattr(ModelConversion, "convert", functools.partialmethod(ImportedModelsTest.saved_meanwhile, ModelConversion.convert, saved=saved))
        assert self.update(self.layout()) == ["content/rock.obj"]
        monkeypatch.undo()
        monkeypatch.setattr(Repository, "APPS", self.tooling.folder / "apps")
        assert self.update(self.layout()) == ["content/rock.obj"]
        assert self.update(self.layout()) == []

    def test_a_format_that_a_plugin_loads_or_converts_and_a_profile_that_keeps_a_model_reach_the_package_as_they_are(self):
        self.manifest({"models": {"profiles": {"raw": {"convert": False}}, "rules": [{"match": "scans/**", "profile": "raw"}]}})
        for path in ("ship.fbx", "scans/cave.ply", "level.usda", "rock.stl"):
            self.file(path)
        layout = self.layout(loaded=frozenset({".fbx"}), converted=frozenset({".usda"}))

        assert self.update(layout) == ["content/rock.stl"]
        files = layout.files()
        assert {"content/ship.fbx", "content/scans/cave.ply", "content/rock.glb"} <= files.keys()
        assert not {"content/ship.glb", "content/scans/cave.glb", "content/level.usda", "content/rock.stl"} & files.keys()

        # A build profile without the plugin converts the model that the plugin loaded, and the profile with it still carries the model alone.
        assert self.update(self.layout(converted=frozenset({".usda"}))) == ["content/ship.fbx"]
        assert "content/ship.glb" not in layout.files()
        assert self.update(layout) == []

    def test_a_gltf_file_that_requires_the_archived_extension_converts_with_its_buffers_and_its_metadata(self):
        archived = "KHR_materials_pbrSpecularGlossiness"
        old = {
            "asset": {"version": "2.0", "copyright": "CC0", "extras": {"source": "https://example.com/old", "author": "Ana"}},
            "extensionsUsed": [archived],
            "extensionsRequired": [archived],
            "buffers": [{"uri": "old.bin"}, {"uri": "shared.bin"}],
        }
        fallback = {"asset": {"version": "2.0"}, "extensionsUsed": [archived], "buffers": [{"uri": "shared.bin"}]}
        self.file("old.gltf", json.dumps(old))
        self.file("fallback.gltf", json.dumps(fallback))
        self.file("old.bin")
        self.file("shared.bin")
        FakeBlender.glb(self.folder / "content" / "older.glb", {**old, "buffers": []})
        layout = self.layout()

        assert self.update(layout) == ["content/old.gltf", "content/older.glb"]
        files = layout.files()
        assert {path for path in files if path.startswith("content/")} == {"content/fallback.gltf", "content/shared.bin", "content/old.glb", "content/older.glb"}
        assert files["content/older.glb"] == layout.imported / "content" / "older.glb"
        packet = FakeBlender.document(files["content/old.glb"])["extensions"]["KHR_xmp_json_ld"]["packets"][0]
        assert (packet["dc:source"], packet["dc:rights"]["rdf:_1"]["@value"], packet["dc:creator"]) == ("https://example.com/old", "CC0", {"@list": ["Ana"]})
        assert self.update(layout) == []

    def test_two_files_that_take_one_path_of_the_package_stop_the_build_with_both(self):
        self.file("ship.fbx")
        self.file("ship.glb")
        with pytest.raises(BuildError, match=r"ship\.fbx` becomes the file `content/ship\.glb` of the package, which `.*ship\.glb` takes too\."):
            self.update(self.layout())
        (self.folder / "content" / "ship.glb").unlink()
        self.file("ship.obj")
        with pytest.raises(BuildError, match=r"ship\.obj` becomes the file `content/ship\.glb` of the package, which `.*ship\.fbx` takes too\."):
            self.update(self.layout())

    def test_a_model_that_does_not_convert_and_a_machine_without_blender_stop_the_build_with_what_to_do(self):
        self.file("ship.fbx", "bad")
        with pytest.raises(BuildError, match=r"ship\.fbx` was not converted\. Blender says: The file holds no faces\."):
            self.update(self.layout())

        self.tooling.context.environment.clear()
        self.tooling.context.environment["PATH"] = ""
        with pytest.raises(
            MissingToolchainError, match=r"ship\.fbx` needs Blender, which converts models of other formats than glTF, and this machine has none\. Install Blender .* Or export the model as glTF\."
        ):
            self.update(self.layout())
        (self.folder / "content" / "ship.fbx").unlink()
        self.file("ship.glb")
        assert self.update(self.layout()) == []

    def test_the_profile_and_the_id_of_the_saved_file_follow_the_glb_file(self, monkeypatch):
        taken: list[tuple[str, dict[str, object]]] = []
        monkeypatch.setattr(ModelTool, "prepare", lambda tool, folder, model, output, profile: taken.append((model, dict(profile))) or output.write_bytes(b"prepared"))
        self.manifest(
            {
                "models": {
                    "profiles": {"props": {"scale": 0.01, "weld": True}, "sizes": {"scale": 0.1}},
                    "rules": [{"match": "props/*.obj", "profile": "props"}, {"match": "**/*.stl", "profile": "sizes"}],
                }
            }
        )
        self.file("props/crate.obj")
        self.file("props/part.stl")
        (self.folder / "content" / "props" / "crate.obj.id").write_text("crate\n", encoding="utf-8")
        layout = self.layout()
        tool = self.tooling.folder / "haylen-model"
        tool.write_bytes(b"tool")
        shaders = AppShaders(self.tooling.context, ShaderFeatures(True, ()))

        self.update(layout)
        assert PreparedAssets(self.tooling.context, ModelTool(self.tooling.context, tool), shaders).update(layout) == ["content/props/crate.glb"]
        assert taken == [("props/crate.glb", {"weld": True})]
        assert layout.files()["content/props/crate.glb"].read_bytes() == b"prepared"
        assert AssetIds.update(layout)
        assert json.loads(layout.files()[PackageLayout.ASSET_IDS].read_text(encoding="utf-8")) == {"ids": {"crate": "props/crate.glb"}}
