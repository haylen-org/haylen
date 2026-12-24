import json
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from haylen.model.asset_profiles import AssetProfiles
from tests.support.tooling_fixture import ToolingFixture


class AssetProfilesTest:
    TEXTURES: ClassVar[dict[str, object]] = {
        "profiles": {"ui": {"formats": {"android": ["astc", "etc1s"], "ios": ["astc"]}, "quality": 0.8, "mipmaps": False, "colorSpace": "srgb"}},
        "rules": [{"match": "ui/**", "profile": "ui"}],
    }

    def test_reads_the_profiles_and_rules_of_textures_and_models(self, tmp_path):
        models = {"profiles": {"props": {"weld": True, "compress": "meshopt", "levels": [0.5, 0.25], "textures": "ui"}}, "rules": [{"match": "models/**", "profile": "props"}]}
        app = ToolingFixture(tmp_path).app({"textures": AssetProfilesTest.TEXTURES, "models": models, "xr": {"modes": ["immersiveVr"]}})

        manifest = AppManifest.load(app)

        assert manifest.section("models")["profiles"]["props"]["textures"] == "ui"

    def test_a_rule_without_a_profile_keeps_its_files_out_of_the_rules_after_it(self, tmp_path):
        rules = [{"match": "ui/cursors/*.png"}, *AssetProfilesTest.TEXTURES["rules"]]
        section = AppManifest.load(ToolingFixture(tmp_path).app({"textures": {**AssetProfilesTest.TEXTURES, "rules": rules}})).section("textures")

        assert AssetProfiles.of_asset(section, "ui/cursors/hand.png") is None
        assert AssetProfiles.of_asset(section, "skies/dawn.png") is None
        assert AssetProfiles.of_asset(section, "ui/shop/coin.png")["quality"] == 0.8

    def test_a_rule_matches_the_paths_that_the_engine_matches(self):
        cases = json.loads((Repository.ROOT / "engine" / "tests" / "data" / "path-patterns.json").read_text(encoding="utf-8"))
        assert cases, "The engine test PathTest reads the same cases, so every rule of haylen.json matches alike."
        for case in cases:
            section = {**AssetProfilesTest.TEXTURES, "rules": [{"match": case["pattern"], "profile": "ui"}]}
            assert (AssetProfiles.of_asset(section, case["path"]) is not None) == case["matches"], case

    def test_names_the_profiles_whose_formats_differ_between_platforms(self):
        assert AssetProfiles.differing_formats(AssetProfilesTest.TEXTURES, ("android", "ios")) == ("ui",)
        assert AssetProfiles.differing_formats(AssetProfilesTest.TEXTURES, ("linux", "windows")) == ()
        assert AssetProfiles.differing_formats({}, ("android", "ios")) == ()

    def test_fails_for_a_rule_that_names_a_missing_profile(self, tmp_path):
        app = ToolingFixture(tmp_path).app({"textures": {"profiles": {}, "rules": [{"match": "ui/**", "profile": "ui"}]}})

        with pytest.raises(InvalidManifestError) as raised:
            AppManifest.load(app)

        assert 'Item 1 of "textures.rules"' in str(raised.value)
        assert 'names the profile "ui", which "textures.profiles" does not define' in str(raised.value)

    def test_fails_for_a_model_profile_that_names_no_texture_profile(self, tmp_path):
        app = ToolingFixture(tmp_path).app({"models": {"profiles": {"props": {"textures": "missing"}}}})

        with pytest.raises(InvalidManifestError) as raised:
            AppManifest.load(app)

        assert '"models.profiles.props.textures"' in str(raised.value)

    def test_the_schema_refuses_a_wrong_value_in_each_section_of_3d(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        for document, key in (
            ({"textures": {"profiles": {"ui": {"formats": {"ios": ["pvrtc"]}}}}}, "textures"),
            ({"xr": {"modes": ["flat"]}}, "xr"),
            ({"physics3d": {"gravity": [0, -9.81]}}, "physics3d"),
            ({"graphics3d": {"quality": "ultra"}}, "graphics3d"),
        ):
            app = fixture.app(document, key)
            with pytest.raises(InvalidManifestError) as raised:
                AppManifest.load(app)
            assert key in str(raised.value), key
