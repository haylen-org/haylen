import re
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from tests.support.tooling_fixture import ToolingFixture


class PluginSectionsTest:
    """The sections of `haylen.json` that plugins read: each one checked with the schema of the plugin that declares it, and a key that neither Haylen nor a plugin reads refused."""

    MAPS: ClassVar[dict[str, object]] = {
        "sections": {"maps": {"type": "object", "additionalProperties": False, "required": ["style"], "properties": {"style": {"enum": ["light", "dark"]}}}},
    }

    def resolve(self, tmp_path, document: dict, plugins: dict[str, dict]):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {identifier: {} for identifier in plugins}, **document})
        for identifier, manifest in plugins.items():
            fixture.plugin(app, identifier, manifest)
        return fixture.resolve(app)

    def test_a_section_that_its_plugin_declares_passes(self, tmp_path):
        self.resolve(tmp_path, {"maps": {"style": "dark"}}, {"maps": PluginSectionsTest.MAPS})

    @pytest.mark.parametrize(
        ("document", "plugins", "message"),
        [
            ({"maps": {"style": "blue"}}, {"maps": MAPS}, 'The key "maps.style" has the unknown value "blue". It is "light" or "dark". The plugin "maps" reads the section "maps".'),
            ({"mpas": {"style": "dark"}}, {"maps": MAPS}, 'The key "mpas" is no key of Haylen and no section of a plugin of the app.'),
            ({}, {"maps": {"sections": {"window": {"type": "object"}}}}, 'declares the section "window"'),
            ({}, {"maps": MAPS, "atlas": MAPS}, 'both declare the section "maps" of "haylen.json"'),
            ({}, {"maps": {"sections": {"maps": {"properties": {"style": {"type": "shape"}}}}}}, 'of the draft 2020-12 at "sections.maps.properties.style.type"'),
        ],
    )
    def test_a_section_that_nothing_reads_or_its_schema_refuses_fails(self, tmp_path, document: dict, plugins: dict[str, dict], message: str):
        with pytest.raises(InvalidManifestError, match=re.escape(message)):
            self.resolve(tmp_path, document, plugins)
