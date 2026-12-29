from pathlib import Path

import pytest

from haylen.model.app_languages import AppLanguages
from haylen.model.app_manifest import AppManifest
from haylen.platforms.android.android_languages import AndroidLanguages
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.info_plist_keys import InfoPlistKeys
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_msix import DesktopMsix
from haylen.platforms.desktop.desktop_project import DesktopProject
from tests.support.tooling_fixture import ToolingFixture


class AppLanguagesTest:
    """The packages of an app list the languages of its texts, the one that they fall back to first."""

    @pytest.fixture
    def app(self, tmp_path: Path) -> AppManifest:
        folder = ToolingFixture(tmp_path).app({"localization": {"folder": "locale", "fallback": "pt_br"}, "company": "Sky", "copyright": "Copyright © 2026 Sky"}, "app")
        (folder / "content" / "locale").mkdir(parents=True)
        for name in ("es", "pt_br", "zh-hant-tw"):
            (folder / "content" / "locale" / f"{name}.json").write_text("{}", encoding="utf-8")
        return AppManifest.load(folder)

    def test_every_package_lists_the_languages(self, app: AppManifest):
        assert AppLanguages.of(app) == ("pt-BR", "es", "zh-Hant-TW")

        keys = InfoPlistKeys.of(app, ApplePlatform.named("ios"))
        assert keys["CFBundleDevelopmentRegion"] == "pt-BR"
        assert keys["CFBundleLocalizations"] == ["pt-BR", "es", "zh-Hant-TW"]
        assert "NSHumanReadableCopyright" not in keys
        assert InfoPlistKeys.of(app, ApplePlatform.named("macos"))["NSHumanReadableCopyright"] == "Copyright © 2026 Sky"

        resource = AndroidLanguages.files(app)[AndroidLanguages.FILE].decode()
        assert [line.strip() for line in resource.splitlines() if "<locale " in line] == [f'<locale android:name="{language}" />' for language in ("pt-BR", "es", "zh-Hant-TW")]

        template = (DesktopProject.template("windows") / DesktopMsix.RESOURCES / DesktopMsix.MANIFEST).read_text(encoding="utf-8")
        package = DesktopMsix.manifest(template, DesktopApp.of(app), "haylen.json", "CN=Sky", "x64", "10.0.19041.0", (), (), AppLanguages.of(app))
        assert package.index('Language="pt-br"') < package.index('Language="es"') < package.index('Language="zh-hant-tw"')
        assert "en-us" not in package

    def test_an_app_without_languages_lists_none(self, tmp_path: Path):
        app = AppManifest.load(ToolingFixture(tmp_path).app({}, "app"))
        assert AppLanguages.of(app) == ()
        assert AppLanguages.fallback(app) == "en"
        assert "CFBundleLocalizations" not in InfoPlistKeys.of(app, ApplePlatform.named("ios"))
        assert AndroidLanguages.files(app) == {}
