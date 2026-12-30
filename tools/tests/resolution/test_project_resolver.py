import json
import re

import pytest

from haylen.contract.contract_description import ContractDescription
from haylen.core.errors.damaged_file_error import DamagedFileError
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.repository import Repository
from haylen.core.version import Version
from haylen.model.configuration import Configuration
from haylen.model.prebuilt_engine_part import PrebuiltEnginePart
from haylen.model.product_request import ProductRequest
from haylen.model.target import Target
from haylen.model.target_environment import TargetEnvironment
from haylen.resolution.app_package import AppPackage
from tests.support.fake_backend import FakeBackend
from tests.support.tooling_fixture import ToolingFixture


class ProjectResolverTest:
    def test_resolves_one_project_per_architecture_with_its_own_identity(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({})

        default = fixture.resolve(app)
        both = fixture.resolve(app, architectures=("arm64", "x86_64"))

        assert default.identity == "fake-debug"
        assert both.identity == "fake-debug-arm64-x86_64"
        assert [project.target.architecture for project in both.projects] == ["arm64", "x86_64"]
        assert [project.target.abi for project in both.projects] == ["fake-arm64", "fake-x86_64"]
        assert both.backend == "fake"

    def test_each_build_profile_resolves_its_plugins_in_a_folder_of_its_own(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        profiles = {"steam": {"plugins": {"store": {}}, "formats": ["steam"]}, "direct": {"removePlugins": ["store-overlay"], "formats": ["installer"]}}
        app = fixture.app({"plugins": {"store-overlay": {}}, "profiles": profiles})
        for identifier in ("store", "store-overlay"):
            fixture.plugin(app, identifier, {})

        steam = fixture.resolve(app, profile="steam")
        direct = fixture.resolve(app, profile="direct")

        assert (steam.identity, direct.identity, fixture.resolve(app).identity) == ("fake-steam-debug", "fake-direct-debug", "fake-debug")
        assert [plugin.id for plugin in steam.plugins] == ["store-overlay", "store"]
        assert [plugin.id for plugin in direct.plugins] == []
        assert steam.describe()["profile"] == {"name": "steam", "formats": ["steam"]}
        assert [plugin["origin"] for plugin in steam.primary.describe()["plugins"]] == ['the "plugins" of the app', 'the profile "steam"']

    def test_lua_and_cpp_apps_get_the_same_resolution(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        plugin = {
            "platforms": ["fake"],
            "contributions": [{"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "1"}],
        }
        lua = fixture.app({"plugins": {"kit": {}}}, "lua")
        cpp = fixture.app({"kind": "cpp", "cpp": {"sources": ["src"]}, "plugins": {"kit": {}}}, "cpp")
        (cpp / "src").mkdir()
        fixture.plugin(lua, "kit", plugin)
        fixture.plugin(cpp, "kit", plugin)

        lua_project = fixture.resolve(lua).primary
        cpp_project = fixture.resolve(cpp).primary

        assert [contribution.describe()["fields"] for contribution in lua_project.contributions] == [contribution.describe()["fields"] for contribution in cpp_project.contributions]
        assert lua_project.target == cpp_project.target
        assert lua_project.sdk == cpp_project.sdk

    def test_orders_plugins_after_their_dependencies(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"analytics": {}, "cloud": {}}})
        fixture.plugin(app, "analytics", {"dependencies": {"cloud": "1.0"}})
        fixture.plugin(app, "cloud", {"version": "1.4.0"})

        plugins = fixture.resolve(app).plugins

        assert [plugin.id for plugin in plugins] == ["cloud", "analytics"]

    def test_refuses_cycles_missing_dependencies_and_versions(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"a": {}, "b": {}}})
        fixture.plugin(app, "a", {"dependencies": {"b": "1.0"}})
        fixture.plugin(app, "b", {"dependencies": {"a": "1.0"}})
        with pytest.raises(InvalidManifestError, match=re.escape('The plugins "a", "b" depend on each other in a cycle.')):
            fixture.resolve(app)

        other = fixture.app({"plugins": {"c": {}, "d": {}}}, "other")
        fixture.plugin(other, "c", {"dependencies": {"d": "2.0", "e": "1.0"}})
        fixture.plugin(other, "d", {"version": "1.5.0"})
        with pytest.raises(InvalidManifestError) as raised:
            fixture.resolve(other)
        assert 'The plugin "c" needs the plugin "d" 2.0.0 or a newer version of the same major version, and the app lists 1.5.0.' in raised.value.message
        assert 'The plugin "c" depends on the plugin "e", which' in raised.value.message

    def test_a_plugin_written_for_a_newer_contract_names_both_versions(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        engine = ContractDescription.recorded_version(Repository.ENGINE / "contract")
        app = fixture.app({"plugins": {"scanner": {}}})
        fixture.plugin(app, "scanner", {"contract": engine + 1})

        with pytest.raises(InvalidManifestError) as raised:
            fixture.resolve(app)

        expected = f'The plugin "scanner" was written for version {engine + 1} of the plugin contract, and this Haylen has version {engine}.'
        assert expected in raised.value.message

    def test_a_plugin_without_an_implementation_for_the_target_fails(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"web-only": {}}})
        fixture.plugin(app, "web-only", {"platforms": ["web"]})

        with pytest.raises(UnsupportedTargetError, match=re.escape('The plugin "web-only" does not support "fake". It supports "web"')):
            fixture.resolve(app)

    def test_checks_parameters_and_substitutes_them(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        plugin = {
            "platforms": ["fake"],
            "parameters": {
                "version": {"type": "string", "required": True, "description": "The version of the kit."},
                "flag": {"type": "boolean", "default": False, "description": "A flag."},
            },
            "contributions": [{"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit/${version}", "version": "${version}"}],
        }
        missing = fixture.app({"plugins": {"kit": {"parameters": {"other": 1}}}}, "missing")
        fixture.plugin(missing, "kit", plugin)
        with pytest.raises(UnsupportedTargetError) as raised:
            fixture.resolve(missing)
        assert 'The key "plugins.kit.parameters.other" is no parameter of the plugin "kit".' in raised.value.message
        assert 'The key "plugins.kit.parameters.version" needs a value to build for "fake". The version of the kit.' in raised.value.message

        given = fixture.app({"plugins": {"kit": {"parameters": {"version": "2.1"}}}}, "given")
        fixture.plugin(given, "kit", plugin)
        project = fixture.resolve(given).primary
        assert project.plugins[0].parameters == {"version": "2.1", "flag": False}
        assert dict(project.of_type("fake.package")[0].fields) == {"url": "https://example.com/kit/2.1", "version": "2.1"}

    def test_takes_a_contribution_only_where_its_condition_holds_with_the_values_of_the_app(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        plugin = {
            "platforms": ["fake"],
            "parameters": {
                "mode": {"type": "string", "default": "phone", "description": "Where the kit runs."},
                "region": {"type": "string", "description": "The region of the service."},
            },
            "contributions": [
                {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/${region}", "version": "1", "when": {"parameter": "region"}},
                {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/car", "version": "1", "when": {"parameter": "mode", "equals": "car"}},
                {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/screen", "version": "1", "when": {"parameter": "mode", "in": ["phone", "car"]}},
                {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "1"},
            ],
        }
        defaults = fixture.app({"plugins": {"kit": {}}}, "defaults")
        fixture.plugin(defaults, "kit", plugin)
        project = fixture.resolve(defaults).primary
        assert [contribution.field("url") for contribution in project.of_type("fake.package")] == ["https://example.com/screen", "https://example.com/kit"]
        assert [(condition.condition.describe(), condition.holds) for condition in project.conditions] == [
            ('The parameter "region" has a value.', False),
            ('The parameter "mode" is "car".', False),
            ('The parameter "mode" is one of "phone" or "car".', True),
        ]

        given = fixture.app({"plugins": {"kit": {"parameters": {"mode": "car", "region": "eu"}}}}, "given")
        fixture.plugin(given, "kit", plugin)
        project = fixture.resolve(given).primary
        urls = [contribution.field("url") for contribution in project.of_type("fake.package")]
        assert urls == ["https://example.com/eu", "https://example.com/car", "https://example.com/screen", "https://example.com/kit"]
        assert all(condition.holds for condition in project.conditions)
        assert project.describe()["conditions"][1] == {"type": "fake.package", "owner": "kit", "origin": project.conditions[1].origin, "when": 'The parameter "mode" is "car".', "holds": True}

    def test_the_files_that_a_plugin_loads_at_run_time_reach_every_package_of_the_app_as_they_are(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        plugin = {
            "parameters": {"scans": {"type": "boolean", "default": False, "description": "Whether the kit loads scans."}},
            "contributions": [
                {"type": "assetFormat", "platforms": ["fake"], "files": [".fbx", ".abc"]},
                {"type": "assetFormat", "platforms": ["fake"], "files": [".ply"], "when": {"parameter": "scans", "equals": True}},
            ],
        }
        for name, parameters, loaded in (("models", {}, {".fbx", ".abc"}), ("scans", {"scans": True}, {".fbx", ".abc", ".ply"})):
            app = fixture.app({"plugins": {"kit": {"parameters": parameters}}}, name)
            fixture.plugin(app, "kit", plugin)
            package = fixture.resolve(app).package
            assert package.loaded == loaded
            assert AppPackage.read(fixture.context, app).loaded == loaded
            assert [package.converts(f"content/{file}") for file in ("ship.FBX", "cave.ply", "rock.stl")] == [False, ".ply" not in loaded, True]

    def test_the_files_of_an_asset_format_are_suffixes_in_lowercase(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"kit": {}}})
        fixture.plugin(app, "kit", {"contributions": [{"type": "assetFormat", "platforms": ["fake"], "files": ["*.FBX"]}]})
        with pytest.raises(UnsupportedTargetError, match='Item 1 of "files" has the value "\\*\\.FBX", which does not have the form the key takes\\.'):
            fixture.resolve(app)

    def test_a_contribution_whose_condition_does_not_hold_still_names_a_type_of_the_platform(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"kit": {}}})
        contribution = {"type": "fake.unknown", "platforms": ["fake"], "when": {"parameter": "region"}}
        fixture.plugin(app, "kit", {"platforms": ["fake"], "parameters": {"region": {"type": "string", "description": "A region."}}, "contributions": [contribution]})
        with pytest.raises(UnsupportedTargetError) as raised:
            fixture.resolve(app)
        assert 'The contribution "fake.unknown" at' in raised.value.message

    def test_refuses_contributions_that_no_backend_reads(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"kit": {}}})
        fixture.plugin(
            app,
            "kit",
            {
                "platforms": ["fake"],
                "contributions": [{"type": "gradleModule", "platforms": ["fake"], "path": "android"}, {"type": "fake.package", "platforms": ["fake"], "url": 3}],
            },
        )

        with pytest.raises(UnsupportedTargetError) as raised:
            fixture.resolve(app)

        assert 'The contribution "gradleModule" at' in raised.value.message
        assert 'is of a type that no backend of "fake" reads.' in raised.value.message
        assert 'The key "url" must be a text.' in raised.value.message
        assert 'The file needs "version".' in raised.value.message

    def test_the_development_environment_reaches_only_a_platform_whose_runs_take_it(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"kit": {"parameters": {"key": "abc"}}}})
        parameters = {"key": {"type": "string", "description": "The key of the kit."}}
        contribution = {"type": "developmentEnvironment", "platforms": ["fake"], "KIT_KEY": "${key}", "KIT_MODE": "test"}
        fixture.plugin(app, "kit", {"parameters": parameters, "contributions": [contribution]})
        assert dict(fixture.resolve(app).primary.of_type("developmentEnvironment")[0].fields) == {"KIT_KEY": "abc", "KIT_MODE": "test"}

        registry = fixture.registry([FakeBackend.variant("FixedBackend", DEVELOPMENT_ENVIRONMENT=False)])
        request = ProductRequest(app, "fake", Configuration.DEBUG, Configuration.RELEASE, None)
        with pytest.raises(UnsupportedTargetError, match=re.escape('is of a type that no backend of "fake" reads.')):
            fixture.resolver(app, registry).resolve(request)

    def test_a_native_library_names_only_platforms_of_the_installed_backends(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        listed = fixture.app({"native": {"vendor": {"cmake": "native", "platforms": ["fake"]}}}, "listed")
        (listed / "native").mkdir()
        (listed / "native" / "CMakeLists.txt").write_text("", encoding="utf-8")
        assert [library.name for library in fixture.resolve(listed).primary.native_libraries] == ["vendor"]

        misspelled = fixture.app({"native": {"vendor": {"cmake": "native", "platforms": ["fake", "visonos"]}}}, "misspelled")
        (misspelled / "native").mkdir()
        (misspelled / "native" / "CMakeLists.txt").write_text("", encoding="utf-8")
        with pytest.raises(InvalidManifestError, match=re.escape('names "visonos", for which no installed backend builds apps. The platforms are "fake".')):
            fixture.resolve(misspelled)

        prebuilt = fixture.app({"native": {"vendor": {"files": {"desk": "libvendor.so"}}}}, "prebuilt")
        (prebuilt / "libvendor.so").write_text("library", encoding="utf-8")
        with pytest.raises(InvalidManifestError, match=re.escape('names "desk", for which no installed backend builds apps.')):
            fixture.resolve(prebuilt)

    def test_a_texture_profile_names_only_platforms_of_the_installed_backends(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        named = fixture.app({"textures": {"profiles": {"ui": {"formats": {"fake": ["astc"]}}}}}, "named")
        assert fixture.resolve(named).package.platform == "fake"

        misspelled = fixture.app({"textures": {"profiles": {"ui": {"formats": {"androd": ["astc"]}}}}}, "misspelled")
        with pytest.raises(InvalidManifestError, match=re.escape('The key "textures.profiles.ui.formats"')) as raised:
            fixture.resolve(misspelled)
        assert 'names "androd", for which no installed backend builds apps. The platforms are "fake".' in raised.value.message

    def test_resolves_the_engine_parts_and_the_native_libraries_of_the_plugins(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"camera-kit": {}, "maps": {}}})
        native = {"native": {"camera-kit": {"cmake": "native", "platforms": ["fake"]}}}
        camera = fixture.plugin(app, "camera-kit", {"parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}, **native})
        for folder in ("engine", "native"):
            (camera / folder).mkdir()
            (camera / folder / "CMakeLists.txt").write_text("", encoding="utf-8")
        fixture.plugin(app, "maps", {})

        project = fixture.resolve(app).primary

        assert [(part.id, part.cmake, part.entry, part.target) for part in project.engine_parts] == [
            ("camera-kit", camera.resolve() / "engine", "haylen_plugin_camera_kit", "haylen-plugin-camera-kit")
        ]
        assert [(library.name, library.owner) for library in project.native_libraries] == [("camera-kit", "camera-kit")]
        assert project.describe()["engineParts"] == [{"plugin": "camera-kit", "entry": "haylen_plugin_camera_kit", "processEntry": None, "chooses": [], "prebuilt": []}]

    def test_the_plugin_of_the_process_of_a_part_takes_the_services_that_the_app_chooses_it_for(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        choose = {"haylen.platform.Clipboard": "studio", "haylen.core.Executor": "studio", "haylen.physics2d.Backends2D": "maps"}
        app = fixture.app({"plugins": {"studio": {}, "maps": {}}, "engine": {"choose": choose}})
        for plugin, key, entry in (("studio", "processEntry", "haylen_plugin_studio_process"), ("maps", "entry", "haylen_plugin_maps")):
            folder = fixture.plugin(app, plugin, {"parts": {"lua": {}, "engine": {"cmake": "engine", key: entry}}})
            (folder / "engine").mkdir()
            (folder / "engine" / "CMakeLists.txt").write_text("", encoding="utf-8")

        parts = fixture.resolve(app).primary.engine_parts

        assert [(part.id, part.entries, part.chooses) for part in parts] == [
            ("studio", ("haylen_plugin_studio_process",), ("haylen.platform.Clipboard", "haylen.core.Executor")),
            ("maps", ("haylen_plugin_maps",), ()),
        ]

    def test_an_engine_part_takes_the_parameters_of_its_plugin_and_the_secrets_that_reach_it(self, tmp_path, monkeypatch):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"camera-kit": {"parameters": {"zoom": 3}}}})
        parameters = {
            "zoom": {"type": "number", "description": "The zoom.", "default": 2},
            "mode": {"type": "string", "description": "The mode.", "default": "photo"},
            "key": {"type": "string", "description": "The key of the client.", "secret": True, "default": "$ENV{CAMERA_KIT_KEY}", "engine": True},
            "uploadToken": {"type": "string", "description": "The token of the uploads.", "secret": True, "default": "$ENV{CAMERA_KIT_UPLOADS}"},
        }
        camera = fixture.plugin(app, "camera-kit", {"parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}, "parameters": parameters})
        (camera / "engine").mkdir()
        (camera / "engine" / "CMakeLists.txt").write_text("", encoding="utf-8")
        monkeypatch.setitem(fixture.context.environment, "CAMERA_KIT_KEY", "client-key")
        monkeypatch.setitem(fixture.context.environment, "CAMERA_KIT_UPLOADS", "upload-token")

        project = fixture.resolve(app).primary

        assert project.engine_parts[0].values() == {"zoom": 3, "mode": "photo", "key": "client-key"}
        assert "client-key" not in json.dumps(project.describe(), default=str)

    def test_takes_the_prebuilt_slices_of_each_architecture_and_refuses_another_contract_and_other_bytes(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"camera-kit": {}}})
        camera = fixture.plugin(app, "camera-kit", {"parts": {"lua": {}, "engine": {"prebuilt": "engine", "entry": "haylen_plugin_camera_kit"}}})
        engine = ContractDescription.recorded_version(Repository.ENGINE / "contract")
        ProjectResolverTest.prebuilt(camera / "engine", engine, {"arm64": b"arm", "x86_64": b"intel"})

        both = fixture.resolve(app, architectures=("arm64", "x86_64"))

        files = [[part.path(library.file).read_bytes() for part in project.engine_parts for library in part.slices] for project in both.projects]
        assert files == [[b"arm"], [b"intel"]]
        assert both.primary.engine_parts[0].cmake is None
        assert both.primary.describe()["engineParts"] == [
            {"plugin": "camera-kit", "entry": "haylen_plugin_camera_kit", "processEntry": None, "chooses": [], "prebuilt": ["fakeos-arm64-device static"]}
        ]

        (camera / "engine" / "arm64.a").write_bytes(b"changed")
        with pytest.raises(DamagedFileError, match=re.escape("holds other bytes than")):
            fixture.resolve(app)

        ProjectResolverTest.prebuilt(camera / "engine", engine + 1, {"arm64": b"arm"})
        with pytest.raises(InvalidManifestError) as raised:
            fixture.resolve(app)
        assert f'The prebuilt engine part of the plugin "camera-kit" was built for version {engine + 1} of the plugin contract, and this Haylen has version {engine}.' in raised.value.message

    def test_a_prebuilt_engine_part_without_the_architecture_of_the_build_fails(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"camera-kit": {}}})
        camera = fixture.plugin(app, "camera-kit", {"parts": {"lua": {}, "engine": {"prebuilt": "engine", "entry": "haylen_plugin_camera_kit"}}})
        ProjectResolverTest.prebuilt(camera / "engine", ContractDescription.recorded_version(Repository.ENGINE / "contract"), {"x86_64": b"intel"})

        with pytest.raises(UnsupportedTargetError, match=re.escape('has no binary for "fakeos-arm64-device", and it holds "fakeos-x86_64-device static".')):
            fixture.resolve(app)

    @staticmethod
    def prebuilt(folder, contract, files):
        folder.mkdir(exist_ok=True)
        slices = []
        for architecture, content in files.items():
            (folder / f"{architecture}.a").write_bytes(content)
            target = Target(name="fake", system="fakeos", environment=TargetEnvironment.DEVICE, architectures={architecture: f"fake-{architecture}"}, toolchain="fakecc", minimum_system_version="1.0")
            slices.append(PrebuiltEnginePart.Slice.of(target, PrebuiltEnginePart.Kind.STATIC, folder, folder / f"{architecture}.a"))
        binaries = PrebuiltEnginePart(folder=folder, contract=contract, id="camera-kit", version=Version.parse("1.0.0"), entries=("haylen_plugin_camera_kit",), slices=tuple(slices))
        binaries.write()
        return binaries

    def test_two_native_libraries_of_one_name_fail(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"camera-kit": {}}, "native": {"vendor": {"cmake": "native", "platforms": ["fake"]}}})
        (app / "native").mkdir()
        (app / "native" / "CMakeLists.txt").write_text("", encoding="utf-8")
        camera = fixture.plugin(app, "camera-kit", {"native": {"vendor": {"cmake": "native", "platforms": ["fake"]}}})
        (camera / "native").mkdir()
        (camera / "native" / "CMakeLists.txt").write_text("", encoding="utf-8")

        with pytest.raises(InvalidManifestError, match=re.escape('The plugin "camera-kit" adds the native library "vendor", which the app or another plugin adds too. Rename one of them.')):
            fixture.resolve(app)

    def test_merges_the_settings_of_the_app_with_the_plugins_and_names_conflicts(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        plugin = {
            "platforms": ["fake"],
            "contributions": [{"type": "fake.settings", "platforms": ["fake"], "values": {"schemes": ["kit"], "color": "red"}}],
        }
        agreeing = fixture.app({"plugins": {"kit": {}}, "platforms": {"fake": {"settings": {"schemes": ["app"], "title": "App"}}}}, "agreeing")
        fixture.plugin(agreeing, "kit", plugin)

        merged = fixture.resolve(agreeing).primary.of_type("fake.settings")[0]

        assert dict(merged.fields["values"]) == {"schemes": ("kit", "app"), "color": "red", "title": "App"}
        assert merged.owners == ("kit", "app")

        conflicting = fixture.app({"plugins": {"kit": {}}, "platforms": {"fake": {"settings": {"color": "blue"}}}}, "conflicting")
        fixture.plugin(conflicting, "kit", plugin)
        with pytest.raises(InvalidContributionError, match=re.escape('The key "fake.settings.values.color" is "red" for "kit" and "blue" for "app"')):
            fixture.resolve(conflicting)

    def test_two_owners_of_one_identity_must_agree(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"a": {}, "b": {}}})
        for identifier, version in (("a", "1"), ("b", "2")):
            fixture.plugin(
                app,
                identifier,
                {
                    "platforms": ["fake"],
                    "contributions": [{"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": version}],
                },
            )

        with pytest.raises(InvalidContributionError, match=re.escape('The contribution "fake.package" with "url" "https://example.com/kit" differs in "version" between "a"')):
            fixture.resolve(app)

    def test_two_owners_of_one_identity_join_the_lists_that_its_type_joins(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"a": {}, "b": {}}})
        for identifier, products in (("a", ["Core", "Ads"]), ("b", ["Core", "Analytics"])):
            contribution = {"type": "fake.package", "platforms": ["fake"], "url": "https://example.com/kit", "version": "2.0", "products": products}
            fixture.plugin(app, identifier, {"platforms": ["fake"], "contributions": [contribution]})

        merged = fixture.resolve(app).primary.of_type("fake.package")
        assert len(merged) == 1
        assert merged[0].owners == ("a", "b")
        assert merged[0].fields["products"] == ("Core", "Ads", "Analytics")
        assert merged[0].fields["version"] == "2.0"

    def test_refuses_a_second_owner_of_an_exclusive_type(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"a": {}, "b": {}}})
        for identifier in ("a", "b"):
            fixture.plugin(app, identifier, {"platforms": ["fake"], "contributions": [{"type": "fake.packs", "platforms": ["fake"], "packs": [identifier]}]})

        with pytest.raises(InvalidContributionError, match=re.escape('The contribution "fake.packs" comes from one owner of an app')):
            fixture.resolve(app)

    def test_refuses_two_plugins_for_one_role_of_the_system(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"plugins": {"push-kit": {}, "center-kit": {}, "cloud-push": {}}})
        for identifier, role in (("push-kit", "pushNotifications"), ("center-kit", "notificationCenter"), ("cloud-push", "pushNotifications")):
            fixture.plugin(app, identifier, {"platforms": ["fake"], "contributions": [{"type": "systemRole", "platforms": ["fake"], "role": role}]})

        with pytest.raises(InvalidContributionError) as caught:
            fixture.resolve(app)
        message = str(caught.value)
        assert 'The contribution "systemRole" with "role" "pushNotifications" comes from one owner of an app, and both "push-kit" at ' in message
        assert ' and "cloud-push" at ' in message
        assert 'Remove one of the two from "plugins" of "haylen.json".' in message
        assert "notificationCenter" not in message

    def test_settles_the_oldest_system_version(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk(minimum="2.0")
        plugin = {"platforms": ["fake"], "contributions": [{"type": "minimumSystemVersion", "platforms": ["fake"], "version": "3.1"}]}
        plain = fixture.app({}, "plain")
        assert fixture.resolve(plain).primary.minimum_system_version.value == "2.0"

        raised_by_plugin = fixture.app({"plugins": {"kit": {}}}, "raised")
        fixture.plugin(raised_by_plugin, "kit", plugin)
        minimum = fixture.resolve(raised_by_plugin).primary.minimum_system_version
        assert (minimum.value, minimum.justification) == ("3.1", 'The plugin "kit" needs it, and the app sets none.')

        fixed = fixture.app({"plugins": {"kit": {}}, "platforms": {"fake": {"minimumSystemVersion": "3.0"}}}, "fixed")
        fixture.plugin(fixed, "kit", plugin)
        with pytest.raises(UnsupportedTargetError, match=r'The app runs on "fake" 3.0 and newer, .* while the plugin "kit" needs 3.1. Raise'):
            fixture.resolve(fixed)

        both = fixture.app({"plugins": {"kit": {}, "pack": {}}, "platforms": {"fake": {"minimumSystemVersion": "3.0"}}}, "both")
        fixture.plugin(both, "kit", plugin)
        fixture.plugin(both, "pack", {**plugin, "contributions": [{"type": "minimumSystemVersion", "platforms": ["fake"], "version": "3.2"}]})
        with pytest.raises(UnsupportedTargetError, match=r'says, while the plugin "kit" needs 3.1 and the plugin "pack" needs 3.2. Raise'):
            fixture.resolve(both)

    def test_an_sdk_too_new_for_the_app_does_not_serve_it(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk(minimum="5.0")
        app = fixture.app({"platforms": {"fake": {"minimumSystemVersion": "4.0"}}})
        with pytest.raises(IncompatibleSdkError, match=re.escape('runs on "fakeos" 5.0 and newer, while the app supports 4.0.')):
            fixture.resolve(app)

    def test_names_why_no_sdk_serves(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        app = fixture.app({})
        with pytest.raises(
            IncompatibleSdkError,
            match=re.escape('No installed SDK holds the engine for "fake" on "arm64". Build it with "haylen sdk build --target fake --config Release".'),
        ):
            fixture.resolve(app)

        fixture.sdk(configuration="Debug")
        fixture.sdk(revision="b" * 64)
        with pytest.raises(IncompatibleSdkError) as raised:
            fixture.resolve(app)
        assert 'is built in the "Debug" configuration, not in "Release".' in raised.value.message
        assert "is built from other engine sources than the ones of this checkout." in raised.value.message

    def test_the_slice_of_a_dynamic_runtime_never_serves_an_app(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk(linkage="dynamic")
        with pytest.raises(IncompatibleSdkError, match=re.escape('No installed SDK holds the engine for "fake" on "arm64".')):
            fixture.resolve(fixture.app({}))

    def test_an_sdk_without_the_capabilities_of_the_backend_does_not_serve(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk(capabilities=())
        with pytest.raises(UnsupportedTargetError, match=re.escape('lacks the capabilities "dynamicLibraries"')):
            fixture.resolve(fixture.app({}))

    def test_refuses_sections_that_no_backend_reads(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({"platforms": {"console": {}, "fake": {"signing": 3, "files": {"../outside": "source"}}}})
        with pytest.raises(InvalidManifestError) as raised:
            fixture.resolve(app)
        assert 'The section "platforms.console" is read by no installed backend. The sections are "fake".' in raised.value.message
        assert 'In "platforms.fake": The key "signing" must be a text.' in raised.value.message
        assert 'The key "platforms.fake.files.../outside" must map a path inside the generated project' in raised.value.message

    def test_refuses_unknown_targets_and_architectures(self, tmp_path):
        fixture = ToolingFixture(tmp_path)
        fixture.sdk()
        app = fixture.app({})
        with pytest.raises(UnsupportedTargetError, match=re.escape('No installed backend builds the target "moon". The targets are "fake", "fake-simulator"')):
            fixture.resolve(app, target="moon")
        with pytest.raises(UnsupportedTargetError, match=re.escape('builds for "arm64" or "x86_64", not for "riscv64"')):
            fixture.resolve(app, architectures=("riscv64",))
