import json
import sys
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.content.gltf_references import GltfReferences
from haylen.content.prepared_assets import PreparedAssets
from haylen.core.errors.build_error import BuildError
from haylen.model.app_manifest import AppManifest
from haylen.model.shader_features import ShaderFeatures
from haylen.shaders.app_shaders import AppShaders
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.content.prepared_assets_fixture import PreparedAssetsFixture


@pytest.mark.skipif(sys.platform == "win32", reason="The model tool of the test is a script with a shebang.")
class AppModelsTest:
    """The glTF files of a package that the model tool prepares, each with the options of the first rule of `models` that matches it, in the form that it has."""

    MANIFEST: ClassVar[dict[str, object]] = {
        "textures": {"profiles": {"skins": {"formats": {"ios": ["astc", "none"]}, "quality": 0.75, "maxSize": 1024, "mipmaps": False}}},
        "models": {
            "profiles": {
                "props": {"weld": True, "optimize": True, "quantize": False, "compress": "meshopt", "levels": [0.5, 0.25], "stream": True, "textures": "skins"},
                "people": {
                    "tangents": True,
                    "lightmapUvs": {"resolution": 2048, "density": 16},
                    "animation": {
                        "clips": [{"name": "walk", "start": 0, "end": 1.5}, {"name": "run", "start": 1.5, "end": 2}],
                        "sampleRate": 30,
                        "maxError": 0.001,
                        "quantize": True,
                        "rootMotion": False,
                        "tracks": ["rotation", "translation"],
                    },
                },
                "plain": {},
            },
            "rules": [
                {"match": "models/raw/**"},
                {"match": "models/people/**", "profile": "people"},
                {"match": "models/**", "profile": "props"},
                {"match": "@kit/**", "profile": "plain"},
            ],
        },
    }
    PROPS = ("--weld", "--optimize", "--stream", "--compress", "meshopt", "--levels", "0.5,0.25")

    @staticmethod
    def gltf(*buffers: str, images: tuple[str, ...] = ()) -> bytes:
        return json.dumps({"asset": {"version": "2.0"}, "buffers": [{"uri": uri} for uri in buffers], "images": [{"uri": uri} for uri in images]}).encode()

    @staticmethod
    def cloud(points: int, *extensions: str) -> bytes:
        primitive = {"mode": 0, "attributes": {"POSITION": 0}, "extensions": {name: {} for name in extensions}}
        return json.dumps({"asset": {"version": "2.0"}, "accessors": [{"count": points}], "meshes": [{"primitives": [primitive]}]}).encode()

    @staticmethod
    def mesh(triangles: int) -> bytes:
        """A mesh of two parts that draw this many triangles together."""
        primitives = [{"attributes": {"POSITION": 0}, "indices": 1}, {"attributes": {"POSITION": 0}, "indices": 2, "mode": 5}]
        return json.dumps({"asset": {"version": "2.0"}, "accessors": [{"count": 99}, {"count": triangles * 3 - 30}, {"count": 12}], "meshes": [{"primitives": primitives}]}).encode()

    def test_the_first_rule_that_matches_gives_a_model_its_profile(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppModelsTest.MANIFEST)
        plugin = fixture.tooling.plugin(fixture.app, "kit", {})
        (plugin / "content").mkdir()
        (plugin / "content" / "buoy.glb").write_bytes(b"buoy")
        for path in ("models/people/ana.glb", "models/raw/scan.glb", "models/ship.glb", "scenes/dock.glb"):
            fixture.file(path, b"model")

        layout = fixture.layout("ios", {"kit": plugin})
        assert fixture.assets.update(layout) == ["content/models/people/ana.glb", "content/models/ship.glb", "plugins/kit/content/buoy.glb"]
        assert fixture.taken() == [
            [
                "models/people/ana.glb",
                *("--tangents", "--lightmap-uvs", "--lightmap-resolution", "2048", "--lightmap-density", "16"),
                *("--compress", "none", "--clips", "walk:0:1.5,run:1.5:2", "--tracks", "rotation,translation"),
                *("--in-place", "--sample-rate", "30", "--max-error", "0.001", "--quantize-clips"),
            ],
            ["models/ship.glb", *AppModelsTest.PROPS, "--texture-formats", "astc,none", "--texture-quality", "0.75", "--texture-max-size", "1024"],
            ["@kit/buoy.glb", "--compress", "none"],
        ]
        files = layout.files()
        assert files["content/models/raw/scan.glb"] == fixture.app / "content" / "models" / "raw" / "scan.glb"
        assert files["content/models/ship.glb"].read_bytes().endswith(b" model")
        assert (fixture.app / "content" / "models" / "ship.glb").read_bytes() == b"model"

    def test_the_images_inside_a_model_encode_in_the_formats_of_each_platform(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppModelsTest.MANIFEST)
        fixture.file("models/ship.glb", b"model")
        assert fixture.assets.update(fixture.layout("ios")) == ["content/models/ship.glb"]
        assert fixture.assets.update(fixture.layout("android")) == ["content/models/ship.glb"]
        assert fixture.assets.update(fixture.layout("windows")) == []
        assert [run[run.index("--texture-formats") + 1] for run in fixture.taken()] == ["astc,none", "uastc,none"]
        assert fixture.layout("windows").files()["content/models/ship.glb"].read_bytes() == fixture.layout("android").files()["content/models/ship.glb"].read_bytes()

    def test_a_gltf_file_takes_one_buffer_beside_it_in_place_of_its_own(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppModelsTest.MANIFEST)
        fixture.file("models/ship.gltf", AppModelsTest.gltf("hull%201.bin", "shared/mast.bin", images=("textures/paint.png",)))
        hull = fixture.file("models/hull 1.bin", b"hull")
        fixture.file("models/shared/mast.bin", b"mast")
        fixture.file("models/textures/paint.png")
        layout = fixture.layout("ios")
        before = PreparedAssets.source_stamp(layout)
        assert fixture.assets.update(layout) == ["content/models/ship.gltf"]
        assert sorted(path for path in layout.files() if path.startswith("content/")) == ["content/models/ship.gltf", "content/models/ship.gltf.bin", "content/models/textures/paint.png"]
        assert layout.files()["content/models/ship.gltf.bin"].read_bytes() == b"hullmast"
        assert fixture.assets.update(layout) == []

        hull.write_bytes(b"iron")
        assert PreparedAssets.source_stamp(layout) != before
        assert fixture.assets.update(layout) == ["content/models/ship.gltf"]
        assert layout.files()["content/models/ship.gltf.bin"].read_bytes() == b"ironmast"

        fixture.file("models/raw/boat.gltf", AppModelsTest.gltf("../shared/mast.bin"))
        assert fixture.assets.update(layout) == []
        assert layout.files()["content/models/shared/mast.bin"] == fixture.app / "content" / "models" / "shared" / "mast.bin"
        assert "content/models/hull 1.bin" not in layout.files()

    def test_a_variant_that_keeps_a_model_keeps_the_buffer_that_its_preparation_wrote(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppModelsTest.MANIFEST)
        for name in ("ship", "boat"):
            fixture.file(f"models/{name}.gltf", AppModelsTest.gltf(f"{name}.bin"))
            fixture.file(f"models/{name}.bin", b"hull")
        layout = fixture.layout("ios")
        fixture.assets.update(layout)
        variant = layout.variant(AppManifest.load(fixture.app, None), ["models/ship.gltf", "models/ship.bin"])
        assert [path for path in variant.files() if path.startswith("content/")] == ["content/models/ship.gltf", "content/models/ship.gltf.bin"]

    def test_a_buffer_that_another_file_of_the_app_takes_stops_the_build(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppModelsTest.MANIFEST)
        fixture.file("models/ship.gltf", AppModelsTest.gltf("ship.bin"))
        fixture.file("models/ship.bin", b"ship")
        other = fixture.file("models/ship.gltf.bin", b"other")
        with pytest.raises(BuildError, match=r"becomes the file `content/models/ship\.gltf\.bin` of the package, which .* takes too"):
            fixture.assets.update(fixture.layout())

        other.unlink()
        fixture.file("models/ship.gltf", AppModelsTest.gltf("ship.gltf.bin"))
        fixture.file("models/ship.gltf.bin", b"ship")
        layout = fixture.layout()
        assert fixture.assets.update(layout) == ["content/models/ship.gltf"]
        assert layout.files()["content/models/ship.gltf.bin"] == layout.prepared / "content" / "models" / "ship.gltf.bin"

    def test_a_model_shows_what_the_tool_kept_and_what_it_refuses(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppModelsTest.MANIFEST)
        fixture.file("models/car.glb", b"layers")
        fixture.file("models/ship.glb", b"bad")
        with pytest.raises(BuildError) as raised:
            fixture.assets.update(fixture.layout())
        assert raised.value.message == 'The file "models/ship.glb" is damaged.'
        assert "Kept the image 0 as it is, since the engine reads its pixels." in fixture.tooling.output.getvalue()

    def test_the_procedural_graphs_of_a_model_compile_beside_it_with_the_features_of_the_app(self, tmp_path, monkeypatch):
        compiled = []
        monkeypatch.setattr(ShaderCompiler, "identity", lambda context: b"compiler")
        monkeypatch.setattr(AppShaders, "compile", lambda shaders, graph, output, *rest: compiled.append(shaders.features.left_out) or output.write_bytes(graph.read_bytes()))
        models = {"profiles": {"rocks": {"proceduralShaders": True}}, "rules": [{"match": "models/**", "profile": "rocks"}]}
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {"models": models})
        fixture.file("models/rock.gltf", json.dumps({"asset": {"version": "2.0"}, "materials": [{}, {}]}).encode())
        layout = fixture.layout()

        assert fixture.assets.update(layout) == ["content/models/rock.gltf"]
        assert fixture.taken() == [["models/rock.gltf", "--procedural-shaders", "--compress", "none"]]
        assert layout.files()["content/models/rock.gltf.material-0.shader"].read_text(encoding="utf-8") == "graph"
        assert not [path for path in layout.files() if path.endswith(".materialgraph")]
        assert fixture.assets.update(layout) == []

        assert fixture.assets_with(ShaderFeatures(True, ("fog",))).update(layout) == ["content/models/rock.gltf"]
        assert compiled == [(), ("fog",)]
        assert fixture.taken()

        assert fixture.assets_with(ShaderFeatures(False, ())).update(layout) == ["content/models/rock.gltf"]
        assert fixture.taken() == [["models/rock.gltf", "--compress", "none"]]
        assert "content/models/rock.gltf.material-0.shader" not in layout.files()

    def test_a_large_cloud_of_points_gains_an_octree_unless_its_profile_or_its_rule_keeps_it(self, tmp_path, monkeypatch):
        profiles = {"all": {"octree": True}, "none": {"octree": False}, "scaled": {"scale": 2}}
        rules = [{"match": "raw/**"}, *({"match": f"{name}/**", "profile": name} for name in profiles)]
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {"models": {"profiles": profiles, "rules": rules}})
        clouds = {
            "large": AppModelsTest.cloud(100_001),
            "small": AppModelsTest.cloud(100_000),
            "splats": AppModelsTest.cloud(900_000, "KHR_gaussian_splatting"),
            "split": AppModelsTest.cloud(900_000, "HAYLEN_point_octree"),
            "damaged": b'{"meshes": [{"primitives": 3}]}',
        }
        for folder in ("", "raw/", "all/", "none/", "scaled/"):
            for name, cloud in clouds.items():
                fixture.file(f"{folder}{name}.gltf", cloud)

        fixture.assets.update(fixture.layout())
        assert {(run[0], *run[-2:]) for run in fixture.taken()} == {
            ("large.gltf", "--octree-above", "100000"),
            ("scaled/large.gltf", "--octree-above", "100000"),
            ("all/large.gltf", "--octree-above", "0"),
            ("all/small.gltf", "--octree-above", "0"),
        }

    def test_a_model_gains_levels_of_detail_unless_its_profile_or_its_rule_keeps_it(self, tmp_path, monkeypatch):
        profiles = {"on": {"levels": True}, "off": {"levels": False}, "shares": {"levels": [0.5]}, "welded": {"weld": True}, "scaled": {"scale": 2}}
        rules = [{"match": "raw/**"}, *({"match": f"{name}/**", "profile": name} for name in profiles)]
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {"models": {"profiles": profiles, "rules": rules}})
        for folder in ("", "raw/", *(f"{name}/" for name in profiles)):
            fixture.file(f"{folder}rock.gltf", AppModelsTest.mesh(400))
            fixture.file(f"{folder}pebble.gltf", AppModelsTest.mesh(399))

        layout = fixture.layout()
        fixture.assets.update(layout)
        automatic = ["--automatic-levels", "--compress", "none"]
        assert sorted(fixture.taken()) == [
            ["on/rock.gltf", *automatic],
            ["rock.gltf", *automatic],
            ["scaled/rock.gltf", *automatic],
            ["shares/pebble.gltf", "--compress", "none", "--levels", "0.5"],
            ["shares/rock.gltf", "--compress", "none", "--levels", "0.5"],
            ["welded/pebble.gltf", "--weld", "--compress", "none"],
            ["welded/rock.gltf", "--weld", *automatic],
        ]
        files = layout.files()
        assert files["content/rock.gltf"] == layout.prepared / "content" / "rock.gltf"
        assert files["content/pebble.gltf"] == fixture.app / "content" / "pebble.gltf"

        # An app that draws nothing in 3D prepares no model that asks for nothing.
        fixture.file("rock.gltf", AppModelsTest.mesh(500))
        fixture.assets_with(ShaderFeatures(False, ())).update(layout)
        assert not any(run[0] == "rock.gltf" or "--automatic-levels" in run for run in fixture.taken())

    def test_a_gltf_file_that_only_gains_levels_keeps_its_buffers_and_brings_what_it_names(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {})
        sounds = {"KHR_audio_emitter": {"audio": [{"uri": "../audio/rumble.ogg"}]}}
        document = {**json.loads(AppModelsTest.mesh(900)), "buffers": [{"uri": "rock.bin"}], "extensions": sounds}
        fixture.file("audio/rumble.ogg", b"sound")
        fixture.file("models/rock.gltf", json.dumps(document).encode())
        buffer = fixture.file("models/rock.bin", b"vertices")

        layout = fixture.layout()
        assert fixture.assets.update(layout) == ["content/models/rock.gltf"]
        assert layout.files()["content/models/rock.bin"] == buffer

    def test_reads_the_files_that_a_model_names_beside_it(self, tmp_path: Path):
        document = json.loads(AppModelsTest.gltf("data:application/octet-stream;base64,AAAA", "a.bin", "a.bin", "../b%20c.bin"))
        assert GltfReferences.paths(document, "content/models/ship.gltf", "buffers") == ("content/models/a.bin", "content/b c.bin")
        assert GltfReferences.paths({"images": [{"bufferView": 0}, 3]}, "content/ship.glb", "images") == ()

        text = json.dumps(document).encode()
        glb = tmp_path / "ship.glb"
        glb.write_bytes(GltfReferences.HEADER.pack(b"glTF", 2, 20 + len(text) + 8, len(text), 0x4E4F534A) + text + b"\0" * 8)
        assert GltfReferences.read(glb) == document
        glb.write_bytes(b"glTF")
        assert GltfReferences.read(glb) == {}
