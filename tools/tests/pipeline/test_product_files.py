import json
import os
import re
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.haylen_error import HaylenError
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.pipeline.product_files import ProductFiles
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.native_binaries import NativeBinaries


class ProductFilesTest:
    """The libraries, helper executables, files, licenses and launcher that plugins put into the product of a Windows or Linux app through the contributions of the core."""

    FILES: ClassVar[dict[str, str]] = {"vendor/servers.json": "{}", "vendor/LICENSE": "License."}
    BINARIES: ClassVar[dict[str, bytes]] = {
        "vendor/libvendor.so": NativeBinaries.loaded(62, 4096),
        "vendor/vendor.dll": NativeBinaries.pe(0x8664),
        "vendor/helper": NativeBinaries.loaded(62, 4096),
        "vendor/helper.exe": NativeBinaries.pe(0x8664),
        "vendor/arm64.so": NativeBinaries.loaded(183, 4096),
    }

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    @staticmethod
    def prepare(fixture: DesktopFixture, contributions: list[dict], target: str) -> tuple[Path, Path, str]:
        """Prepares an app with the plugin `vendor` of the contributions, and returns the folder of the native libraries, the folder of the other files and `app.cmake`."""
        app = fixture.app({"plugins": {"vendor": {}}}, "vendor-app")
        plugin = fixture.plugin(app, "vendor", ["windows", "linux"], contributions, ProductFilesTest.FILES)
        for relative, data in ProductFilesTest.BINARIES.items():
            (plugin / relative).write_bytes(data)
        product = fixture.resolve(app, target)
        folders = DesktopFixture.folders(product)
        project = DesktopBackend(fixture.context).prepare(product, folders).project
        return HostNativeLibraries.folder(folders), ProductFiles.folder(folders), (project / "app.cmake").read_text(encoding="utf-8")

    @pytest.mark.parametrize(("target", "library", "helper"), [("linux", "libvendor.so", "helper"), ("windows", "vendor.dll", "helper.exe")])
    def test_the_binaries_files_and_licenses_of_a_plugin_reach_the_folder_of_the_app_and_the_launcher_starts_it(self, fixture: DesktopFixture, target: str, library: str, helper: str):
        contributions = [
            {"type": "productLibrary", "platforms": [target], "name": library, "file": f"vendor/{library}"},
            {"type": "helperExecutable", "platforms": [target], "name": f"vendor-{helper}", "file": f"vendor/{helper}"},
            {"type": "launcher", "platforms": [target], "executable": f"vendor-{helper}"},
            {"type": "productFile", "platforms": [target], "file": "vendor/servers.json", "destination": "vendor/servers.json"},
            {"type": "license", "platforms": [target], "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "vendor/LICENSE"},
        ]
        native, files, values = ProductFilesTest.prepare(fixture, contributions, target)

        assert (native / library).read_bytes() == ProductFilesTest.BINARIES[f"vendor/{library}"]
        if os.name == "posix":
            assert (files / f"vendor-{helper}").stat().st_mode & 0o111
        assert (files / "vendor" / "servers.json").is_file()
        assert (files / "licenses" / "vendor-sdk.txt").read_text(encoding="utf-8") == "License."
        assert "set(HAYLEN_APP_LAUNCHER [[vendor-helper]])" in values

    @pytest.mark.parametrize(
        ("document", "names"),
        [
            ({}, ["Haylen", "Window Library", "Lua", "Box2D", "vendor-sdk"]),
            ({"engine": {"remove": ["haylen.physics2d"]}}, ["Haylen", "Window Library", "Lua", "vendor-sdk"]),
            ({"kind": "cpp", "cpp": {"sources": ["src"]}}, ["Haylen", "Window Library", "Box2D", "vendor-sdk"]),
        ],
    )
    def test_the_product_holds_the_license_of_everything_that_the_app_links_and_nothing_else(self, fixture: DesktopFixture, document: dict, names: list[str]):
        app = fixture.app({**document, "plugins": {"vendor": {}}}, "vendor-app")
        if "cpp" in document:
            (app / "src").mkdir()
            (app / "src" / "App.cpp").write_text("// The app.\n", encoding="utf-8")
        license_of_vendor = {"type": "license", "platforms": ["linux"], "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "vendor/LICENSE"}
        fixture.plugin(app, "vendor", ["linux"], [license_of_vendor], ProductFilesTest.FILES)
        product = fixture.resolve(app, "linux")
        DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product))
        folder = ProductFiles.folder(DesktopFixture.folders(product)) / "licenses"

        entries = json.loads((folder / "haylen-licenses.json").read_text(encoding="utf-8"))
        assert [entry["name"] for entry in entries] == names
        assert entries[-1] == {"name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "vendor-sdk.txt"}
        held = {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file()}
        assert held == {"haylen-licenses.json", *(entry["file"] for entry in entries)}

    def test_an_app_without_a_launcher_starts_its_own_executable(self, fixture: DesktopFixture):
        _, files, values = ProductFilesTest.prepare(fixture, [], "linux")

        assert [path.name for path in files.iterdir()] == ["licenses"]
        assert "set(HAYLEN_APP_LAUNCHER [[vendor-app]])" in values

    @pytest.mark.parametrize(
        ("target", "contribution", "message"),
        [
            ("linux", {"type": "productLibrary", "name": "libvendor.so", "files": {"riscv64": "vendor/libvendor.so"}}, 'has no file for the architecture "'),
            ("linux", {"type": "productLibrary", "name": "libvendor.so", "file": "vendor/missing.so"}, "which does not exist"),
            ("linux", {"type": "productLibrary", "name": "libvendor.so", "files": {"x86_64": "vendor/arm64.so"}}, 'runs on another machine than the architecture "x86_64"'),
            ("windows", {"type": "productLibrary", "name": "vendor.dll", "file": "vendor/libvendor.so"}, "is an ELF file, while Windows takes PE files"),
            ("linux", {"type": "launcher", "executable": "vendor-helper"}, 'which is no "helperExecutable" of the plugin'),
            ("windows", {"type": "helperExecutable", "name": "vendor-helper", "file": "vendor/helper.exe"}, "is no Windows executable"),
            ("linux", {"type": "productFile", "file": "vendor/servers.json", "destination": "app/servers.json"}, 'since the app takes "app"'),
            ("windows", {"type": "productFile", "file": "vendor/servers.json", "destination": "App/servers.json"}, 'since the app takes "App"'),
            ("windows", {"type": "productLibrary", "name": "Vendor-App.exe", "file": "vendor/vendor.dll"}, 'since the app takes "Vendor-App.exe"'),
            (
                "linux",
                {"type": "productFile", "file": "vendor/servers.json", "destination": "../servers.json"},
                'The key "destination" does not have a form that it takes. Its path inside the folder of the app',
            ),
        ],
    )
    def test_a_binary_or_file_that_the_product_cannot_hold_stops_the_preparation(self, fixture: DesktopFixture, target: str, contribution: dict, message: str):
        with pytest.raises(HaylenError, match=re.escape(message)):
            ProductFilesTest.prepare(fixture, [{**contribution, "platforms": [target]}], target)

    def test_the_files_of_plugins_share_folders_and_take_no_path_twice(self):
        paths = ProductFiles.Paths(windows=True)
        paths.take("vendor/servers.json", "the first file")
        paths.take("vendor/regions/europe.json", "the second file")
        for path, message in (
            ("Vendor/Servers.json", 'The product cannot hold the third file, since the first file takes "Vendor/Servers.json".'),
            ("vendor/servers.json/extra", 'since the first file takes "vendor/servers.json".'),
            ("vendor/regions", 'since the second file takes "vendor/regions".'),
        ):
            with pytest.raises(HaylenError, match=re.escape(message)):
                paths.take(path, "the third file")
        ProductFiles.Paths(windows=False).take("Vendor/Servers.json", "the third file")
