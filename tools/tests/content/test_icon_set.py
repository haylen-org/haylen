import dataclasses
import struct
from pathlib import Path

import pytest

from haylen.content.icon_set import IconSet
from haylen.content.model_tool import ModelTool
from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.model.app_icon import AppIcon
from haylen.model.configuration import Configuration
from haylen.model.resolved_product import ResolvedProduct
from haylen.platforms.android.android_companion import AndroidCompanion
from haylen.platforms.android.android_icon import AndroidIcon
from haylen.platforms.apple.apple_icon import AppleIcon
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.desktop.desktop_icon import DesktopIcon
from haylen.platforms.desktop.desktop_project import DesktopProject
from haylen.platforms.web.web_backend import WebBackend
from tests.platforms.desktop.desktop_fixture import DesktopFixture


class IconSetTest:
    """One key of `haylen.json` gives an app its icon on every platform, where the files of a platform still replace the set by hand."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        self.drawn: list[list[str]] = []

        def draw(tool: ModelTool, output: Path, arguments: list[object], icon: Path) -> None:
            self.drawn.append([argument.name if isinstance(argument, Path) else str(argument) for argument in arguments])
            output.write_bytes(" ".join(self.drawn[-1]).encode())

        monkeypatch.setattr(ModelTool, "icon", draw)
        return DesktopFixture(tmp_path, monkeypatch)

    @staticmethod
    def app(fixture: DesktopFixture, icon: object, name: str = "island", document: dict | None = None) -> Path:
        app = fixture.app({"identifier": "com.haylen.app.island", "icon": icon, **(document or {})}, name)
        for picture in ("icon.png", "front.svg", "sky.png"):
            (app / picture).write_bytes(picture.encode())
        return app

    @staticmethod
    def product(fixture: DesktopFixture, app: Path, target: str, configuration: Configuration = Configuration.DEBUG) -> ResolvedProduct:
        tool = fixture.folder / "haylen-model"
        tool.write_bytes(b"tool")
        return dataclasses.replace(fixture.resolve(app, target, configuration), model_tool=tool)

    @staticmethod
    def size(picture: Path) -> tuple[int, int]:
        return struct.unpack_from(">II", picture.read_bytes(), 16)

    @pytest.mark.parametrize("folder", ["ios", "macos", "tvos", "visionos"])
    def test_an_apple_platform_gets_every_picture_of_its_catalog_in_its_size(self, folder: str):
        template = AppleProject.TEMPLATE / folder
        pictures = AppleIcon.pictures(folder)
        assert set(pictures) == {path.relative_to(template).as_posix() for path in (template / AppleIcon.CATALOG).rglob("*.png")}
        assert all((picture.width, picture.height) == IconSetTest.size(template / path) for path, picture in pictures.items())

    def test_a_desktop_gets_every_picture_of_its_project_in_its_size(self):
        for platform in ("windows", "linux"):
            template = DesktopProject.template(platform)
            pictures = {path: picture for path, picture in DesktopIcon.pictures(platform).items() if path.endswith(".png")}
            assert set(pictures) == {path.relative_to(template).as_posix() for path in template.rglob("*.png")}
            assert all((picture.width, picture.height) == IconSetTest.size(template / path) for path, picture in pictures.items())

    def test_a_windows_app_holds_its_sizes_in_one_icon_file_and_draws_them_once(self, fixture: DesktopFixture):
        product = IconSetTest.product(fixture, IconSetTest.app(fixture, "icon.png"), "windows")
        project = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        data = (project / "resources" / "app.ico").read_bytes()
        assert struct.unpack_from("<HHH", data) == (0, 1, len(DesktopIcon.WINDOWS_SIZES))
        entries = [struct.unpack_from("<BBBBHHII", data, 6 + index * 16) for index in range(len(DesktopIcon.WINDOWS_SIZES))]
        assert [entry[0] for entry in entries] == [16, 20, 24, 32, 40, 48, 64, 0]
        *_, size, offset = entries[-1]
        assert data[offset : offset + size].startswith(b"--width 256 --height 256 --icon icon.png")

        count = len(self.drawn)
        assert count == len(DesktopIcon.WINDOWS_SIZES) + len(DesktopIcon.LOGOS)
        DesktopIcon.files(fixture.context, product)
        assert len(self.drawn) == count

    def test_a_linux_app_has_a_scalable_icon_only_from_a_document(self, fixture: DesktopFixture):
        for icon, scalable in (("icon.png", False), ("front.svg", True)):
            app = IconSetTest.app(fixture, icon, f"island-{scalable}".lower(), {"platforms": {"linux": {"files": {"resources/icons/48.png": "sky.png"}}}})
            product = IconSetTest.product(fixture, app, "linux")
            icons = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project / "resources" / "icons"
            assert (icons / "app.svg").is_file() is scalable
            assert (icons / "48.png").read_bytes() == b"sky.png"
            assert (icons / "64.png").read_bytes().startswith(b"--width 64")

    def test_the_layers_of_an_icon_become_the_layers_of_android(self, fixture: DesktopFixture):
        whole = IconSetTest.product(fixture, IconSetTest.app(fixture, "icon.png", "whole", {"splash": {"background": "#80102030"}}), "linux")
        files = AndroidIcon.files(fixture.context, whole)
        assert AndroidIcon.MONOCHROME not in files
        assert b"monochrome" not in files[AndroidIcon.ICON]
        assert b'"@color/ic_launcher_background"' in files[AndroidIcon.ICON]
        assert b">#FF102030<" in files[AndroidIcon.COLOR]
        assert files[AndroidIcon.FOREGROUND].read_bytes() == b"--width 432 --height 432 --icon icon.png --share 0.6667 --corner 0.0000"

        layered = IconSetTest.product(fixture, IconSetTest.app(fixture, {"image": "icon.png", "foreground": "front.svg", "background": "sky.png"}, "layered"), "linux")
        files = AndroidIcon.files(fixture.context, layered)
        assert b'"@drawable/ic_launcher_background"' in files[AndroidIcon.ICON]
        assert files[AndroidIcon.BACKGROUND].read_bytes().endswith(b"--cover sky.png")
        assert files[AndroidIcon.MONOCHROME].read_bytes().endswith(b"--icon front.svg --share 0.6667 --corner 0.0000 --silhouette")
        # The watch app of a companion shows the same launcher icon, without the drawings of the template under it.
        launcher = AndroidCompanion.icon(files, {})
        assert launcher["mipmap-anydpi/ic_launcher.xml"] == files[AndroidIcon.ICON]
        assert not any(path.startswith("drawable/") for path in launcher)

    def test_a_site_links_its_icons_and_lists_them_in_its_manifest(self, fixture: DesktopFixture):
        product = IconSetTest.product(fixture, IconSetTest.app(fixture, "icon.png"), "web")
        project = WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        page = (project / "index.html").read_text(encoding="utf-8")
        assert '<link rel="apple-touch-icon" href="apple-touch-icon.png">' in page
        assert 'href="data:,"' not in page
        assert '"src": "icon-maskable-512.png"' in (project / "manifest.webmanifest").read_text(encoding="utf-8")
        assert (project / "icon-192.png").is_file()

    def test_a_release_that_shows_an_icon_of_haylen_warns(self, fixture: DesktopFixture):
        def warnings(product: ResolvedProduct) -> str:
            fixture.tooling.output.truncate(0)
            DesktopIcon.files(fixture.context, product)
            return fixture.tooling.output.getvalue()

        bare = fixture.app({"identifier": "com.haylen.app.bare"}, "bare")
        assert "shows the icon of Haylen" in warnings(IconSetTest.product(fixture, bare, "linux", Configuration.RELEASE))
        assert not warnings(IconSetTest.product(fixture, bare, "linux"))
        starter = IconSetTest.app(fixture, "icon.svg", "starter")
        (starter / "icon.svg").write_bytes(IconSet.STARTER.read_bytes())
        assert "every new app starts with" in warnings(IconSetTest.product(fixture, starter, "linux", Configuration.RELEASE))
        own = fixture.app({"identifier": "com.haylen.app.own", "platforms": {"linux": {"files": {"resources/icons": "icons"}}}}, "own")
        (own / "icons").mkdir()
        assert not warnings(IconSetTest.product(fixture, own, "linux", Configuration.RELEASE))

    def test_a_picture_that_does_not_exist_names_its_key(self, fixture: DesktopFixture):
        app = IconSetTest.app(fixture, {"image": "icon.png", "foreground": "lost.png"})
        product = IconSetTest.product(fixture, IconSetTest.app(fixture, "icon.png", "found"), "linux")
        lost = dataclasses.replace(product.app, folder=app, document={"icon": {"image": "icon.png", "foreground": "lost.png"}})
        with pytest.raises(InvalidManifestError, match=r'The key "icon\.foreground" of .* names .*lost\.png`, which does not exist'):
            AppIcon.of(lost)
