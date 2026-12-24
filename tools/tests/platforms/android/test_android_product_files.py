import re
from pathlib import Path

import pytest

from haylen.core.errors.haylen_error import HaylenError
from tests.platforms.android.android_fixture import AndroidFixture
from tests.support.native_binaries import NativeBinaries


class AndroidProductFilesTest:
    """The libraries, files and licenses that plugins put into the APK of an Android app through the contributions of the core."""

    @staticmethod
    def project(tmp_path: Path, contributions: list[dict], alignment: int = 16384) -> Path:
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"vendor": {}}})
        plugin = fixture.plugin(app, "vendor", {"contributions": [{**contribution, "platforms": ["android"]} for contribution in contributions]})
        (plugin / "libs").mkdir()
        (plugin / "libs" / "arm64.so").write_bytes(NativeBinaries.loaded(183, alignment))
        (plugin / "libs" / "x86_64.so").write_bytes(NativeBinaries.loaded(62, alignment))
        (plugin / "LICENSE").write_text("License.", encoding="utf-8")
        (plugin / "servers.json").write_text("{}", encoding="utf-8")
        return fixture.prepare(fixture.resolve(app, architectures=("arm64-v8a", "x86_64"))).project

    def test_each_abi_takes_its_library_and_the_assets_hold_the_files_and_licenses(self, tmp_path: Path):
        library = {"type": "productLibrary", "name": "libvendor.so", "files": {"arm64-v8a": "libs/arm64.so", "x86_64": "libs/x86_64.so"}}
        files = [{"type": "productFile", "file": "servers.json", "destination": "vendor/servers.json"}, {"type": "license", "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "LICENSE"}]
        project = AndroidProductFilesTest.project(tmp_path, [library, *files])

        assert (project / "app/src/main/jniLibs/arm64-v8a/libvendor.so").read_bytes() == NativeBinaries.loaded(183, 16384)
        assert (project / "app/src/main/jniLibs/x86_64/libvendor.so").read_bytes() == NativeBinaries.loaded(62, 16384)
        assert (project / "app/src/main/assets/vendor/servers.json").is_file()
        assert (project / "app/src/main/assets/licenses/vendor-sdk.txt").read_text(encoding="utf-8") == "License."

    @pytest.mark.parametrize(
        ("contribution", "message"),
        [
            ({"type": "productFile", "file": "servers.json", "destination": "app/servers.json"}, 'lies in the assets folder "app"'),
            ({"type": "helperExecutable", "name": "helper", "file": "libs/arm64.so"}, "helperExecutable"),
        ],
    )
    def test_what_the_apk_cannot_hold_stops_the_preparation(self, tmp_path: Path, contribution: dict, message: str):
        with pytest.raises(HaylenError, match=re.escape(message)):
            AndroidProductFilesTest.project(tmp_path, [contribution])

    def test_a_library_of_small_pages_stops_the_preparation_with_the_plugin_and_the_file(self, tmp_path: Path):
        library = {"type": "productLibrary", "name": "libvendor.so", "files": {"arm64-v8a": "libs/arm64.so", "x86_64": "libs/x86_64.so"}}

        with pytest.raises(HaylenError, match=re.escape('The "productLibrary" "libvendor.so" of the plugin "vendor" `')) as refusal:
            AndroidProductFilesTest.project(tmp_path, [library], alignment=4096)
        assert "smaller than 16 KB" in refusal.value.message
