import json
import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.model.app_manifest import AppManifest
from haylen.model.plugin_list import PluginList
from haylen.pipeline.generated_tree import GeneratedTree
from haylen.platforms.apple.apple_project import AppleProject
from tests.platforms.apple.apple_fixture import AppleFixture


class AppleProjectTest:
    """The generated Xcode project of an app: written the same way for the same inputs, with one app target that compiles the Apple parts of the plugins for Lua and C++ apps alike, and the files of the app in place of the files of the template."""

    CAMERA: ClassVar[dict[str, object]] = {
        "platforms": ["ios", "macos"],
        "parts": {"lua": {}, "apple": {"class": "CameraPlugin", "sources": "apple"}},
        "contributions": [
            {"type": "apple.framework", "platforms": ["ios", "macos"], "name": "AVFoundation.framework"},
            {"type": "apple.swiftPackage", "platforms": ["ios", "macos"], "name": "Lens", "url": "https://example.com/lens.git", "exactVersion": "2.1.0", "products": ["Lens"]},
            {"type": "productLibrary", "platforms": ["ios"], "name": "Vendor.xcframework", "file": "apple/Vendor.xcframework"},
            {"type": "apple.infoPlist", "platforms": ["ios", "macos"], "values": {"NSCameraUsageDescription": "Scans codes."}},
            {"type": "apple.buildScript", "platforms": ["ios"], "name": "Stamp", "script": "echo stamp"},
        ],
    }

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    def camera(self, apple: AppleFixture, app) -> None:
        folder = apple.plugin(app, "camera", AppleProjectTest.CAMERA)
        AppleFixture.xcframework(folder / "apple" / "Vendor.xcframework", True)
        (folder / "apple" / "CameraPlugin.swift").write_text("// The camera.\n", encoding="utf-8")

    def test_preparing_twice_writes_nothing(self, apple):
        app = apple.app({"plugins": {"camera": {}}})
        self.camera(apple, app)
        first = apple.prepare(app)
        spec = first.folders.project / AppleProject.SPEC
        written = spec.stat().st_mtime_ns
        second = apple.prepare(app)
        assert first.changed
        assert not second.changed
        assert spec.stat().st_mtime_ns == written
        assert [command[1] for command in apple.recorded.commands if command[0] == str(AppleFixture.XCODEGEN)] == ["generate"]

    def test_a_deleted_project_prepares_into_the_same_files(self, apple):
        app = apple.app({"plugins": {"camera": {}}})
        self.camera(apple, app)
        first = apple.prepare(app)
        Folders.remove(first.folders.project)
        second = apple.prepare(app)
        assert second.state.output == first.state.output
        assert GeneratedTree(second.folders.project).root == first.folders.project

    def test_lua_and_cpp_apps_take_the_same_parts_of_a_plugin(self, apple):
        lua = apple.app({"plugins": {"camera": {}}})
        cpp = apple.cpp_app({"plugins": {"camera": {}}})
        for app in (lua, cpp):
            self.camera(apple, app)
        lua_target = AppleFixture.spec(apple.prepare(lua))["targets"]["App"]
        cpp_target = AppleFixture.spec(apple.prepare(cpp))["targets"]["App"]

        assert AppleProjectTest.plugin_parts(lua_target) == AppleProjectTest.plugin_parts(cpp_target)
        assert any(dependency.get("framework", "").endswith("HaylenLua.xcframework") for dependency in lua_target["dependencies"])
        assert not any(dependency.get("framework", "").endswith("HaylenLua.xcframework") for dependency in cpp_target["dependencies"])
        scripted = apple.cpp_app({"cpp": {"sources": ["src"], "lua": True}}, "scripted")
        scripted_target = AppleFixture.spec(apple.prepare(scripted))["targets"]["App"]
        assert any(dependency.get("framework", "").endswith("HaylenLua.xcframework") for dependency in scripted_target["dependencies"])
        assert {"path": str(cpp / "src"), "group": "App", "type": "syncedFolder"} in cpp_target["sources"]
        assert cpp_target["settings"]["base"]["HEADER_SEARCH_PATHS"] == ["$(inherited)", f'"{cpp / "include"}"']
        assert cpp_target["settings"]["base"]["GCC_PREPROCESSOR_DEFINITIONS"] == ["$(inherited)", "GAME=1"]

    @staticmethod
    def plugin_parts(target: dict) -> tuple:
        """The sources, packages, SDKs, vendor frameworks and scripts that the camera plugin gives an app target, with the paths relative to the plugin folder."""
        sources = [source for source in target["sources"] if source.get("group") == "Plugins"]
        plugins = [source | {"path": Path(source["path"]).as_posix().split("/camera/")[1]} for source in sources]
        dependencies = [dependency for dependency in target["dependencies"] if "package" in dependency or "sdk" in dependency or "Vendor" in dependency.get("framework", "")]
        vendor = [dependency | {"framework": Path(dependency["framework"]).as_posix().split("/camera/")[1]} if "framework" in dependency else dependency for dependency in dependencies]
        return plugins, vendor, target["postBuildScripts"]

    def test_the_plugin_list_names_the_class_of_every_plugin_with_one_in_load_order(self, apple):
        app = apple.app({"plugins": {"camera": {"parameters": {"lens": "wide"}}, "sounds": {}, "maps": {}}})
        self.camera(apple, app)
        apple.plugin(app, "sounds", {"platforms": ["ios"]})
        apple.plugin(app, "maps", {"platforms": ["ios"], "parts": {"lua": {}, "apple": {"class": "MapsPlugin"}}})
        camera = json.loads((app / "plugins" / "camera" / "plugin.json").read_text(encoding="utf-8"))
        camera["parameters"] = {"lens": {"type": "string", "default": "normal", "description": "The lens."}}
        (app / "plugins" / "camera" / "plugin.json").write_text(json.dumps(camera), encoding="utf-8")
        prepared = apple.prepare(app)

        listed = json.loads((prepared.folders.project / PluginList.FILE).read_text(encoding="utf-8"))
        assert listed == {
            "plugins": [
                {"id": "camera", "version": "1.0.0", "parameters": {"lens": "wide"}, "class": "CameraPlugin", "scenes": []},
                {"id": "maps", "version": "1.0.0", "parameters": {}, "class": "MapsPlugin", "scenes": []},
            ]
        }
        assert {"path": str(prepared.folders.project / PluginList.FILE), "buildPhase": "resources"} in AppleFixture.spec(prepared)["targets"]["App"]["sources"]

    def test_a_resource_of_a_plugin_never_takes_the_name_of_the_plugin_list(self, apple):
        app = apple.app({"plugins": {"camera": {}}})
        folder = apple.plugin(app, "camera", {"platforms": ["ios"], "contributions": [{"type": "apple.resource", "platforms": ["ios"], "file": PluginList.FILE}]})
        (folder / PluginList.FILE).write_text("{}\n", encoding="utf-8")
        with pytest.raises(InvalidContributionError, match=re.escape(f'The plugin "camera" places "{PluginList.FILE}" at the root of the app bundle, where the app keeps the list of its plugins.')):
            apple.prepare(app)

    def test_the_swift_packages_of_plugins_are_packages_of_the_project(self, apple):
        app = apple.app({"plugins": {"camera": {}}})
        self.camera(apple, app)
        spec = AppleFixture.spec(apple.prepare(app))
        assert spec["packages"] == {"Lens": {"url": "https://example.com/lens.git", "exactVersion": "2.1.0"}}
        assert {"package": "Lens", "product": "Lens"} in spec["targets"]["App"]["dependencies"]

    def test_two_plugins_with_one_swift_package_of_different_versions_fail(self, apple):
        app = apple.app({"plugins": {"first": {}, "second": {}}})
        for name, version in (("first", "2.1.0"), ("second", "2.2.0")):
            package = {"type": "apple.swiftPackage", "platforms": ["ios"], "name": "Lens", "url": "https://example.com/lens.git", "exactVersion": version, "products": ["Lens"]}
            apple.plugin(app, name, {"platforms": ["ios"], "contributions": [package]})
        with pytest.raises(InvalidContributionError, match=r'"first" .* and "second"'):
            apple.resolve(app)

    def test_a_build_script_runs_on_every_build_only_when_its_plugin_says_so(self, apple):
        app = apple.app({"plugins": {"upload": {}, "stamp": {}}})
        upload = {"type": "apple.buildScript", "platforms": ["ios"], "name": "Upload", "script": "echo upload", "basedOnDependencyAnalysis": False}
        stamp = {"type": "apple.buildScript", "platforms": ["ios"], "name": "Stamp", "script": "echo stamp"}
        apple.plugin(app, "upload", {"platforms": ["ios"], "contributions": [upload]})
        apple.plugin(app, "stamp", {"platforms": ["ios"], "contributions": [stamp]})
        scripts = AppleFixture.spec(apple.prepare(app))["targets"]["App"]["postBuildScripts"]
        assert scripts == [
            {"name": "Upload", "script": "echo upload", "basedOnDependencyAnalysis": False},
            {"name": "Stamp", "script": "echo stamp"},
        ]

    def test_a_build_script_takes_only_a_boolean_for_its_dependency_analysis(self, apple):
        app = apple.app({"plugins": {"upload": {}}})
        upload = {"type": "apple.buildScript", "platforms": ["ios"], "name": "Upload", "script": "echo upload", "basedOnDependencyAnalysis": "no"}
        apple.plugin(app, "upload", {"platforms": ["ios"], "contributions": [upload]})
        with pytest.raises(UnsupportedTargetError) as raised:
            apple.resolve(app)
        assert 'has a problem: The key "basedOnDependencyAnalysis" must be true or false.' in raised.value.message

    def test_the_files_of_the_app_replace_the_files_of_the_template(self, apple):
        app = apple.app({"platforms": {"apple": {"files": {"Assets.xcassets": "icons", "main.m": "native/main.m"}}}})
        (app / "icons" / "app-icon.appiconset").mkdir(parents=True)
        (app / "icons" / "app-icon.appiconset" / "Contents.json").write_text("{}", encoding="utf-8")
        (app / "native").mkdir()
        (app / "native" / "main.m").write_text("// Own main.\n", encoding="utf-8")
        project = apple.prepare(app).folders.project
        assert (project / "main.m").read_text(encoding="utf-8") == "// Own main.\n"
        assert sorted(path.relative_to(project / "Assets.xcassets").as_posix() for path in (project / "Assets.xcassets").rglob("*") if path.is_file()) == ["app-icon.appiconset/Contents.json"]

    def test_files_name_only_paths_of_the_template(self, apple):
        app = apple.app({"platforms": {"apple": {"files": {"project.yml": "haylen.json"}}}})
        with pytest.raises(InvalidManifestError, match=re.escape('"platforms.apple.files.project.yml"')):
            apple.prepare(app)

    def test_the_oldest_system_version_goes_in_the_section_of_a_platform(self, apple):
        app = apple.app({"platforms": {"apple": {"minimumSystemVersion": "17.0"}}})
        with pytest.raises(InvalidManifestError) as raised:
            apple.resolve(app)
        assert (
            'The section "platforms.apple" is named after no platform, so it takes no "minimumSystemVersion", which belongs to one platform. The sections "platforms.catalyst", "platforms.ios", "platforms.macos", "platforms.tvos" and "platforms.visionos" take it.'
            in raised.value.message
        )

    def test_the_swift_module_of_a_release_keeps_no_folder_of_the_machine(self, apple):
        release = AppleFixture.spec(apple.prepare(apple.app({})))["settings"]["configs"]["Release"]
        assert release["SWIFT_SERIALIZE_DEBUGGING_OPTIONS"] == "NO"
        assert release["SWIFT_ENABLE_EXPLICIT_MODULES"] == "NO"

        app = apple.app({"platforms": {"apple": {"buildSettings": {"SWIFT_ENABLE_EXPLICIT_MODULES": "YES"}}}}, name="leaky")
        with pytest.raises(InvalidManifestError, match=re.escape('"platforms.apple.buildSettings.SWIFT_ENABLE_EXPLICIT_MODULES" is "YES", while the Release configuration')):
            apple.prepare(app)

    @pytest.mark.parametrize(("framework", "skipped"), [("StoreKit.framework", "YES"), ("AppIntents.framework", None)])
    def test_xcode_looks_for_intents_only_in_an_app_whose_plugin_names_their_framework(self, apple, framework: str, skipped: str | None):
        app = apple.app({"plugins": {"store": {}}})
        apple.plugin(app, "store", {"platforms": ["ios"], "parts": {"lua": {}}, "contributions": [{"type": "apple.framework", "platforms": ["ios"], "name": framework}]})
        settings = AppleFixture.spec(apple.prepare(app))["targets"]["App"]["settings"]["base"]
        assert settings.get("LM_SKIP_METADATA_EXTRACTION") == skipped

    def test_a_build_setting_that_contradicts_its_owner_stops_with_both_owners(self, apple):
        settings = {"SWIFT_VERSION": "5.0", "ARCHS": "x86_64", "IPHONEOS_DEPLOYMENT_TARGET": "12.0", "PRODUCT_BUNDLE_IDENTIFIER": "com.other", "STRIP_STYLE": "debugging"}
        # The devices of iOS build arm64 alone, so the architectures of the target never follow the machine that runs the test.
        app = apple.app({"platforms": {"apple": {"team": "ABCDE12345", "buildSettings": settings}, "ios": {"minimumSystemVersion": "17.0"}}})
        with pytest.raises(InvalidManifestError) as raised:
            apple.prepare(app, "ios")
        message = raised.value.message
        origin = apple.resolve(app).app.origin
        assert 'The key "platforms.apple.buildSettings.ARCHS" is "x86_64", while the target, or "--architecture" of the command, gives "arm64".' in message
        assert (
            f'The key "platforms.apple.buildSettings.IPHONEOS_DEPLOYMENT_TARGET" is "12.0", while the oldest system version from {origin} at "platforms.ios.minimumSystemVersion" gives "17.0".'
            in message
        )
        assert f'The key "platforms.apple.buildSettings.PRODUCT_BUNDLE_IDENTIFIER" is "com.other", while "identifier" of `{origin}` gives "com.haylen.app.tests".' in message
        assert (
            'The key "platforms.apple.buildSettings.STRIP_STYLE" is "debugging", while the Release configuration, whose apps ship without symbols and without the folders of the machine, gives "all".'
            in message
        )
        assert "SWIFT_VERSION" not in message

    def test_a_build_setting_that_repeats_its_owner_and_every_choice_of_the_app_apply(self, apple):
        settings = {
            "ARCHS": "arm64",
            "IPHONEOS_DEPLOYMENT_TARGET": "17.0",
            "TARGETED_DEVICE_FAMILY": "2, 1",
            "CODE_SIGN_IDENTITY": "Apple Distribution",
            "OTHER_LDFLAGS": ["-ObjC"],
            "OTHER_CFLAGS": "-DGAME=1",
            "ENABLE_BITCODE": False,
        }
        app = apple.app({"platforms": {"apple": {"team": "ABCDE12345", "buildSettings": settings}, "ios": {"minimumSystemVersion": "17.0"}}})
        base = AppleFixture.spec(apple.prepare(app, "ios"))["targets"]["App"]["settings"]["base"]
        assert (base["ARCHS"], base["IPHONEOS_DEPLOYMENT_TARGET"], base["TARGETED_DEVICE_FAMILY"]) == ("arm64", "17.0", "2, 1")
        assert base["CODE_SIGN_IDENTITY"] == "Apple Distribution"
        assert base["OTHER_LDFLAGS"] == ["$(inherited)", "-ObjC"]
        assert base["OTHER_CFLAGS"] == ["$(inherited)", *AppleFixture.COMPILE_OPTIONS, "-DGAME=1"]
        assert base["ENABLE_BITCODE"] is False

    def test_devices_sign_with_the_team_of_the_app(self, apple):
        app = apple.app({"platforms": {"apple": {"team": "ABCDE12345"}}})
        settings = AppleFixture.spec(apple.prepare(app, "ios"))["targets"]["App"]["settings"]["base"]
        assert settings["DEVELOPMENT_TEAM"] == "ABCDE12345"
        unsigned = apple.app({}, "unsigned")
        with pytest.raises(InvalidManifestError, match=re.escape('"platforms.apple.team"')):
            apple.prepare(unsigned, "ios")

    def test_only_an_app_for_a_device_needs_an_identifier_of_the_developer(self, apple):
        app = apple.app({"identifier": None, "platforms": {"apple": {"team": "ABCDE12345"}}})
        generated = AppManifest.load(app).identifier
        for target in ("ios-simulator", "macos", "catalyst"):
            prepared = apple.prepare(app, target)
            assert f"HAYLEN_BUNDLE_IDENTIFIER = {generated}" in (prepared.folders.project / AppleProject.CONFIG).read_text(encoding="utf-8"), target
        for target in ("ios", "tvos", "visionos"):
            with pytest.raises(InvalidManifestError, match=re.escape(f'Signing an app for a device of "{target}" needs an identifier that Apple registers for your team, and')):
                apple.prepare(app, target)

    def test_a_logo_that_xcode_leaves_out_of_the_launch_screen_stops_the_preparation(self, apple):
        app = apple.app({})
        (app / "content").mkdir(exist_ok=True)
        (app / "content" / "logo.webp").write_bytes(b"logo")
        app = apple.app({"splash": {"logo": "logo.webp"}})
        with pytest.raises(InvalidManifestError, match=r"PNG, JPEG, SVG or PDF images, so `.*logo\.webp` does not fit"):
            apple.prepare(app)

    def test_a_name_with_slashes_names_one_bundle_and_shows_as_it_is(self, apple):
        # Two slashes start a comment in an xcconfig file and one separates folders, so Xcode would cut the name or build the app into a folder of its own.
        config = (apple.prepare(apple.app({"name": "Day/Night //1"})).folders.project / AppleProject.CONFIG).read_text(encoding="utf-8")
        assert "HAYLEN_PRODUCT_NAME = Day-Night --1\n" in config
        assert "HAYLEN_DISPLAY_NAME = Day/$()Night /$()/$()1\n" in config

    def test_simulators_and_this_mac_sign_ad_hoc(self, apple):
        app = apple.app({})
        for target in ("ios-simulator", "macos", "catalyst"):
            settings = AppleFixture.spec(apple.prepare(app, target))["targets"]["App"]["settings"]["base"]
            assert settings["CODE_SIGN_IDENTITY"] == "-"
            assert "DEVELOPMENT_TEAM" not in settings

    def test_the_target_of_the_platform_builds_the_architectures_of_the_product(self, apple):
        app = apple.app({})
        spec = AppleFixture.spec(apple.prepare(app, "catalyst"))
        target = spec["targets"]["App"]
        assert target["platform"] == "iOS"
        assert target["settings"]["base"]["SUPPORTS_MACCATALYST"] == "YES"
        assert spec["options"]["deploymentTarget"] == {"iOS": "16.4"}
        visionos = AppleFixture.spec(apple.prepare(app, "visionos-simulator"))["targets"]["App"]
        assert visionos["platform"] == "visionOS"
        assert visionos["settings"]["base"]["ARCHS"] == "arm64"
        assert not any(source["path"].endswith("LaunchScreen.storyboard") for source in visionos["sources"])

    def test_the_package_ships_as_it_is_in_debug(self, apple):
        app = apple.app({})
        project = apple.prepare(app).folders.project
        assert (project / "app" / "source" / "main.lua").is_file()
        assert "#if !DEBUG" in (project / AppleProject.BOOTSTRAP).read_text(encoding="utf-8")

    def test_an_extension_builds_as_a_target_that_the_app_embeds(self, apple):
        app = apple.app({"plugins": {"shelf": {}}})
        extension = {"type": "apple.appExtension", "platforms": ["tvos"], "name": "Shelf", "kind": "appExtension", "point": "com.apple.tv-top-shelf", "sources": "shelf"}
        folder = apple.plugin(app, "shelf", {"platforms": ["tvos"], "contributions": [extension]})
        (folder / "shelf").mkdir()
        prepared = apple.prepare(app, "tvos-simulator")
        spec = AppleFixture.spec(prepared)
        assert spec["targets"]["Shelf"]["type"] == "app-extension"
        assert {"target": "Shelf", "embed": True} in spec["targets"]["App"]["dependencies"]
        assert AppleFixture.plist(prepared, "extensions/Shelf/Info.plist")["NSExtension"] == {"NSExtensionPointIdentifier": "com.apple.tv-top-shelf"}

    def test_every_target_of_a_release_ships_without_symbols(self, apple):
        app = apple.app({"plugins": {"watch": {}}})
        self.watch(apple, app)
        spec = AppleFixture.spec(apple.prepare(app))
        release = spec["settings"]["configs"]["Release"]
        assert (release["DEPLOYMENT_POSTPROCESSING"], release["STRIP_INSTALLED_PRODUCT"], release["STRIP_STYLE"]) == ("YES", "YES", "all")
        assert set(spec["targets"]) == {"App", "Watch", "WatchWidgets"}
        for target in spec["targets"].values():
            assert not release.keys() & target["settings"]["base"].keys()
            assert "configs" not in target["settings"]

    def test_devices_sign_the_extensions_with_the_team_of_the_app(self, apple):
        app = apple.app({"plugins": {"shelf": {}}, "platforms": {"apple": {"team": "ABCDE12345"}}})
        extension = {"type": "apple.appExtension", "platforms": ["tvos"], "name": "Shelf", "kind": "appExtension", "point": "com.apple.tv-top-shelf", "sources": "shelf"}
        folder = apple.plugin(app, "shelf", {"platforms": ["tvos"], "contributions": [extension]})
        (folder / "shelf").mkdir()
        settings = AppleFixture.spec(apple.prepare(app, "tvos"))["targets"]["Shelf"]["settings"]["base"]
        assert (settings["CODE_SIGN_STYLE"], settings["DEVELOPMENT_TEAM"]) == ("Automatic", "ABCDE12345")

    def watch(self, apple: AppleFixture, app, fields: dict | None = None) -> None:
        companion = {"type": "companionApp", "platforms": ["ios"], "name": "Watch", "sources": "watch", "minimumSystemVersion": "10.0", "widgets": "widgets", **(fields or {})}
        folder = apple.plugin(app, "watch", {"platforms": ["ios"], "contributions": [companion]})
        (folder / "watch").mkdir()
        (folder / "widgets").mkdir()

    def test_a_watch_app_builds_with_its_widgets_as_targets_that_the_iphone_app_embeds(self, apple):
        app = apple.app({"identifier": "com.haylen.app.notes", "plugins": {"watch": {}}, "storage": {"appGroups": ["group.com.haylen.app.notes"]}})
        self.watch(apple, app)
        prepared = apple.prepare(app)
        targets = AppleFixture.spec(prepared)["targets"]
        watch = targets["Watch"]
        assert (watch["type"], watch["platform"], watch["deploymentTarget"]) == ("application", "watchOS", "10.0")
        assert watch["settings"]["base"]["PRODUCT_BUNDLE_IDENTIFIER"] == "$(HAYLEN_BUNDLE_IDENTIFIER).watchkitapp"
        assert targets["WatchWidgets"]["settings"]["base"]["PRODUCT_BUNDLE_IDENTIFIER"] == "$(HAYLEN_BUNDLE_IDENTIFIER).watchkitapp.widgets"
        assert {"target": "Watch", "embed": True} in targets["App"]["dependencies"]
        assert {"target": "WatchWidgets", "embed": True} not in targets["App"]["dependencies"]
        assert {"target": "WatchWidgets", "embed": True} in watch["dependencies"]
        info = AppleFixture.plist(prepared, "companions/Watch/Info.plist")
        assert (info["WKApplication"], info["WKCompanionAppBundleIdentifier"]) == (True, "$(HAYLEN_BUNDLE_IDENTIFIER)")
        assert AppleFixture.plist(prepared, "companions/Watch/Widgets/Info.plist")["NSExtension"] == {"NSExtensionPointIdentifier": "com.apple.widgetkit-extension"}
        assert AppleFixture.plist(prepared, "companions/Watch/Watch.entitlements") == {"com.apple.security.application-groups": ["group.com.haylen.app.notes"]}

    def test_the_widgets_of_a_watch_take_its_entitlements_and_their_keys_and_the_watch_app_takes_the_icon_of_the_app(self, apple):
        app = apple.app({"identifier": "com.haylen.app.notes", "plugins": {"watch": {}}, "storage": {"appGroups": ["group.com.haylen.app.notes"]}})
        entitlements = {"com.apple.developer.healthkit": True}
        self.watch(apple, app, {"entitlements": entitlements, "widgetsInfoPlist": {"NSHealthShareUsageDescription": "Shows the steps of today."}})
        prepared = apple.prepare(app)

        widgets = AppleFixture.spec(prepared)["targets"]["WatchWidgets"]["settings"]["base"]
        assert Path(widgets["CODE_SIGN_ENTITLEMENTS"]).as_posix().endswith("companions/Watch/Widgets/WatchWidgets.entitlements")
        signed = AppleFixture.plist(prepared, "companions/Watch/Widgets/WatchWidgets.entitlements")
        assert signed == {"com.apple.security.application-groups": ["group.com.haylen.app.notes"], "com.apple.developer.healthkit": True}
        assert AppleFixture.plist(prepared, "companions/Watch/Widgets/Info.plist")["NSHealthShareUsageDescription"] == "Shows the steps of today."

        watch = AppleFixture.spec(prepared)["targets"]["Watch"]
        assert watch["settings"]["base"]["ASSETCATALOG_COMPILER_APPICON_NAME"] == "app-icon"
        icon = prepared.folders.project / "companions/Watch/Assets.xcassets/app-icon.appiconset"
        assert json.loads((icon / "Contents.json").read_text(encoding="utf-8"))["images"] == [{"filename": "icon-1024.png", "idiom": "universal", "platform": "watchos", "size": "1024x1024"}]
        assert (icon / "icon-1024.png").read_bytes() == (prepared.folders.project / "Assets.xcassets/app-icon.appiconset/icon-1024.png").read_bytes()

    def test_a_key_of_the_widgets_of_a_watch_that_the_extension_gives_otherwise_stops_with_both_owners(self, apple):
        app = apple.app({"plugins": {"watch": {}}})
        self.watch(apple, app, {"widgetsInfoPlist": {"NSExtension": {"NSExtensionPointIdentifier": "com.example.other"}}})
        with pytest.raises(InvalidContributionError, match=r'for the widgets of the watch and "com\.example\.other" for the plugin "watch"'):
            apple.prepare(app)

    def test_a_watch_app_needs_an_app_for_iphones(self, apple):
        app = apple.app({"plugins": {"watch": {}}, "platforms": {"ios": {"devices": ["ipad"]}}})
        self.watch(apple, app)
        with pytest.raises(InvalidContributionError, match="names iPads alone, which pair with no watch"):
            apple.prepare(app)

    def clip(self, apple: AppleFixture, app, fields: dict) -> None:
        variant = {"type": "appVariant", "platforms": ["ios"], "content": ["menu"], "invocations": ["digital"], **fields}
        apple.plugin(app, "clip", {"platforms": ["ios"], "contributions": [variant]})
        for path in ("menu/title.png", "menu/icons/cup.png", "levels/one.json", "locale/en.json", "logo.svg"):
            (app / "content" / path).parent.mkdir(parents=True, exist_ok=True)
            (app / "content" / path).write_text(path, encoding="utf-8")

    def test_an_app_clip_builds_the_code_of_the_app_with_the_content_it_keeps(self, apple):
        document = {
            "identifier": "com.haylen.app.cafe",
            "plugins": {"clip": {}},
            "splash": {"logo": "logo.svg"},
            "localization": {"folder": "locale"},
            "storage": {"appGroups": ["group.com.haylen.app.cafe"]},
        }
        app = apple.app(document)
        self.clip(apple, app, {"minimumSystemVersion": "17.0", "infoPlist": {"NSAppClip": {"NSAppClipRequestLocationConfirmation": True}}})
        prepared = apple.prepare(app)
        targets = AppleFixture.spec(prepared)["targets"]
        clip = targets["AppClip"]
        assert (clip["type"], clip["platform"], clip["deploymentTarget"]) == ("application.on-demand-install-capable", "iOS", "17.0")
        settings = clip["settings"]["base"]
        assert (settings["PRODUCT_NAME"], settings["PRODUCT_BUNDLE_IDENTIFIER"]) == ("AppClip", "$(HAYLEN_BUNDLE_IDENTIFIER).Clip")
        assert {"target": "AppClip", "embed": True} in targets["App"]["dependencies"]
        assert {"path": str(prepared.folders.project / "clip" / "app"), "type": "folder", "buildPhase": "resources"} in clip["sources"]

        kept = sorted(path.relative_to(prepared.folders.project / "clip" / "app").as_posix() for path in (prepared.folders.project / "clip" / "app").rglob("*") if path.is_file())
        assert [path for path in kept if path.startswith("content/")] == ["content/locale/en.json", "content/logo.svg", "content/menu/icons/cup.png", "content/menu/title.png"]
        assert "source/main.lua" in kept
        assert (prepared.folders.project / "app" / "content" / "levels" / "one.json").is_file()

        info = AppleFixture.plist(prepared, "clip/Info.plist")
        assert info["NSAppClip"] == {"NSAppClipRequestEphemeralUserNotification": False, "NSAppClipRequestLocationConfirmation": True}
        assert info["CFBundleIdentifier"] == AppleFixture.plist(prepared, "Info.plist")["CFBundleIdentifier"]
        assert AppleFixture.plist(prepared, "clip/AppClip.entitlements") == {
            "com.apple.security.application-groups": ["group.com.haylen.app.cafe"],
            "com.apple.developer.parent-application-identifiers": ["$(AppIdentifierPrefix)$(HAYLEN_BUNDLE_IDENTIFIER)"],
        }
        assert AppleFixture.plist(prepared, "App.entitlements")["com.apple.developer.associated-appclip-app-identifiers"] == ["$(AppIdentifierPrefix)$(HAYLEN_BUNDLE_IDENTIFIER).Clip"]

    def test_an_app_clip_keeps_only_content_that_the_app_holds_on_its_systems(self, apple):
        app = apple.app({"plugins": {"clip": {}}})
        self.clip(apple, app, {"content": ["shop"]})
        with pytest.raises(InvalidContributionError, match='keeps "shop", which names no file or folder of the content of the app'):
            apple.prepare(app)
        self.clip(apple, app, {"minimumSystemVersion": "15.0"})
        with pytest.raises(InvalidContributionError, match=r"runs on iOS 15\.0, older than the iOS"):
            apple.prepare(app)

    def test_the_url_schemes_of_plugins_join_the_url_types_of_the_info_plist(self, apple):
        app = apple.app({"plugins": {"links": {}}})
        schemes = [{"type": "urlScheme", "platforms": ["ios"], "scheme": "island"}, {"type": "urlScheme", "platforms": ["ios"], "scheme": "island-links"}]
        apple.plugin(app, "links", {"platforms": ["ios"], "contributions": schemes})
        url_types = AppleFixture.plist(apple.prepare(app), "Info.plist")["CFBundleURLTypes"]
        assert url_types == [
            {"CFBundleURLName": "$(HAYLEN_BUNDLE_IDENTIFIER).island", "CFBundleURLSchemes": ["island"]},
            {"CFBundleURLName": "$(HAYLEN_BUNDLE_IDENTIFIER).island-links", "CFBundleURLSchemes": ["island-links"]},
        ]

    def test_the_file_types_of_plugins_join_the_document_types_and_the_type_declarations_of_the_info_plist(self, apple):
        app = apple.app({"plugins": {"files": {}}})
        level = {
            "type": "fileType",
            "platforms": ["ios", "catalyst", "macos"],
            "identifier": "com.example.level",
            "name": "Island level",
            "extensions": [".level"],
            "mimeTypes": ["application/x-island-level"],
            "role": "editor",
            "owned": True,
        }
        picture = {"type": "fileType", "platforms": ["ios", "catalyst", "macos"], "identifier": "public.png", "name": "Picture", "extensions": [".png"], "mimeTypes": ["image/png"]}
        apple.plugin(app, "files", {"platforms": ["ios", "catalyst", "macos"], "contributions": [level, picture]})

        ios = AppleFixture.plist(apple.prepare(app), "Info.plist")
        assert ios["CFBundleDocumentTypes"] == [
            {"CFBundleTypeName": "Island level", "CFBundleTypeRole": "Editor", "LSItemContentTypes": ["com.example.level"], "LSHandlerRank": "Owner"},
            {"CFBundleTypeName": "Picture", "CFBundleTypeRole": "Viewer", "LSItemContentTypes": ["public.png"], "LSHandlerRank": "Alternate"},
        ]
        tags = {"public.filename-extension": ["level"], "public.mime-type": ["application/x-island-level"]}
        assert ios["UTExportedTypeDeclarations"] == [
            {"UTTypeIdentifier": "com.example.level", "UTTypeDescription": "Island level", "UTTypeConformsTo": ["public.data"], "UTTypeTagSpecification": tags}
        ]
        assert [declaration["UTTypeIdentifier"] for declaration in ios["UTImportedTypeDeclarations"]] == ["public.png"]
        assert ios["LSSupportsOpeningDocumentsInPlace"] is False

        macos = AppleFixture.plist(apple.prepare(app, "macos"), "Info.plist")
        assert len(macos["CFBundleDocumentTypes"]) == 2
        assert "LSSupportsOpeningDocumentsInPlace" not in macos
        assert "LSSupportsOpeningDocumentsInPlace" not in AppleFixture.plist(apple.prepare(app, "catalyst"), "Info.plist")

    def test_the_build_of_the_app_is_the_project_version_and_its_version_the_marketing_version(self, apple):
        built = apple.prepare(apple.app({"version": "2.4.1", "build": 37}, "built"))
        first = apple.prepare(apple.app({"version": "1.0.0"}, "first"))

        assert "MARKETING_VERSION = 2.4.1\nCURRENT_PROJECT_VERSION = 37\n" in (built.folders.project / AppleProject.CONFIG).read_text(encoding="utf-8")
        assert "MARKETING_VERSION = 1.0.0\nCURRENT_PROJECT_VERSION = 1\n" in (first.folders.project / AppleProject.CONFIG).read_text(encoding="utf-8")
