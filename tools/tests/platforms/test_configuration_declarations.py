import functools
import json
import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.content.release_tool import ReleaseTool
from haylen.model.configuration import Configuration
from haylen.model.product_folders import ProductFolders
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.web.web_backend import WebBackend
from tests.content.content_fixture import ContentFixture
from tests.platforms.android.android_fixture import AndroidFixture
from tests.platforms.apple.apple_fixture import AppleFixture
from tests.platforms.desktop.desktop_fixture import DesktopFixture


class ConfigurationDeclarationsTest:
    """A Debug and a Release build of an app declare and integrate the same: the permissions, the keys of the property lists, the entitlements, the privacy entries, the entries of the Android manifest, the desktop entries and the page of the web. The two differ only in what development is, so these tests prepare one app with a plugin in both configurations, without a build profile and with a profile that adds a plugin of a store, and compare what each project declares."""

    # An Android release loads the library that compiles the bootstrap of its protected release, while a Debug build loads the player of the SDK, so the values that name the library, of the activity and of the application, name the library of each configuration.
    ANDROID_LIBRARY = re.compile(r'(android:name="(?:android\.app\.lib_name|dev\.haylen\.library)"\s+android:value=")[^"]*(")')

    # The build profile of the apps of these tests, which adds the plugin "store".
    PROFILES: ClassVar[dict] = {"store": {"plugins": {"store": {}}}}

    @staticmethod
    def prepare_profiles(prepare) -> dict[str | None, dict[str, bytes]]:
        """Prepares the app in both configurations without a profile and with the profile "store", checks that each pair declares the same and returns what the Debug build of each declares."""
        declared = {}
        for profile in (None, "store"):
            debug = prepare(Configuration.DEBUG, profile)
            release = prepare(Configuration.RELEASE, profile)
            assert debug == release, f"The profile {profile} declares the same in Debug and Release."
            declared[profile] = debug
        assert declared[None] != declared["store"]
        return declared

    @staticmethod
    def read(folder: Path, names: tuple[str, ...]) -> dict[str, bytes]:
        return {name: (folder / name).read_bytes() for name in names if (folder / name).is_file()}

    @staticmethod
    def prepare_apple(fixture: AppleFixture, app: Path, files: tuple[str, ...], folder: Path, configuration: Configuration, profile: str | None) -> dict[str, bytes]:
        product = fixture.resolve(app, "ios", configuration.value, profile)
        folders = ProductFolders(folder / product.identity)
        prepared = fixture.backend.prepare(product, folders)
        spec = AppleFixture.spec(prepared)
        declared = ConfigurationDeclarationsTest.read(prepared.folders.project, files)
        declared["project.yml"] = json.dumps(
            {"targets": {name: {key: value for key, value in target.items() if key in ("info", "entitlements", "dependencies")} for name, target in spec["targets"].items()}}, sort_keys=True
        ).encode()
        return declared

    @staticmethod
    def prepare_android(fixture: AndroidFixture, app: Path, configuration: Configuration, profile: str | None) -> dict[str, bytes]:
        product = fixture.resolve(app, configuration.value, profile=profile)
        prepared = fixture.prepare(product, product.identity)
        manifest = (prepared.project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        plugins = (prepared.project / "app" / "src" / "main" / "assets" / "haylen-plugins.json").read_bytes()
        return {"AndroidManifest.xml": ConfigurationDeclarationsTest.ANDROID_LIBRARY.sub(r"\1library\2", manifest).encode(), "haylen-plugins.json": plugins}

    @staticmethod
    def prepare_desktop(
        fixture: DesktopFixture, app: Path, target: str, files: tuple[str, ...], backend_type: type, folder: Path, configuration: Configuration, profile: str | None
    ) -> dict[str, bytes]:
        product = fixture.resolve(app, target, configuration, profile=profile)
        folders = ProductFolders(folder / product.identity)
        prepared = backend_type(fixture.context).prepare(product, folders)
        return ConfigurationDeclarationsTest.read(prepared.folders.project, files)

    def test_apple_projects_declare_the_same_in_both_configurations(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = AppleFixture(tmp_path / "apple", monkeypatch)
        content = ContentFixture(tmp_path / "content", monkeypatch)
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        app = fixture.app({"plugins": {"scanner": {}}, "profiles": ConfigurationDeclarationsTest.PROFILES, "platforms": {"apple": {"team": "ABCDE12345"}}})
        contributions = [
            {"type": "apple.infoPlist", "platforms": ["ios"], "values": {"NSCameraUsageDescription": "The app scans codes."}},
            {"type": "apple.entitlements", "platforms": ["ios"], "values": {"com.apple.developer.associated-domains": ["applinks:haylen.dev"]}},
        ]
        fixture.plugin(app, "scanner", {"platforms": ["ios"], "contributions": contributions})
        fixture.plugin(
            app, "store", {"platforms": ["ios"], "contributions": [{"type": "apple.infoPlist", "platforms": ["ios"], "values": {"NSUserTrackingUsageDescription": "The store measures campaigns."}}]}
        )
        files = ("Info.plist", "App.entitlements", "PrivacyInfo.xcprivacy", "haylen-plugins.json")
        prepare = functools.partial(ConfigurationDeclarationsTest.prepare_apple, fixture, app, files, tmp_path)
        declared = ConfigurationDeclarationsTest.prepare_profiles(prepare)
        assert set(declared[None]) >= {"Info.plist", "project.yml"}
        assert b"NSUserTrackingUsageDescription" in declared["store"]["Info.plist"]

    def test_android_projects_declare_the_same_in_both_configurations(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = AndroidFixture(tmp_path / "android")
        content = ContentFixture(tmp_path / "content", monkeypatch)
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        app = fixture.app({"plugins": {"scanner": {}}, "profiles": ConfigurationDeclarationsTest.PROFILES, "platforms": {"android": {"manifest": {"permissions": ["android.permission.CAMERA"]}}}})
        fixture.plugin(app, "scanner", {})
        fixture.plugin(app, "store", {})
        prepare = functools.partial(ConfigurationDeclarationsTest.prepare_android, fixture, app)
        declared = ConfigurationDeclarationsTest.prepare_profiles(prepare)
        assert b"android.permission.CAMERA" in declared[None]["AndroidManifest.xml"]
        assert b'"store"' in declared["store"]["haylen-plugins.json"]

    @pytest.mark.parametrize(
        ("target", "files"),
        [
            ("windows", ("resources/app.manifest", "resources/app.rc", "installer.iss")),
            ("linux", ("resources/app.desktop", "resources/app.metainfo.xml")),
            ("web", ("index.html", "loader.css", "config.json", "haylen-plugins.json", "headers.json", "manifest.webmanifest")),
        ],
    )
    def test_desktop_and_web_projects_declare_the_same_in_both_configurations(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, target: str, files: tuple[str, ...]):
        fixture = DesktopFixture(tmp_path / "desktop", monkeypatch)
        content = ContentFixture(tmp_path / "content", monkeypatch)
        backend_type = WebBackend if target == "web" else DesktopBackend
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        app = fixture.app({"plugins": {"garden": {}}, "profiles": ConfigurationDeclarationsTest.PROFILES}, "garden")
        contributions = [{"type": "urlScheme", "platforms": ["windows", "linux"], "scheme": "garden"}]
        fixture.plugin(
            app, "garden", ["windows", "linux", "web"], contributions, {"web/garden.js": "export default class GardenPlugin {\n    start(context) {}\n}\n"}, parts={"web": {"module": "web/garden.js"}}
        )
        fixture.plugin(
            app,
            "store",
            ["windows", "linux", "web"],
            [{"type": "urlScheme", "platforms": ["windows", "linux"], "scheme": "store"}],
            {"web/store.js": "export default class StorePlugin {\n    start(context) {}\n}\n"},
            parts={"web": {"module": "web/store.js"}},
        )
        prepare = functools.partial(ConfigurationDeclarationsTest.prepare_desktop, fixture, app, target, files, backend_type, tmp_path)
        declared = ConfigurationDeclarationsTest.prepare_profiles(prepare)
        assert declared[None]
