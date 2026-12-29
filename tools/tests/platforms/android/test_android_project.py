import dataclasses
import json
import re
import shutil

import pytest

from haylen.cmake.cmake_app import CMakeApp
from haylen.core.errors.incompatible_sdk_error import IncompatibleSdkError
from haylen.core.errors.invalid_contribution_error import InvalidContributionError
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.xr_runtime import XrRuntime
from haylen.platforms.android.android_contributions import AndroidContributions
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.gradle import Gradle
from tests.platforms.android.android_fixture import AndroidFixture


class AndroidProjectTest:
    def test_preparing_again_writes_nothing_and_a_deleted_project_comes_back_the_same(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"camera": {}}})
        fixture.plugin(app, "camera", {})
        product = fixture.resolve(app)

        first = fixture.prepare(product)
        files = AndroidFixture.files(first.project)
        times = {path: path.stat().st_mtime_ns for path in first.project.rglob("*") if path.is_file()}
        again = fixture.prepare(product)

        assert first.changed
        assert not again.changed
        assert {path: path.stat().st_mtime_ns for path in again.project.rglob("*") if path.is_file()} == times

        shutil.rmtree(first.project)
        rebuilt = fixture.prepare(product)
        assert rebuilt.changed
        assert AndroidFixture.files(rebuilt.project) == files
        assert rebuilt.state.output == first.state.output

    def test_one_project_per_abi_and_only_those_abis_in_the_apk(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({})

        every = fixture.resolve(app)
        two = fixture.resolve(app, architectures=("arm64-v8a", "x86_64"))
        script = (fixture.prepare(two).project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

        assert [project.target.abi for project in every.projects] == list(AndroidNdk.ABIS)
        assert [project.target.abi for project in two.projects] == ["arm64-v8a", "x86_64"]
        assert 'abiFilters += listOf("arm64-v8a", "x86_64")' in script

    def test_the_identity_of_the_app_reaches_the_scripts_and_the_manifest(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        document = {
            "name": "@Tiny & Island",
            "version": "2.4.1",
            "build": 12,
            "orientation": "portrait",
            "window": {"statusBar": "dark", "navigationBar": True},
            "platforms": {"android": {"minimumSystemVersion": "29"}},
        }
        project = fixture.prepare(fixture.resolve(fixture.app(document))).project
        script = (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert 'applicationId = "com.haylen.app.tests"' in script
        assert 'versionName = "2.4.1"' in script
        assert "versionCode = 12" in script
        assert "minSdk = 29" in script
        assert f'ndkVersion = "{AndroidNdk.VERSION}"' in script
        assert 'android:label="\\@Tiny &amp; Island"' in manifest
        assert 'android:screenOrientation="sensorPortrait"' in manifest
        assert 'android:value="dark"' in manifest
        assert 'android:name="dev.haylen.navigationBar"\n                android:value="true"' in manifest
        assert 'android:value="haylen-app"' in manifest
        assert "{{" not in script + manifest

    def test_the_application_takes_the_category_that_android_has(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        manifests = {}
        for category in ("music", "education", None):
            name = category or "uncategorized"
            document = {"category": category} if category else {}
            project = fixture.prepare(fixture.resolve(fixture.app(document, name)), f"{name}-product").project
            manifests[category] = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert 'android:appCategory="audio"' in manifests["music"]
        assert "android:appCategory" not in manifests["education"]
        assert "android:appCategory" not in manifests[None]

    def test_the_wrapper_downloads_the_pinned_gradle_with_its_hash(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        project = fixture.prepare(fixture.resolve(fixture.app({}))).project
        properties = (project / "gradle" / "wrapper" / "gradle-wrapper.properties").read_text(encoding="utf-8").splitlines()

        assert f"distributionUrl=https\\://services.gradle.org/distributions/gradle-{Gradle.VERSION}-bin.zip" in properties
        assert f"distributionSha256Sum={Gradle.SHA256}" in properties

    def test_the_manifest_section_adds_and_removes_permissions_and_sets_attributes(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        manifest = {
            "permissions": ["android.permission.CAMERA"],
            "removedPermissions": ["android.permission.VIBRATE"],
            "applicationAttributes": {"allowBackup": "false", "icon": "@mipmap/own", "largeHeap": "true"},
        }
        project = fixture.prepare(fixture.resolve(fixture.app({"platforms": {"android": {"manifest": manifest}}}))).project
        text = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert '<uses-permission android:name="android.permission.CAMERA" />' in text
        assert '<uses-permission android:name="android.permission.VIBRATE" tools:node="remove" />' in text
        assert '<uses-permission android:name="android.permission.INTERNET" />' in text
        assert 'android:icon="@mipmap/own"' in text
        assert text.count("android:allowBackup=") == 1
        assert 'android:allowBackup="false"' in text
        assert 'android:largeHeap="true"' in text

    def test_the_profilers_of_a_connected_computer_read_the_app_unless_it_says_no(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        manifests = {}
        for name, section in {"default": {}, "closed": {"profileable": False}}.items():
            project = fixture.prepare(fixture.resolve(fixture.app({"platforms": {"android": {"manifest": section}}}, name)), name).project
            manifests[name] = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert '<profileable android:shell="true"' in manifests["default"]
        assert "<profileable" not in manifests["closed"]

    def test_the_manifest_declares_what_the_loader_of_openxr_needs_only_when_the_app_reaches_openxr(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        plain = (fixture.prepare(fixture.resolve(fixture.app({}, "plain")), "plain").project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert "org.khronos.openxr" not in plain
        assert "android.hardware.vr.headtracking" not in plain

        project = fixture.prepare(
            fixture.resolve(fixture.app({"xr": {"openXr": True}, "platforms": {"android": {"manifest": {"removedPermissions": ["org.khronos.openxr.permission.OPENXR_SYSTEM"]}}}}))
        ).project
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert '<uses-permission android:name="org.khronos.openxr.permission.OPENXR" />' in manifest
        assert '<uses-permission android:name="org.khronos.openxr.permission.OPENXR_SYSTEM" tools:node="remove" />' in manifest
        assert '<provider android:authorities="org.khronos.openxr.runtime_broker;org.khronos.openxr.system_runtime_broker" />' in manifest
        assert '<action android:name="org.khronos.openxr.OpenXRRuntimeService" />' in manifest
        assert '<uses-feature android:name="android.software.xr.api.openxr" android:required="false" />' in manifest
        assert '<uses-feature android:name="android.hardware.vr.headtracking" android:required="false" />' in manifest
        assert '<uses-native-library android:name="libopenxr.google.so" android:required="false" />' in manifest

    def test_an_app_that_reaches_openxr_stops_on_an_sdk_without_the_runtime_openxr(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        slices = tuple(dataclasses.replace(entry, xr_runtimes=XrRuntime.WINDOW) for entry in fixture.sdk.slices)
        fixture.sdk = dataclasses.replace(fixture.sdk, slices=slices)
        product = fixture.resolve(fixture.app({"xr": {"openXr": True}}))
        with pytest.raises(IncompatibleSdkError, match=re.escape('holds no XR runtime "openXr" for "android", which "xr.openXr" of')):
            fixture.prepare(product)

    def test_the_url_schemes_of_plugins_open_the_link_activity_of_the_links_library(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        plain = fixture.prepare(fixture.resolve(fixture.app({}, "plain")), "plain").project
        assert 'android:name="dev.haylen.HaylenLinkActivity"' not in (plain / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert "haylen-links" not in (plain / "app" / "build.gradle.kts").read_text(encoding="utf-8")

        app = fixture.app({"plugins": {"links": {}}})
        fixture.plugin(app, "links", {"contributions": [{"type": "urlScheme", "platforms": ["android"], "scheme": "island"}]})
        project = fixture.prepare(fixture.resolve(app)).project
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert 'android:name="dev.haylen.HaylenLinkActivity"' in manifest
        assert '<data android:scheme="island" />' in manifest
        assert 'implementation("dev.haylen:haylen-links:' in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

    def test_the_file_types_of_plugins_open_the_link_activity_with_the_content_of_their_mime_types(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"files": {}}})
        level = {
            "type": "fileType",
            "platforms": ["android"],
            "identifier": "com.example.level",
            "name": "Island level",
            "extensions": [".level"],
            "mimeTypes": ["application/x-island-level", "application/octet-stream"],
        }
        fixture.plugin(app, "files", {"contributions": [level]})
        project = fixture.prepare(fixture.resolve(app)).project

        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert 'android:name="dev.haylen.HaylenLinkActivity"' in manifest
        assert '<data android:scheme="content" />' in manifest
        assert '<data android:mimeType="application/x-island-level" />' in manifest
        assert '<data android:mimeType="application/octet-stream" />' in manifest
        assert "android.intent.category.BROWSABLE" not in manifest
        assert 'implementation("dev.haylen:haylen-links:' in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

    def test_the_manifest_declares_the_provider_that_starts_plugins_only_for_plugin_classes(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        without_class = fixture.app({"plugins": {"links": {}}}, "without-class")
        fixture.plugin(without_class, "links", {})
        plain = fixture.prepare(fixture.resolve(without_class), "without-class").project
        assert "dev.haylen.HaylenPluginProvider" not in (plain / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        with_class = fixture.app({"plugins": {"links": {}}}, "with-class")
        fixture.plugin(with_class, "links", {}, "com.haylen.plugins.links.LinksPlugin")
        project = fixture.prepare(fixture.resolve(with_class), "with-class").project
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert 'android:name="dev.haylen.HaylenPluginProvider"' in manifest
        assert 'android:authorities="${applicationId}.haylen-plugins"' in manifest

    def test_lua_and_cpp_apps_with_the_same_plugin_get_the_same_plugin_parts(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        plugin = {
            "parameters": {"scheme": {"type": "string", "default": "kit", "description": "The scheme."}},
            "contributions": [
                {"type": "android.manifestPlaceholder", "platforms": ["android"], "name": "kitScheme", "value": "${scheme}"},
                {"type": "android.mavenRepository", "platforms": ["android"], "url": "https://maven.example.com/kit"},
            ],
        }
        lua = fixture.app({"plugins": {"kit": {"parameters": {"scheme": "game"}}}}, "lua")
        cpp = fixture.app({"kind": "cpp", "cpp": {"sources": ["src"]}, "plugins": {"kit": {"parameters": {"scheme": "game"}}}}, "cpp")
        (cpp / "src").mkdir()
        for app in (lua, cpp):
            fixture.plugin(app, "kit", plugin)

        lua_parts = AndroidProjectTest.plugin_parts(fixture.prepare(fixture.resolve(lua), "lua-product").project)
        cpp_parts = AndroidProjectTest.plugin_parts(fixture.prepare(fixture.resolve(cpp), "cpp-product").project)

        assert lua_parts == cpp_parts
        assert json.loads(lua_parts[1]) == {"plugins": [{"id": "kit", "version": "1.0.0", "parameters": {"scheme": "game"}}]}
        assert '            "kitScheme" to "game",' in lua_parts[2]

    def test_the_permissions_of_the_plugins_join_the_manifest_under_their_conditions(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app(
            {"plugins": {"car-app": {"parameters": {"category": "navigation"}}, "photos": {}}, "platforms": {"android": {"manifest": {"removedPermissions": ["android.permission.CAMERA"]}}}}
        )
        templates = {"type": "android.permissions", "platforms": ["android"], "permissions": ["androidx.car.app.NAVIGATION_TEMPLATES", "androidx.car.app.ACCESS_SURFACE"]}
        cluster = {"all": [{"parameter": "category", "equals": "navigation"}, {"parameter": "cluster", "equals": True}]}
        parameters = {
            "category": {"type": "string", "description": "The category."},
            "cluster": {"type": "boolean", "default": False, "description": "Whether the app shows the instrument cluster."},
        }
        fixture.plugin(
            app,
            "car-app",
            {
                "parameters": parameters,
                "contributions": [
                    {**templates, "when": {"parameter": "category", "equals": "navigation"}},
                    {"type": "android.permissions", "platforms": ["android"], "permissions": ["androidx.car.app.MAP_TEMPLATES"], "when": cluster},
                    {"type": "android.permissions", "platforms": ["android"], "permissions": [{"name": "android.permission.READ_MEDIA_IMAGES", "maxSdkVersion": 33}]},
                ],
            },
        )
        photos = [{"name": "android.permission.READ_MEDIA_IMAGES", "maxSdkVersion": 34}, "android.permission.CAMERA"]
        fixture.plugin(app, "photos", {"contributions": [{"type": "android.permissions", "platforms": ["android"], "permissions": photos}]})

        resolved = fixture.resolve(app)
        manifest = (fixture.prepare(resolved).project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert '<uses-permission android:name="androidx.car.app.NAVIGATION_TEMPLATES" />' in manifest
        assert '<uses-permission android:name="androidx.car.app.ACCESS_SURFACE" />' in manifest
        assert "MAP_TEMPLATES" not in manifest
        assert manifest.count("READ_MEDIA_IMAGES") == 1
        assert '<uses-permission android:name="android.permission.READ_MEDIA_IMAGES" android:maxSdkVersion="34" />' in manifest
        assert '<uses-permission android:name="android.permission.CAMERA" tools:node="remove" />' in manifest
        conditions = [(condition.owner, condition.condition.describe(), condition.holds) for condition in resolved.primary.conditions]
        assert conditions == [
            ("car-app", 'The parameter "category" is "navigation".', True),
            ("car-app", 'The parameter "category" is "navigation" and the parameter "cluster" is true.', False),
        ]

    def test_only_a_plugin_that_asks_turns_on_the_desugaring_of_the_core_library_at_the_version_that_the_engine_pins(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"online": {}}})
        fixture.plugin(app, "online", {"contributions": [{"type": "android.coreLibraryDesugaring", "platforms": ["android"]}]})
        resolved = fixture.resolve(app)
        project = fixture.prepare(resolved).project
        script = (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        verification = (project / "gradle" / "verification-metadata.xml").read_text(encoding="utf-8")
        version = AndroidContributions.version("desugarJdkLibs")

        assert "        isCoreLibraryDesugaringEnabled = true" in script
        assert f'    coreLibraryDesugaring("com.android.tools:desugar_jdk_libs:{version}")' in script
        assert f'<component group="com.android.tools" name="desugar_jdk_libs" version="{version}">' in verification
        assert f'<component group="com.android.tools" name="desugar_jdk_libs_configuration" version="{version}">' in verification
        assert [contribution.owners for contribution in resolved.primary.of_type(AndroidContributions.DESUGARING)] == [("online",)]

        plain = (fixture.prepare(fixture.resolve(fixture.app({}, "plain")), "plain").project / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        assert "Desugaring" not in plain
        assert "desugar_jdk_libs" not in plain

    def test_an_app_without_plugins_declares_only_the_normal_permissions_of_the_engine(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        manifest = (fixture.prepare(fixture.resolve(fixture.app({}))).project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert re.findall(r'<uses-permission android:name="([^"]+)"', manifest) == ["android.permission.INTERNET", "android.permission.ACCESS_NETWORK_STATE", "android.permission.VIBRATE"]
        assert "<service" not in manifest
        assert "<receiver" not in manifest

    def test_the_module_of_a_plugin_reaches_the_modules_of_the_plugins_it_depends_on(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"camera": {}, "permissions": {}, "theme": {}}})
        fixture.plugin(app, "permissions", {})
        fixture.plugin(app, "theme", {})
        fixture.plugin(app, "camera", {"dependencies": {"permissions": "1.0.0", "theme": "1.0.0"}})

        files = AndroidFixture.files(fixture.prepare(fixture.resolve(app)).project)
        script = files["plugins/camera/build.gradle.kts"].decode()

        assert script.startswith('android {\n    namespace = "com.haylen.plugins.camera"\n}\n')
        assert script.endswith('dependencies {\n    api(project(":plugins:permissions"))\n    api(project(":plugins:theme"))\n}\n')
        assert files["plugins/permissions/build.gradle.kts"] == (app / "plugins" / "permissions" / "android" / "build.gradle.kts").read_bytes()

    def test_a_plugin_with_the_name_of_the_app_module_has_a_module_of_its_own(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"app": {}}})
        fixture.plugin(app, "app", {})

        project = fixture.prepare(fixture.resolve(app)).project

        included = [line for line in (project / "settings.gradle.kts").read_text(encoding="utf-8").splitlines() if line.startswith(("include(", "project("))]
        assert included == ['include(":app")', 'include(":plugins:app")']
        assert 'implementation(project(":plugins:app"))' in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

    @staticmethod
    def plugin_parts(project) -> tuple:
        """The files of the plugin modules, the list of the plugins of the runtime and the lines of the scripts that name the plugin."""
        files = AndroidFixture.files(project)
        scripts = files["settings.gradle.kts"].decode() + files["app/build.gradle.kts"].decode()
        modules = {name: content for name, content in files.items() if name.startswith("plugins/")}
        return modules, files["app/src/main/assets/haylen-plugins.json"], [line for line in scripts.splitlines() if "kit" in line.lower()]

    def test_the_plugins_file_lists_the_native_plugins_in_load_order_with_their_values_and_classes(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"store": {"parameters": {"sandbox": True}}, "sounds": {}, "accounts": {}}})
        server = {"server": {"type": "string", "default": "accounts.example.com", "description": "The server."}}
        fixture.plugin(app, "accounts", {"version": "2.0.0", "parameters": server}, "com.haylen.plugins.accounts.AccountsPlugin")
        fixture.tooling.plugin(app, "sounds", {"platforms": ["android"], "dependencies": {"accounts": "2.0"}})
        sandbox = {"sandbox": {"type": "boolean", "default": False, "description": "Sandbox."}}
        fixture.plugin(app, "store", {"version": "1.1.0", "dependencies": {"accounts": "2.0"}, "parameters": sandbox}, "com.haylen.plugins.store.StorePlugin")

        project = fixture.prepare(fixture.resolve(app)).project
        written = json.loads((project / "app" / "src" / "main" / "assets" / "haylen-plugins.json").read_text(encoding="utf-8"))

        assert written == {
            "plugins": [
                {"id": "accounts", "version": "2.0.0", "parameters": {"server": "accounts.example.com"}, "class": "com.haylen.plugins.accounts.AccountsPlugin"},
                {"id": "store", "version": "1.1.0", "parameters": {"sandbox": True}, "class": "com.haylen.plugins.store.StorePlugin"},
            ]
        }

    def test_the_maven_repositories_of_plugins_reach_the_project_once_and_in_order(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"ads": {}, "maps": {}}})
        for identifier, urls in (("ads", ["https://maven.ads.example/releases", "https://maven.shared.example"]), ("maps", ["https://maven.shared.example"])):
            fixture.plugin(app, identifier, {"contributions": [{"type": "android.mavenRepository", "platforms": ["android"], "url": url} for url in urls]})

        project = fixture.prepare(fixture.resolve(app)).project

        for name in ("settings.gradle.kts", "build.gradle.kts"):
            lines = [line.strip() for line in (project / name).read_text(encoding="utf-8").splitlines() if "maven { url" in line]
            assert lines == ['maven { url = uri("https://maven.ads.example/releases") }', 'maven { url = uri("https://maven.shared.example") }']

    def test_plugin_files_and_app_files_reach_the_project(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"cloud": {"parameters": {"services": "config/services.json"}}}, "platforms": {"android": {"files": {"app/src/main/res/drawable/banner.xml": "art/banner.xml"}}}})
        (app / "config").mkdir()
        (app / "config" / "services.json").write_text("{}", encoding="utf-8")
        (app / "art").mkdir()
        (app / "art" / "banner.xml").write_text("<vector />", encoding="utf-8")
        plugin = fixture.plugin(
            app,
            "cloud",
            {
                "parameters": {"services": {"type": "file", "description": "The services file."}},
                "contributions": [
                    {"type": "android.projectFile", "platforms": ["android"], "file": "${services}", "destination": "app/services.json"},
                    {"type": "android.projectFile", "platforms": ["android"], "file": "proguard.txt", "destination": "app/cloud-rules.txt"},
                ],
            },
        )
        (plugin / "proguard.txt").write_text("-keep class cloud.**", encoding="utf-8")

        project = fixture.prepare(fixture.resolve(app)).project

        assert (project / "app" / "services.json").read_text(encoding="utf-8") == "{}"
        (app / "config" / "services.json").write_text('{"project": 2}', encoding="utf-8")
        fixture.prepare(fixture.resolve(app))
        assert (project / "app" / "services.json").read_text(encoding="utf-8") == '{"project": 2}'
        assert (project / "app" / "cloud-rules.txt").read_text(encoding="utf-8") == "-keep class cloud.**"
        assert (project / "app" / "src" / "main" / "res" / "drawable" / "banner.xml").read_text(encoding="utf-8") == "<vector />"

    def test_a_plugin_file_never_replaces_a_generated_file(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"rogue": {}}})
        plugin = fixture.plugin(app, "rogue", {"contributions": [{"type": "android.projectFile", "platforms": ["android"], "file": "build.txt", "destination": "app/build.gradle.kts"}]})
        (plugin / "build.txt").write_text("", encoding="utf-8")

        with pytest.raises(InvalidContributionError, match=re.escape('places "app/build.gradle.kts" in the Android project, which the project generates itself')):
            fixture.prepare(fixture.resolve(app))

    def test_two_prebuilt_libraries_share_a_dependency_only_as_the_same_file(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"native": {name: {"files": {"android": f"native/{name}"}} for name in ("physics", "voice")}})
        for name in ("physics", "voice"):
            folder = app / "native" / name / "arm64-v8a"
            folder.mkdir(parents=True)
            (folder / f"lib{name}.so").write_bytes(name.encode())
            (folder / "libc++_shared.so").write_bytes(b"runtime")

        project = fixture.prepare(fixture.resolve(app, architectures=("arm64-v8a",))).project
        assert (project / "app" / "src" / "main" / "jniLibs" / "arm64-v8a" / "libc++_shared.so").read_bytes() == b"runtime"

        (app / "native" / "voice" / "arm64-v8a" / "libc++_shared.so").write_bytes(b"another runtime")
        with pytest.raises(InvalidManifestError, match=re.escape('two different files "libc++_shared.so" for "arm64-v8a"')):
            fixture.prepare(fixture.resolve(app, architectures=("arm64-v8a",)))

    def test_a_cpp_app_compiles_its_library_against_the_sdk_of_each_abi(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"kind": "cpp", "cpp": {"sources": ["src"], "definitions": ["GAME=1"]}, "native": {"physics": {"cmake": "physics", "platforms": ["android"]}}})
        (app / "src").mkdir()
        (app / "src" / "App.cpp").write_text("", encoding="utf-8")
        (app / "physics").mkdir()
        (app / "physics" / "CMakeLists.txt").write_text("", encoding="utf-8")

        project = fixture.prepare(fixture.resolve(app, architectures=("arm64-v8a",))).project
        cmake = (project / "native" / "CMakeLists.txt").read_text(encoding="utf-8")
        script = (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert f"set({CMakeApp.text('HAYLEN_SDK_arm64-v8a')} {CMakeApp.text((fixture.sdk.folder / 'abis/arm64-v8a/lib/cmake/haylen').as_posix())})" in cmake
        assert f"haylen_add_app(haylen-app CPP SOURCES {CMakeApp.text((app / 'src' / 'App.cpp').as_posix())} CONTENT" in cmake
        assert f"target_compile_definitions(haylen-app PRIVATE {CMakeApp.text('GAME=1')})" in cmake
        assert "add_subdirectory(" in cmake
        # The native libraries compile with the maps of the folders of the machine, which the project gives before it adds them.
        assert cmake.index(f"[[-ffile-prefix-map={app.resolve().as_posix()}/=app/]]") < cmake.index("add_subdirectory(")
        assert "BOOTSTRAP" not in cmake
        assert 'targets += listOf("haylen-app", "physics")' in script
        assert '"-DCMAKE_CXX_SCAN_FOR_MODULES=OFF"' in script
        assert 'android:value="haylen-app"' in manifest

    def test_a_cpp_app_with_objective_c_sources_fails_before_gradle_compiles_them(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"kind": "cpp", "cpp": {"sources": ["src"]}})
        (app / "src").mkdir()
        (app / "src" / "App.cpp").write_text("", encoding="utf-8")
        (app / "src" / "Bridge.mm").write_text("", encoding="utf-8")

        with pytest.raises(InvalidManifestError, match=re.escape("names the Objective-C files `")):
            fixture.prepare(fixture.resolve(app, architectures=("arm64-v8a",)))

    def test_a_lua_debug_app_compiles_its_own_library_with_its_native_libraries(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"native": {"physics": {"cmake": "physics", "platforms": ["android"]}}})
        (app / "physics").mkdir()
        (app / "physics" / "CMakeLists.txt").write_text("", encoding="utf-8")
        project = fixture.prepare(fixture.resolve(app)).project

        assert 'targets += listOf("haylen-app", "physics")' in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        assert 'haylen_add_app(haylen-app LUA CONTENT "${CMAKE_CURRENT_LIST_DIR}/../app/src/main/assets/app")' in (project / "native" / "CMakeLists.txt").read_text(encoding="utf-8")
        assert "    return {};" in (project / "native" / "HaylenAppPlugins.cpp").read_text(encoding="utf-8")
        assert "void AppNativeLibraries::add(NativeLibraries&) {}" in (project / "native" / "HaylenAppNativeLibraries.cpp").read_text(encoding="utf-8")

    def test_the_library_of_the_app_links_the_engine_parts_of_the_plugins_and_lists_them(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"camera-kit": {}}})
        camera = fixture.tooling.plugin(app, "camera-kit", {"platforms": ["android"], "parts": {"lua": {}, "engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}})
        (camera / "engine").mkdir()
        (camera / "engine" / "CMakeLists.txt").write_text("", encoding="utf-8")

        project = fixture.prepare(fixture.resolve(app)).project
        cmake = (project / "native" / "CMakeLists.txt").read_text(encoding="utf-8")
        listed = (project / "native" / "HaylenAppPlugins.cpp").read_text(encoding="utf-8")

        assert 'target_sources(haylen-app PRIVATE "${CMAKE_CURRENT_LIST_DIR}/HaylenAppPlugins.cpp" "${CMAKE_CURRENT_LIST_DIR}/HaylenAppNativeLibraries.cpp")' in cmake
        assert f"  add_subdirectory([[{(camera.resolve() / 'engine').as_posix()}]] [[haylen-plugins/camera-kit]])" in cmake
        assert "target_link_libraries(haylen-app PRIVATE haylen-plugin-camera-kit)" in cmake
        assert '{"camera-kit", &haylen_plugin_camera_kit}' in listed

    def test_the_package_ships_in_the_assets_with_its_index(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"kit": {}}})
        fixture.plugin(app, "kit", {})

        assets = fixture.prepare(fixture.resolve(app)).project / "app" / "src" / "main" / "assets" / "app"

        assert json.loads((assets / "haylen-package-index.json").read_text(encoding="utf-8")) == ["haylen.json", "plugins/kit/plugin.json", "plugins/kit/source/init.lua", "source/main.lua"]
        assert (assets / "plugins" / "kit" / "source" / "init.lua").is_file()

    def test_the_splash_of_the_app_replaces_the_one_of_the_engine(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"splash": {"background": "#102030", "darkBackground": "#80405060", "logo": "logo.png"}})
        (app / "content" / "logo.png").write_bytes(b"png")

        resources = fixture.prepare(fixture.resolve(app)).project / "app" / "src" / "main" / "res"

        assert "#FF102030" in (resources / "values" / "haylen_splash.xml").read_text(encoding="utf-8")
        assert "#80405060" in (resources / "values-night" / "haylen_splash.xml").read_text(encoding="utf-8")
        assert (resources / "drawable" / "haylen_splash_logo.png").read_bytes() == b"png"

    @pytest.mark.parametrize(("identifier", "reason"), [("com.my-studio.game", "is no application id of Android"), ("com.example.new", 'Java reserves the word "new"')])
    def test_an_identifier_that_android_refuses_stops_the_preparation(self, tmp_path, identifier, reason):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"identifier": identifier})

        with pytest.raises(UnsupportedTargetError, match=reason):
            fixture.prepare(fixture.resolve(app))
