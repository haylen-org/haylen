import re
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from tests.support.tooling_fixture import ToolingFixture


class PluginSettingsTest:
    """The settings that an app gives a plugin in its entry of `haylen.json`, checked with the schema that the `plugin.json` of the plugin holds."""

    MAPS: ClassVar[dict[str, object]] = {
        "settings": {"type": "object", "additionalProperties": False, "required": ["style"], "properties": {"style": {"enum": ["light", "dark"]}}},
    }

    def resolve(self, tmp_path, document: dict, manifest: dict):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app(document)
        fixture.plugin(app, "maps", manifest)
        return fixture.resolve(app)

    def test_settings_that_the_schema_of_the_plugin_takes_pass(self, tmp_path):
        self.resolve(tmp_path, {"plugins": {"maps": {"settings": {"style": "dark"}}}}, PluginSettingsTest.MAPS)

    @pytest.mark.parametrize(
        ("document", "manifest", "message"),
        [
            ({"plugins": {"maps": {"settings": {"style": "blue"}}}}, MAPS, 'The key "plugins.maps.settings.style" has the unknown value "blue". It is "light" or "dark".'),
            ({"plugins": {"maps": {}}}, MAPS, 'The key "plugins.maps.settings" needs "style".'),
            ({"plugins": {"maps": {"settings": {"style": "dark"}}}}, {}, 'The key "plugins.maps.settings" gives settings to the plugin "maps", which reads none.'),
            (
                {"plugins": {"maps": {"settings": {"style": "dark", "apiKey": "a"}}}},
                {**MAPS, "parameters": {"apiKey": {"type": "string", "description": "The key."}}},
                'The key "plugins.maps.settings.apiKey" is a parameter of the plugin "maps". Move it to "plugins.maps.parameters.apiKey".',
            ),
            (
                {"plugins": {"maps": {"parameters": {"style": "dark"}, "settings": {"style": "dark"}}}},
                MAPS,
                'The key "plugins.maps.parameters.style" is a setting of the plugin "maps". Move it to "plugins.maps.settings.style".',
            ),
            ({"plugins": {"maps": {}}, "maps": {"style": "dark"}}, MAPS, 'the unknown keys "maps"'),
            ({"plugins": {"maps": {}}}, {"settings": {"properties": {"style": {"type": "shape"}}}}, 'of the draft 2020-12 at "settings.properties.style.type"'),
        ],
    )
    def test_settings_that_the_plugin_does_not_take_fail(self, tmp_path, document: dict, manifest: dict, message: str):
        with pytest.raises((InvalidManifestError, UnsupportedTargetError), match=re.escape(message)):
            self.resolve(tmp_path, document, manifest)
