import re
import zipfile

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.build_product import BuildProduct
from haylen.model.package_request import PackageRequest
from haylen.model.product_component import ProductComponent
from haylen.platforms.android.android_apk import AndroidApk
from haylen.platforms.android.android_module_manifest import AndroidModuleManifest
from haylen.platforms.android.android_verifier import AndroidVerifier
from tests.platforms.android.android_fixture import AndroidFixture
from tests.support.native_binaries import NativeBinaries


class AndroidFormFactorTest:
    @staticmethod
    def manifest(fixture: AndroidFixture, document: dict, profile: str | None, name: str = "app") -> str:
        project = fixture.prepare(fixture.resolve(fixture.app(document, name), profile=profile), name).project
        return (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

    @staticmethod
    def outcomes(report) -> dict[str, list[tuple[str, str]]]:
        found: dict[str, list[tuple[str, str]]] = {}
        for check in report.checks:
            found.setdefault(check.name, []).append((check.outcome.value, check.detail))
        return found

    def test_a_profile_of_the_format_wear_builds_the_app_for_watches_alone(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"profiles": {"watch": {"formats": ["wear"]}}})
        project = fixture.prepare(fixture.resolve(app, profile="watch")).project
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert '<uses-feature android:name="android.hardware.type.watch" android:required="true" />' in manifest
        assert 'android:name="com.google.android.wearable.standalone"' in manifest
        assert re.findall(r'<uses-permission android:name="([^"]+)"', manifest) == [
            "android.permission.INTERNET",
            "android.permission.ACCESS_NETWORK_STATE",
            "android.permission.VIBRATE",
            "android.permission.WAKE_LOCK",
        ]
        assert "leanback" not in manifest.lower()
        assert "android:banner" not in manifest
        assert '<category android:name="android.intent.category.LAUNCHER" />' in manifest
        assert 'implementation("dev.haylen:haylen-wear:' in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

    def test_the_build_for_phones_keeps_the_tv_and_carries_no_library_of_watches(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"profiles": {"store": {"formats": ["bundle"]}}})
        project = fixture.prepare(fixture.resolve(app, profile="store")).project
        manifest = (project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")

        assert '<category android:name="android.intent.category.LEANBACK_LAUNCHER" />' in manifest
        assert 'android:banner="@drawable/banner"' in manifest
        assert "android.hardware.type" not in manifest
        assert "haylen-wear" not in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

    def test_the_builds_for_watches_and_cars_take_version_codes_of_their_own(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        document = {"build": 12, "profiles": {"store": {"formats": ["bundle"]}, "watch": {"formats": ["wear"]}, "car": {"formats": ["automotive"]}}}
        app = fixture.app(document)
        for profile, code in {"store": 12, "watch": 700000012, "car": 1400000012}.items():
            project = fixture.prepare(fixture.resolve(app, profile=profile)).project
            assert f"versionCode = {code}\n" in (project / "app" / "build.gradle.kts").read_text(encoding="utf-8")

        high = fixture.app({**document, "build": 700000000}, "high")
        assert "versionCode = 700000000\n" in (fixture.prepare(fixture.resolve(high, profile="store")).project / "app" / "build.gradle.kts").read_text(encoding="utf-8")
        with pytest.raises(InvalidManifestError, match=r'The "build" of `.*` is 700000000, while an app with a build for the watches of Wear OS takes one below 700000000'):
            fixture.prepare(fixture.resolve(high, profile="watch"))

    def test_a_car_lists_a_media_app_through_its_service_and_not_through_the_activity(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        game = AndroidFormFactorTest.manifest(fixture, {"profiles": {"car": {"formats": ["automotive"]}}}, "car", "game")
        assert '<uses-feature android:name="android.hardware.type.automotive" android:required="true" />' in game
        assert '<category android:name="android.intent.category.LAUNCHER" />' in game
        assert "LEANBACK_LAUNCHER" not in game

        app = fixture.app({"plugins": {"music": {}}, "profiles": {"car": {"formats": ["automotive"]}}}, "music")
        plugin = fixture.plugin(app, "music", {})
        service = '<manifest xmlns:android="http://schemas.android.com/apk/res/android">\n    <application>\n        <service android:name=".MusicService" android:exported="true">\n            <intent-filter>\n                <action android:name="android.media.browse.MediaBrowserService" />\n            </intent-filter>\n        </service>\n    </application>\n</manifest>\n'
        (plugin / "android" / "src" / "main" / "AndroidManifest.xml").write_text(service, encoding="utf-8")
        media = (fixture.prepare(fixture.resolve(app, profile="car"), "music").project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        assert "android.intent.category.LAUNCHER" not in media
        assert 'android:name="dev.haylen.HaylenActivity"' in media

    def test_a_car_lists_an_app_of_templates_through_the_activity_of_its_plugin(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        category = {"category": "androidx.car.app.category.POI"}
        profiles = {name: {"formats": ["automotive"], "parameters": {"templates": parameters}} for name, parameters in {"plain": {}, "poi": {**category, "launcher": True}, "hidden": category}.items()}
        app = fixture.app({"plugins": {"templates": {}}, "profiles": profiles})
        service = '<service android:name="com.haylen.plugins.templates.CarService" android:exported="true"><intent-filter><action android:name="androidx.car.app.CarAppService" /><category android:name="${category}" /></intent-filter></service>'
        activity = '<activity android:name="androidx.car.app.activity.CarAppActivity" android:exported="true"><intent-filter><action android:name="android.intent.action.MAIN" /><category android:name="android.intent.category.LAUNCHER" /></intent-filter></activity>'
        contributions = [
            {"type": "android.manifest", "platforms": ["android"], "when": {"parameter": parameter, **test}, "application": {"children": [child]}}
            for parameter, test, child in (("category", {}, service), ("launcher", {"equals": True}, activity))
        ]
        parameters = {
            "category": {"type": "string", "description": "The category of the car app."},
            "launcher": {"type": "boolean", "default": False, "description": "Whether the car lists the templates."},
        }
        fixture.plugin(app, "templates", {"parameters": parameters, "contributions": contributions})

        listed = {}
        for profile in ("plain", "poi"):
            project = fixture.prepare(fixture.resolve(app, profile=profile), profile).project
            root = AndroidModuleManifest.root(project / "app")
            listed[profile] = [element.get(f"{AndroidModuleManifest.ANDROID}name") for element in root.iter("activity") if AndroidModuleManifest.has_launcher(element)]
        assert listed == {"plain": ["dev.haylen.HaylenActivity"], "poi": ["androidx.car.app.activity.CarAppActivity"]}

        with pytest.raises(InvalidManifestError, match=r'no plugin adds the activity of the templates to the launcher of the car.*the profile "hidden" gives the plugin'):
            fixture.prepare(fixture.resolve(app, profile="hidden"), "hidden")

    def test_one_profile_builds_for_one_kind_of_device(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"profiles": {"both": {"formats": ["wear", "automotive"]}}})
        with pytest.raises(InvalidManifestError, match=r'"profiles.both.formats" of `.*` names the Android formats "wear" and "automotive"'):
            fixture.prepare(fixture.resolve(app, profile="both"))

        optional = fixture.app({"profiles": {"watch": {"formats": ["wear"]}}, "platforms": {"android": {"manifest": {"features": {"android.hardware.type.watch": False}}}}}, "optional")
        with pytest.raises(InvalidManifestError, match=r'"platforms.android.manifest.features.android.hardware.type.watch" of `.*` is false, while the format "wear" of the profile "watch"'):
            fixture.prepare(fixture.resolve(optional, profile="watch"), "optional")

    def test_a_build_packages_only_in_the_format_of_its_devices(self, tmp_path):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"profiles": {"watch": {"formats": ["wear"]}}})
        phones = fixture.prepare(fixture.resolve(app), "phones")
        watches = fixture.prepare(fixture.resolve(app, profile="watch"), "watches")
        output = tmp_path / "dist"

        with pytest.raises(
            InvalidOptionError, match=r'The format "wear" packages a build for the watches of Wear OS, while this build runs on phones, tablets and Android TV and packages in the format "bundle"'
        ):
            fixture.backend.package(BuildProduct(prepared=phones, path=tmp_path / "app.apk", kind="apk", components=(), auxiliary=()), PackageRequest("wear", output, {}))
        with pytest.raises(InvalidOptionError, match=r'The format "bundle" packages a build for phones, tablets and Android TV, while this build runs on the watches of Wear OS'):
            fixture.backend.package(BuildProduct(prepared=watches, path=tmp_path / "app.apk", kind="apk", components=(), auxiliary=()), PackageRequest("bundle", output, {}))

    def test_the_verification_of_a_build_for_watches_needs_what_watches_read(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"profiles": {"watch": {"formats": ["wear"]}}})
        merged = {"activity": {"dev.haylen.HaylenActivity"}, "uses-permission": {"android.permission.WAKE_LOCK"}, "meta-data": {"com.google.android.wearable.standalone"}}
        required: set[str] = set()
        monkeypatch.setattr(AndroidApk, "manifest", lambda apk, context: merged)
        monkeypatch.setattr(AndroidApk, "required_features", lambda apk, context: required)
        prepared = fixture.prepare(fixture.resolve(app, architectures=("arm64-v8a",), profile="watch"))
        apk = tmp_path / "watch.apk"
        with zipfile.ZipFile(apk, "w") as archive:
            archive.writestr("lib/arm64-v8a/libhaylen-app.so", NativeBinaries.elf(AndroidFixture.NATIVES, libraries=("libandroid.so", "liblog.so", "libc.so")))
        components = tuple(ProductComponent(target=project.target, path=apk, kind="abi") for project in prepared.product.projects)
        product = BuildProduct(prepared=prepared, path=apk, kind="apk", components=components, auxiliary=())

        outcomes = AndroidFormFactorTest.outcomes(AndroidVerifier(fixture.context).verify(product))
        assert outcomes["manifest"] == [("failed", 'The format "wear" needs the meta-data "dev.haylen.ambient", which the merged manifest of the built app lacks.')]
        assert outcomes["devices"] == [
            (
                "failed",
                'The merged manifest of the built app does not require "android.hardware.type.watch", so Google Play would offer the bundle of the format "wear" to other devices than the watches of Wear OS. Prepare the app again.',
            )
        ]

        merged["meta-data"].add("dev.haylen.ambient")
        required.add("android.hardware.type.watch")
        outcomes = AndroidFormFactorTest.outcomes(AndroidVerifier(fixture.context).verify(product))
        assert outcomes["manifest"] == [("passed", "The merged manifest holds what the engine and every plugin need.")]
        assert outcomes["devices"] == [("passed", 'The merged manifest requires "android.hardware.type.watch", so Google Play offers the app to the watches of Wear OS alone.')]
