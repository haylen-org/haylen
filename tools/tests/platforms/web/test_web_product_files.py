import re
from pathlib import Path

import pytest

from haylen.core.errors.haylen_error import HaylenError
from haylen.platforms.web.web_backend import WebBackend
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.native_binaries import NativeBinaries


class WebProductFilesTest:
    """The libraries, files and licenses that plugins put into the site of a web app through the contributions of the core."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    @staticmethod
    def project(fixture: DesktopFixture, contributions: list[dict]) -> Path:
        app = fixture.app({"plugins": {"vendor": {}}}, "garden")
        plugin = fixture.plugin(app, "vendor", ["web"], [{**contribution, "platforms": ["web"]} for contribution in contributions], {"servers.json": "{}", "LICENSE": "License."})
        (plugin / "libvendor.a").write_bytes(NativeBinaries.archive([("vendor.o", b"\0asm\1\0\0\0")]))
        product = fixture.resolve(app, "web")
        return WebBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project

    def test_the_runtime_links_the_libraries_and_the_site_serves_the_files_and_licenses(self, fixture: DesktopFixture):
        contributions = [
            {"type": "productLibrary", "name": "libvendor.a", "file": "libvendor.a"},
            {"type": "productFile", "file": "servers.json", "destination": "vendor/servers.json"},
            {"type": "license", "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "LICENSE"},
        ]
        project = WebProductFilesTest.project(fixture, contributions)

        assert "target_link_libraries(haylen PRIVATE [[" in (project / "runtime" / "CMakeLists.txt").read_text(encoding="utf-8")
        assert (project / "vendor" / "servers.json").is_file()
        assert (project / "licenses" / "vendor-sdk.txt").read_text(encoding="utf-8") == "License."

    @pytest.mark.parametrize("name", ["index.html", "config.json", "haylen.js"])
    def test_a_file_that_takes_a_path_of_the_site_stops_the_preparation(self, fixture: DesktopFixture, name: str):
        with pytest.raises(HaylenError, match=re.escape(f'The "productFile" "{name}" of the plugin "vendor" takes a path that the site holds itself')):
            WebProductFilesTest.project(fixture, [{"type": "productFile", "file": "servers.json", "destination": name}])
