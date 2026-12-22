import json
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.repository import Repository
from haylen.model.app_manifest import AppManifest
from tests.support.tooling_fixture import ToolingFixture


class BuildProfileTest:
    PROFILES: ClassVar[dict] = {
        "steam": {"plugins": {"store": {"parameters": {"appId": "480"}}}, "formats": ["steam"]},
        "direct": {"removePlugins": ["achievements"], "plugins": {"updater": {}}, "parameters": {"analytics": {"channel": "direct"}}, "formats": ["installer"]},
    }

    @staticmethod
    def app(tmp_path, profiles: dict) -> object:
        plugins = {"achievements": {}, "analytics": {"parameters": {"channel": "store", "level": 2}}}
        return ToolingFixture(tmp_path).app({"plugins": plugins, "profiles": profiles})

    def test_two_profiles_take_different_plugins_and_parameters(self, tmp_path):
        app = BuildProfileTest.app(tmp_path, BuildProfileTest.PROFILES)

        steam = AppManifest.load(app, "steam")
        direct = AppManifest.load(app, "direct")

        assert [plugin.id for plugin in AppManifest.load(app).plugins] == ["achievements", "analytics"]
        assert [plugin.id for plugin in steam.plugins] == ["achievements", "analytics", "store"]
        assert [plugin.id for plugin in direct.plugins] == ["analytics", "updater"]
        assert dict(direct.plugins[0].parameters) == {"channel": "direct", "level": 2}
        assert (steam.profile.formats, direct.profile.formats) == (("steam",), ("installer",))
        assert [plugin.origin for plugin in direct.plugins] == ['the "plugins" of the app, with parameters of the profile "direct"', 'the profile "direct"']

    def test_the_package_of_a_profile_carries_its_plugins_alone(self, tmp_path):
        app = BuildProfileTest.app(tmp_path, BuildProfileTest.PROFILES)

        carried = AppManifest.load(app, "steam").package_manifest()
        document = json.loads(carried.read_text(encoding="utf-8"))

        assert carried != app / AppManifest.FILE
        assert list(document["plugins"]) == ["achievements", "analytics", "store"]
        assert "profiles" not in document
        assert document["identifier"] == "com.haylen.app.tests"
        assert AppManifest.load(app).package_manifest() == app / AppManifest.FILE

    @pytest.mark.parametrize(
        ("profiles", "profile", "message"),
        [
            ({"steam": {}}, "itch", 'The profile "itch" is not one of the "profiles" of `{origin}`. It names "steam".'),
            ({}, "steam", 'The profile "steam" is not one of the "profiles" of `{origin}`. It names no "profiles".'),
            ({"direct": {"removePlugins": ["store"]}}, None, 'The key "profiles.direct.removePlugins" of `{origin}` names the plugin "store", which the "plugins" of the app do not list.'),
            (
                {"steam": {"plugins": {"analytics": {}}}},
                None,
                'The key "profiles.steam.plugins" of `{origin}` adds the plugin "analytics", which the "plugins" of the app already list. Give its parameters in "profiles.steam.parameters.analytics" instead.',
            ),
            (
                {"steam": {"parameters": {"store": {"appId": "480"}}}},
                None,
                'The key "profiles.steam.parameters" of `{origin}` gives parameters to the plugin "store", which the profile does not build with. Add the plugin to "plugins" or to "profiles.steam.plugins".',
            ),
        ],
    )
    def test_refuses_a_profile_that_names_what_it_cannot_change(self, tmp_path, profiles, profile, message):
        app = BuildProfileTest.app(tmp_path, profiles)
        with pytest.raises(InvalidManifestError) as raised:
            AppManifest.load(app, profile)
        assert raised.value.message == message.format(origin=Repository.shown(app / AppManifest.FILE))
