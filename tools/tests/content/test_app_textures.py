import json
import sys
from typing import ClassVar

import pytest

from haylen.content.app_textures import AppTextures
from haylen.model.asset_profiles import AssetProfiles
from tests.content.prepared_assets_fixture import PreparedAssetsFixture


@pytest.mark.skipif(sys.platform == "win32", reason="The model tool of the test is a script with a shebang.")
class AppTexturesTest:
    """The images of a package that the model tool encodes, each with the options of the first rule of `textures` that matches it and the formats of the platform."""

    MANIFEST: ClassVar[dict[str, object]] = {
        "splash": {"logo": "ui/splash.png"},
        "textures": {
            "profiles": {
                "sprites": {"formats": {"ios": ["astc", "none"], "web": ["etc1s"]}, "quality": 0.75, "mipmaps": True, "maxSize": 2048},
                "normals": {"normalMap": True, "mipmaps": False, "colorSpace": "linear"},
            },
            "rules": [
                {"match": "ui/icons/**"},
                {"match": "ui/**", "profile": "sprites"},
                {"match": "**/*-normal.png", "profile": "normals"},
                {"match": "@kit/**", "profile": "sprites"},
            ],
        },
    }

    def test_the_first_rule_that_matches_gives_an_image_its_profile(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, AppTexturesTest.MANIFEST)
        plugin = fixture.tooling.plugin(fixture.app, "kit", {})
        (plugin / "content").mkdir()
        (plugin / "content" / "glow.webp").write_bytes(b"glow")
        for path in ("ui/panel.PNG", "ui/icons/star.png", "ui/splash.png", "ui/layout.json", "stone-normal.png", "stone.png"):
            fixture.file(path)

        assert fixture.assets.update(fixture.layout("ios", {"kit": plugin})) == ["content/stone-normal.png", "content/ui/panel.PNG", "plugins/kit/content/glow.webp"]
        sprites = ["--quality", "0.75", "--max-size", "2048", "--mipmaps"]
        assert fixture.taken() == [
            ["stone-normal.png", "--formats", "uastc,none", "--color-space", "linear", "--normal-map"],
            ["panel.PNG", "--formats", "astc,none", *sprites],
            ["glow.webp", "--formats", "astc,none", *sprites],
        ]

    def test_the_light_of_a_model_stays_as_it_is_and_the_build_says_so_once(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {"textures": {"profiles": {"all": {}}, "rules": [{"match": "**", "profile": "all"}]}})
        document = {
            "materials": [{"extensions": {"HAYLEN_lightmap": {"lightMapTexture": {"index": 1, "texCoord": 1}, "range": 8}}}],
            "textures": [{"source": 2}, {"source": 1}],
            "images": [{"uri": "sky.png"}, {"uri": "house%20light.png"}, {"uri": "bricks.png"}, {"uri": "mirror.png"}],
            "nodes": [{"extensions": {"HAYLEN_reflection_probe": {"faces": [3, 3, 3, 3, 3, 3]}}}],
            "extensions": {"EXT_lights_image_based": {"lights": [{"specularImages": [[0, 0, 0, 0, 0, 0]]}]}},
        }
        for path in ("models/house light.png", "models/bricks.png", "models/mirror.png", "models/sky.png"):
            fixture.file(path)
        page = "content/models/house light.png"
        mirror = "content/models/mirror.png"
        sky = "content/models/sky.png"
        assert fixture.assets.update(fixture.layout("ios")) == ["content/models/bricks.png", page, mirror, sky]

        # The model starts to name the image and stops again while the app runs.
        model = fixture.file("models/house.gltf", json.dumps(document).encode())
        assert fixture.assets.update(fixture.layout("ios")) == []
        assert fixture.layout("ios").files()[page] == fixture.app / page
        assert fixture.layout("ios").files()[mirror] == fixture.app / mirror
        assert fixture.layout("ios").files()[sky] == fixture.app / sky
        fixture.assets.update(fixture.layout("ios"))
        assert fixture.tooling.output.getvalue().count("since it holds the light of a model") == 3
        model.unlink()
        assert fixture.assets.update(fixture.layout("ios")) == [page, mirror, sky]
        assert fixture.layout("ios").files()[page] != fixture.app / page

    def test_an_image_whose_pixels_a_model_reads_stays_as_it_is(self, tmp_path, monkeypatch):
        fixture = PreparedAssetsFixture(tmp_path, monkeypatch, {"textures": {"profiles": {"all": {}}, "rules": [{"match": "**", "profile": "all"}]}})
        document = {
            "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}}, "extensions": {"KHR_materials_clearcoat": {"clearcoatTexture": {"index": 1}}}}],
            "textures": [{"source": 0}, {"extensions": {"EXT_texture_webp": {"source": 1}}}, {"source": 2, "extensions": {"KHR_texture_video": {"source": 0}}}, {"source": 3}],
            "images": [{"uri": "paint.png"}, {"uri": "coat.webp"}, {"uri": "poster.png"}, {"uri": "noise.png"}],
            "extensions": {"KHR_texture_procedurals": {"procedurals": [{"nodes": [{"inputs": {"file": {"texture": 3}}}]}]}},
        }
        fixture.file("models/car.gltf", json.dumps(document).encode())
        images = {f"content/models/{name}": fixture.file(f"models/{name}") for name in ("coat.webp", "noise.png", "paint.png", "poster.png")}
        fixture.assets.update(fixture.layout("ios"))
        files = fixture.layout("ios").files()
        assert [path for path, source in images.items() if files[path] != source] == ["content/models/paint.png"]
        assert fixture.tooling.output.getvalue().count("since a model reads its pixels") == 3

    def test_a_texture_keeps_the_path_of_its_image_besides_the_suffix_of_openexr(self):
        assert AppTextures.output("content/ui/panel.png") == "content/ui/panel.png"
        assert AppTextures.output("content/skies/studio.exr") == "content/skies/studio.ktx2"
        assert AppTextures.takes("content/ui/panel.PNG")
        assert not AppTextures.takes("content/ui/layout.json")
        assert not AppTextures.takes("source/panel.png")

    def test_a_platform_without_formats_takes_the_ones_that_every_device_reads(self):
        profile = AppTexturesTest.MANIFEST["textures"]["profiles"]["sprites"]
        assert AssetProfiles.formats(profile, "web") == ("etc1s",)
        assert AssetProfiles.formats(profile, "android") == ("uastc", "none")
        assert AssetProfiles.formats(profile, None) == ("uastc", "none")
