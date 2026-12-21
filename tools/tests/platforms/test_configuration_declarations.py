import functools
import json
import re
from pathlib import Path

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
    """A Debug and a Release build of an app declare and integrate the same: the permissions, the keys of the property lists, the entitlements, the privacy entries, the entries of the Android manifest, the desktop entries and the page of the web. The two differ only in what development is, so these tests prepare one app with a plugin in both configurations and compare what each project declares."""

    # An Android release loads the library that compiles the bootstrap of its protected release, while a Debug build loads the player of the SDK, so the values that name the library, of the activity and of the application, name the library of each configuration.
    ANDROID_LIBRARY = re.compile(r'(android:name="(?:android\.app\.lib_name|dev\.haylen\.library)"\s+android:value=")[^"]*(")')

    @staticmethod
    def prepare_both(prepare) -> tuple[dict[str, bytes], dict[str, bytes]]:
        return prepare(Configuration.DEBUG), prepare(Configuration.RELEASE)

    @staticmethod
    def read(folder: Path, names: tuple[str, ...]) -> dict[str, bytes]:
        return {name: (folder / name).read_bytes() for name in names if (folder / name).is_file()}

    @staticmethod
    def prepare_apple(fixture: AppleFixture, app: Path, files: tuple[str, ...], folder: Path, configuration: Configuration) -> dict[str, bytes]:
        product = fixture.resolve(app, "ios", configuration.value)
        folders = ProductFolders(folder / f"apple-{configuration.value}")
        prepared = fixture.backend.prepare(product, folders)
        spec = AppleFixture.spec(prepared)
        declared = ConfigurationDeclarationsTest.read(prepared.folders.project, files)
        declared["project.yml"] = json.dumps(
            {"targets": {name: {key: value for key, value in target.items() if key in ("info", "entitlements", "dependencies")} for name, target in spec["targets"].items()}}, sort_keys=True
        ).encode()
        return declared

    @staticmethod
    def prepare_android(fixture: AndroidFixture, app: Path, configuration: Configuration) -> dict[str, bytes]:
        prepared = fixture.prepare(fixture.resolve(app, configuration.value), f"android-{configuration.value}")
        manifest = (prepared.project / "app" / "src" / "main" / "AndroidManifest.xml").read_text(encoding="utf-8")
        plugins = (prepared.project / "app" / "src" / "main" / "assets" / "haylen-plugins.json").read_bytes()
        return {"AndroidManifest.xml": ConfigurationDeclarationsTest.ANDROID_LIBRARY.sub(r"\1library\2", manifest).encode(), "haylen-plugins.json": plugins}

    @staticmethod
    def prepare_desktop(fixture: DesktopFixture, app: Path, target: str, files: tuple[str, ...], backend_type: type, folder: Path, configuration: Configuration) -> dict[str, bytes]:
        product = fixture.resolve(app, target, configuration)
        folders = ProductFolders(folder / f"{target}-{configuration.value}")
        prepared = backend_type(fixture.context).prepare(product, folders)
        return ConfigurationDeclarationsTest.read(prepared.folders.project, files)

    def test_apple_projects_declare_the_same_in_both_configurations(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = AppleFixture(tmp_path / "apple", monkeypatch)
        content = ContentFixture(tmp_path / "content", monkeypatch)
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        app = fixture.app({"plugins": {"scanner": {}}, "platforms": {"apple": {"team": "ABCDE12345"}}})
        contributions = [
            {"type": "apple.infoPlist", "platforms": ["ios"], "values": {"NSCameraUsageDescription": "The app scans codes."}},
            {"type": "apple.entitlements", "platforms": ["ios"], "values": {"com.apple.developer.associated-domains": ["applinks:haylen.dev"]}},
        ]
        fixture.plugin(app, "scanner", {"platforms": ["ios"], "contributions": contributions})
        files = ("Info.plist", "App.entitlements", "PrivacyInfo.xcprivacy", "haylen-plugins.json")
        prepare = functools.partial(ConfigurationDeclarationsTest.prepare_apple, fixture, app, files, tmp_path)
        debug, release = ConfigurationDeclarationsTest.prepare_both(prepare)
        assert set(debug) >= {"Info.plist", "project.yml"}
        assert debug == release

    def test_android_projects_declare_the_same_in_both_configurations(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        fixture = AndroidFixture(tmp_path / "android")
        content = ContentFixture(tmp_path / "content", monkeypatch)
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        app = fixture.app({"plugins": {"scanner": {}}, "platforms": {"android": {"manifest": {"permissions": ["android.permission.CAMERA"]}}}})
        fixture.plugin(app, "scanner", {})
        prepare = functools.partial(ConfigurationDeclarationsTest.prepare_android, fixture, app)
        debug, release = ConfigurationDeclarationsTest.prepare_both(prepare)
        assert b"android.permission.CAMERA" in debug["AndroidManifest.xml"]
        assert debug == release

    @pytest.mark.parametrize(
        ("target", "files"),
        [
            ("windows", ("resources/app.manifest", "resources/app.rc", "links.iss")),
            ("linux", ("resources/app.desktop", "resources/app.metainfo.xml")),
            ("web", ("index.html", "loader.css", "config.json", "haylen-plugins.json", "headers.json", "manifest.webmanifest")),
        ],
    )
    def test_desktop_and_web_projects_declare_the_same_in_both_configurations(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, target: str, files: tuple[str, ...]):
        fixture = DesktopFixture(tmp_path / "desktop", monkeypatch)
        content = ContentFixture(tmp_path / "content", monkeypatch)
        backend_type = WebBackend if target == "web" else DesktopBackend
        monkeypatch.setattr(ReleaseTool, "of", staticmethod(lambda context, product: content.releases))
        app = fixture.app({"plugins": {"garden": {}}}, "garden")
        contributions = [{"type": "urlScheme", "platforms": ["windows", "linux"], "scheme": "garden"}]
        fixture.plugin(
            app, "garden", ["windows", "linux", "web"], contributions, {"web/garden.js": "export default class GardenPlugin {\n    start(context) {}\n}\n"}, parts={"web": {"module": "web/garden.js"}}
        )
        prepare = functools.partial(ConfigurationDeclarationsTest.prepare_desktop, fixture, app, target, files, backend_type, tmp_path)
        debug, release = ConfigurationDeclarationsTest.prepare_both(prepare)
        assert debug
        assert debug == release
