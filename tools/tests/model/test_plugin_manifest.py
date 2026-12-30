import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.plugin_manifest import PluginManifest
from haylen.model.plugin_part import PluginPart
from tests.support.tooling_fixture import ToolingFixture


class PluginManifestTest:
    def test_reads_platforms_parts_parameters_and_contributions(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        folder = fixture.plugin(
            tmp_path,
            "camera",
            {
                "contract": 3,
                "platforms": ["fake", "web"],
                "parts": {"lua": {}, "web": {"platforms": ["web"], "module": "web/camera.js"}},
                "parameters": {"usage": {"type": "string", "default": "Scans.", "description": "The usage."}},
                "contributions": [{"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "${usage}"}],
            },
        )

        manifest = PluginManifest.load(folder)

        assert manifest.contract == 3
        assert manifest.supports("fake") and manifest.supports("web") and not manifest.supports("android")
        assert not manifest.parts[PluginPart.LUA].native
        web = manifest.parts[PluginPart.WEB]
        assert web.native and web.field("module") == "web/camera.js"
        assert web.names("web") and not web.names("fake")
        assert manifest.contributions[0].fields["url"] == "https://example.com/kit"
        assert manifest.contributions[0].origin.endswith("plugin.json")

    def test_only_a_secret_parameter_reaches_the_engine_part_through_its_environment(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        key = {"type": "string", "secret": True, "default": "$ENV{CAMERA_KEY}", "engine": True, "description": "The key of the client."}
        folder = fixture.plugin(tmp_path, "camera", {"parameters": {"key": key}})

        assert PluginManifest.load(folder).parameters["key"].engine

        fixture.plugin(tmp_path, "camera", {"parameters": {"key": {"type": "string", "engine": True, "description": "The key of the client."}}})
        with pytest.raises(InvalidManifestError):
            PluginManifest.load(folder)

    def test_names_every_problem_the_schema_cannot_see(self, tmp_path):
        folder = ToolingFixture(tmp_path).plugin(
            tmp_path,
            "camera",
            {
                "platforms": ["fake", "web"],
                "parts": {"web": {"platforms": ["android"], "module": "web/camera.js"}, "engine": {"cmake": "engine", "entry": "haylen_plugin_scanner"}},
                "native": {"camera": {"cmake": "native", "platforms": ["android"]}},
                "dependencies": {"camera": "1.0"},
                "parameters": {"size": {"type": "integer", "default": "big", "description": "A size.", "platforms": ["android"]}},
                "contributions": [{"type": "fake.package", "platforms": ["ios"], "url": "${missing}"}],
            },
        )
        (folder / "native").mkdir()
        (folder / "native" / "CMakeLists.txt").write_text("", encoding="utf-8")

        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)

        message = raised.value.message
        assert 'The parameter "size" names "android", which "platforms" does not list.' in message
        assert 'The default of the parameter "size" must be a whole number.' in message
        assert 'The part "web" of "parts" names "android", which "platforms" does not list.' in message
        assert 'Contribution 1 of "contributions", of the type "fake.package", names "ios", which "platforms" does not list.' in message
        assert 'names the parameter "missing" in "${missing}", which "parameters" does not declare.' in message
        assert 'The plugin folder holds Lua in "source/init.lua" or "source/plugin.lua", and "parts" has no part "lua". Add "lua": {} to "parts".' in message
        assert "The plugin depends on itself" in message
        assert 'The part "engine" of "parts" names the entry "haylen_plugin_scanner" in "entry", and that entry of the plugin "camera" is "haylen_plugin_camera".' in message
        assert 'The native library "camera" of "native" names "android", which "platforms" does not list.' in message

    def test_a_condition_names_a_parameter_with_a_value_on_the_platforms_of_its_contribution_and_values_of_its_type(self, tmp_path):
        package = {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "1"}
        folder = ToolingFixture(tmp_path).plugin(
            tmp_path,
            "camera",
            {
                "platforms": ["fake", "web"],
                "parameters": {
                    "size": {"type": "integer", "default": 1, "description": "A size."},
                    "token": {"type": "string", "secret": True, "default": "$ENV{CAMERA_TOKEN}", "description": "A token."},
                    "page": {"type": "string", "platforms": ["web"], "description": "A page."},
                },
                "contributions": [
                    {**package, "when": {"parameter": "missing"}},
                    {**package, "when": {"parameter": "token"}},
                    {**package, "when": {"parameter": "page"}},
                    {**package, "when": {"parameter": "size", "in": [1, "big"]}},
                    {**package, "when": {"parameter": "size", "equals": 2}},
                ],
            },
        )

        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)

        message = raised.value.message
        assert 'Contribution 1 of "contributions" names the parameter "missing" in "when", which "parameters" does not declare.' in message
        assert 'Contribution 2 of "contributions" names the secret parameter "token" in "when", whose value the resolution of a project never reads.' in message
        assert 'Contribution 3 of "contributions" names the parameter "page" in "when", which does not apply to "fake". Name the same platforms in both.' in message
        assert 'Contribution 4 of "contributions" compares the parameter "size" in "when" with a value that is not a whole number.' in message
        assert "Contribution 5" not in message

    def test_a_condition_compares_with_one_value_or_a_list(self, tmp_path):
        when = {"parameter": "size", "equals": 1, "in": [1]}
        contribution = {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "1", "when": when}
        parameters = {"size": {"type": "integer", "default": 1, "description": "A size."}}
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "camera", {"parameters": parameters, "contributions": [contribution]})
        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)
        assert 'The key "when" of item 1 of "contributions" does not have a form that it takes. The condition on the parameters' in raised.value.message

    def test_a_condition_joins_tests_that_all_or_any_hold_with_the_checks_of_each(self, tmp_path):
        package = {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "1"}
        parameters = {
            "category": {"type": "string", "default": "navigation", "description": "A category."},
            "cluster": {"type": "boolean", "description": "A cluster."},
            "token": {"type": "string", "secret": True, "default": "$ENV{CAMERA_TOKEN}", "description": "A token."},
        }
        both = {"all": [{"parameter": "category", "equals": "navigation"}, {"parameter": "cluster", "equals": True}]}
        either = {"any": [{"parameter": "category", "in": ["poi", "weather"]}, {"parameter": "cluster"}]}
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "car", {"parameters": parameters, "contributions": [{**package, "when": both}, {**package, "when": either}]})

        (first, second) = PluginManifest.load(folder).contributions
        assert [first.when.holds(values) for values in ({"category": "navigation", "cluster": True}, {"category": "navigation"})] == [True, False]
        assert [second.when.holds(values) for values in ({"category": "navigation"}, {"category": "navigation", "cluster": False}, {"category": "poi"})] == [False, True, True]
        assert first.when.describe() == 'The parameter "category" is "navigation" and the parameter "cluster" is true.'
        assert second.when.describe() == 'The parameter "category" is one of "poi" or "weather" or the parameter "cluster" has a value.'

        bad = {"any": [{"parameter": "token"}, {"parameter": "missing"}, {"parameter": "cluster", "equals": "yes"}]}
        folder = ToolingFixture(tmp_path / "bad").plugin(tmp_path / "bad", "car", {"parameters": parameters, "contributions": [{**package, "when": bad}]})
        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)
        message = raised.value.message
        assert 'Contribution 1 of "contributions" names the secret parameter "token" in "when"' in message
        assert 'Contribution 1 of "contributions" names the parameter "missing" in "when", which "parameters" does not declare.' in message
        assert 'Contribution 1 of "contributions" compares the parameter "cluster" in "when" with a value that is not' in message

    def test_a_lua_part_needs_the_lua_api(self, tmp_path):
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "camera", {})
        (folder / "source" / "init.lua").unlink()
        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)
        assert 'The part "lua" of "parts" names the Lua of the plugin, and the plugin folder has neither the Lua API "source/init.lua" nor the plugin file "source/plugin.lua".' in raised.value.message

    def test_a_lua_part_that_provides_wraps_or_contributes_needs_the_plugin_file(self, tmp_path):
        lua = {"provides": ["haylen.storage.Preferences"], "contributes": ["haylen.tweens.Easings"]}
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "prefs", {"parts": {"lua": lua}})
        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)
        assert 'The part "lua" of "parts" declares what the plugin file gives in "provides", and the plugin folder has no "source/plugin.lua". Add the plugin file.' in raised.value.message
        assert 'The part "lua" of "parts" declares what the plugin file gives in "contributes", and the plugin folder has no "source/plugin.lua". Add the plugin file.' in raised.value.message
        (folder / "source" / "init.lua").unlink()
        (folder / "source" / "plugin.lua").write_text("return {}\n", encoding="utf-8")
        assert PluginManifest.load(folder).parts["lua"].fields["provides"] == ("haylen.storage.Preferences",)

    def test_follows_the_schema(self, tmp_path):
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "camera", {"implementations": {"ios": "native"}, "parts": {"apple": {}, "desktop": {}}})
        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)
        message = raised.value.message
        assert 'The file has the unknown keys "implementations".' in message
        assert "desktop" in message

    def test_reads_the_native_libraries_of_the_plugin(self, tmp_path):
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "camera-kit", {"native": {"camera-kit": {"cmake": "native", "platforms": ["fake"]}}})
        (folder / "native").mkdir()
        (folder / "native" / "CMakeLists.txt").write_text("", encoding="utf-8")

        manifest = PluginManifest.load(folder)

        assert manifest.entry == "haylen_plugin_camera_kit"
        assert [(library.name, library.owner, library.cmake, library.platforms) for library in manifest.native] == [("camera-kit", "camera-kit", folder / "native", ("fake",))]

    def test_the_entry_of_an_engine_part_is_an_entry_of_the_contract(self, tmp_path):
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "camera", {"parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "camera_haylen_init"}}})
        with pytest.raises(InvalidManifestError) as raised:
            PluginManifest.load(folder)
        assert "entry" in raised.value.message

    def test_the_process_entry_of_an_engine_part_is_the_entry_of_the_plugin_followed_by_process(self, tmp_path):
        folder = ToolingFixture(tmp_path).plugin(tmp_path, "camera", {"parts": {"lua": {}, "engine": {"cmake": "engine", "processEntry": "haylen_plugin_lens_process"}}})
        with pytest.raises(InvalidManifestError, match='"haylen_plugin_lens_process" in "processEntry", and that entry of the plugin "camera" is "haylen_plugin_camera_process"'):
            PluginManifest.load(folder)
