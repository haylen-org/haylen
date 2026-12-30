from pathlib import Path

import pytest

from haylen.model.verification_check import VerificationCheck
from haylen.pipeline.system_library_check import SystemLibraryCheck
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.resolution.system_libraries import SystemLibraries
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.native_binaries import NativeBinaries


class SystemLibraryCheckTest:
    """A Linux app names the libraries that its plugins reach in the system to its packages, and links none that a system may lack unless a plugin requires it."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    @staticmethod
    def library(name: str, **fields: object) -> dict[str, object]:
        return {"type": "systemLibrary", "platforms": ["linux"], "name": name, "files": [f"lib{name}.so.2", f"lib{name}.so.1"], "debian": f"lib{name}2 (>= 1.4) | lib{name}1", **fields}

    def test_the_packages_ask_the_system_for_the_libraries_by_how_much_the_plugins_need_them(self, fixture: DesktopFixture):
        app = fixture.app({"plugins": {"chimes": {}, "drums": {}}}, "band")
        shared = SystemLibraryCheckTest.library("sound")
        fixture.plugin(app, "chimes", ["linux"], [shared, SystemLibraryCheckTest.library("keys", need="required")])
        fixture.plugin(app, "drums", ["linux"], [shared, SystemLibraryCheckTest.library("pads", need="suggested"), SystemLibraryCheckTest.library("web")])
        product = fixture.resolve(app, "linux")

        assert SystemLibraries.packages(product.primary) == {
            "Depends": ("libkeys2 (>= 1.4) | libkeys1",),
            "Recommends": ("libsound2 (>= 1.4) | libsound1", "libweb2 (>= 1.4) | libweb1"),
            "Suggests": ("libpads2 (>= 1.4) | libpads1",),
        }
        project = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        values = (project / "app.cmake").read_text(encoding="utf-8")
        assert "set(HAYLEN_APP_DEBIAN_RECOMMENDS [[libsound2 (>= 1.4) | libsound1, libweb2 (>= 1.4) | libweb1]])" in values
        assert "set(HAYLEN_APP_DEBIAN_SUGGESTS [[libpads2 (>= 1.4) | libpads1]])" in values

    @pytest.mark.parametrize(("need", "outcome"), [("required", VerificationCheck.Outcome.PASSED), ("recommended", VerificationCheck.Outcome.FAILED)])
    def test_a_library_that_a_system_may_lack_is_linked_only_when_a_plugin_requires_it(self, fixture: DesktopFixture, tmp_path: Path, need: str, outcome: VerificationCheck.Outcome):
        app = fixture.app({"plugins": {"chimes": {}}}, "band")
        placed = {"type": "productLibrary", "platforms": ["linux"], "name": "libchimes.so", "file": "libchimes.so"}
        plugin = fixture.plugin(app, "chimes", ["linux"], [placed, SystemLibraryCheckTest.library("sound", need=need)])
        (plugin / "libchimes.so").write_bytes(NativeBinaries.loaded(62, 4096))
        project = fixture.resolve(app, "linux", architectures=("x86_64",)).primary

        installed = tmp_path / "installed"
        installed.mkdir()
        (installed / "band").write_bytes(NativeBinaries.elf([], libraries=["libc.so.6", "libchimes.so"]))
        (installed / "libchimes.so").write_bytes(NativeBinaries.elf(["ring"], libraries=["libc.so.6", "libsound.so.1"]))
        check = SystemLibraryCheck.verify(project, installed, {"libc.so.6"}, "desktop")
        assert check.outcome is outcome
        if outcome is VerificationCheck.Outcome.FAILED:
            assert 'libchimes.so` of the plugin "chimes" links "libsound.so.1". Open such a library while the app runs' in check.detail
            assert "libc.so.6" not in check.detail
