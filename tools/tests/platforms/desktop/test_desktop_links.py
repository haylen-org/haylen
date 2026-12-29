import sys
from pathlib import Path

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.model.app_manifest import AppManifest
from haylen.model.file_type import FileType
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.desktop.desktop_layout import DesktopLayout
from haylen.platforms.desktop.desktop_links import DesktopLinks
from tests.platforms.desktop.desktop_fixture import DesktopFixture


class DesktopLinksTest:
    """The URL schemes whose links open a Windows or Linux app and the types of the files that open it, which plugins declare as `urlScheme` and `fileType` contributions, reach the installer of Windows and the desktop entry and the MIME database of Linux."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    def app(self, fixture: DesktopFixture) -> Path:
        app = fixture.app({"name": 'Tiny "Island"', "identifier": "com.haylen.app.island", "plugins": {"links": {}}}, "tiny-island")
        contributions = [{"type": "urlScheme", "platforms": ["windows", "linux"], "scheme": "${scheme}"}, {"type": "urlScheme", "platforms": ["windows", "linux"], "scheme": "island"}]
        parameters = {"scheme": {"type": "string", "default": "island-links", "description": "The scheme."}}
        fixture.plugin(app, "links", ["windows", "linux"], contributions, parameters=parameters)
        return app

    def test_plugins_declare_the_url_schemes_of_their_links_on_the_desktops(self, fixture: DesktopFixture):
        product = fixture.resolve(self.app(fixture), "linux")
        assert DesktopLinks.schemes(product.primary) == ("island-links", "island")

    def test_the_player_of_linux_takes_no_url_scheme_that_only_the_desktop_backend_registers(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        fixture = DesktopFixture(tmp_path, monkeypatch)
        product = fixture.resolve(self.app(fixture), "player")
        assert product.primary.platform == "linux"
        assert DesktopLinks.schemes(product.primary) == ()

    def test_a_url_scheme_has_the_form_of_a_scheme(self, fixture: DesktopFixture):
        app = fixture.app({"plugins": {"links": {}}}, "island")
        fixture.plugin(app, "links", ["linux"], [{"type": "urlScheme", "platforms": ["linux"], "scheme": "1island"}])
        with pytest.raises(UnsupportedTargetError, match='The key "scheme" has the value "1island", which does not have the form the key takes'):
            fixture.resolve(app, "linux")

    def test_the_installer_of_windows_registers_each_scheme_with_the_executable_and_the_link(self, fixture: DesktopFixture):
        app = DesktopApp.of(AppManifest.load(self.app(fixture)))
        script = DesktopLinks.installer_script(app, ("island",), ())
        assert 'Root: HKA; Subkey: "Software\\Classes\\island"; ValueType: string; ValueName: ""; ValueData: "URL:Tiny ""Island"""; Flags: uninsdeletekey' in script
        assert 'Subkey: "Software\\Classes\\island\\shell\\open\\command"; ValueType: string; ValueName: ""; ValueData: """{app}\\tiny-island.exe"" --link ""%1"""' in script

        product = fixture.resolve(self.app(fixture), "windows")
        project = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        assert (project / DesktopLinks.SCRIPT).read_text(encoding="utf-8").count("shell\\open\\command") == 2
        assert 'set(CPACK_INNOSETUP_EXTRA_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/installer.iss")' in (project / "CMakeLists.txt").read_text(encoding="utf-8")

    def test_the_installer_offers_to_start_the_app_through_the_shell_which_asks_for_the_rights_of_the_app(self, fixture: DesktopFixture):
        app = DesktopApp.of(AppManifest.load(fixture.app({"name": "Sun, Sea & 100% Fun"}, "beach")))
        script = DesktopLinks.installer_script(app, (), ())
        assert script.splitlines()[script.splitlines().index("[Run]") :] == [
            "[Run]",
            'Filename: "{app}\\beach.exe"; Description: "{cm:LaunchProgram,Sun%2c Sea && 100%25 Fun}"; Flags: nowait postinstall skipifsilent shellexec',
        ]

    def test_an_update_takes_the_release_of_the_version_before_out_of_the_folder_of_the_app(self, fixture: DesktopFixture):
        script = DesktopLinks.installer_script(DesktopApp.of(AppManifest.load(fixture.app({}, "beach"))), (), ())
        entries = script.splitlines()
        # Only the files of a release leave, since a person may install the app into a folder that holds files of theirs.
        assert entries[entries.index("[InstallDelete]") + 1 : entries.index("[Run]")] == [
            'Type: files; Name: "{app}\\app\\app.hmanifest"',
            'Type: files; Name: "{app}\\app\\content.hmanifest"',
            'Type: files; Name: "{app}\\app\\*.hpak"',
        ]

    def test_the_desktop_entry_of_linux_takes_the_links_of_its_schemes(self, fixture: DesktopFixture):
        product = fixture.resolve(self.app(fixture), "linux")
        project = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        entry = (project / "resources" / "app.desktop").read_text(encoding="utf-8").splitlines()
        assert "Exec=tiny-island --link %u" in entry
        assert "MimeType=x-scheme-handler/island-links;x-scheme-handler/island;" in entry
        assert not (project / DesktopLinks.SCRIPT).exists()

    @pytest.mark.skipif(sys.platform == "win32", reason="A desktop entry names its program by a path of Linux, which a path of Windows is not.")
    def test_a_run_registers_the_links_of_an_app_whose_folder_holds_a_space(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Path, "home", staticmethod(lambda: fixture.folder / "home"))
        monkeypatch.setattr("haylen.platforms.desktop.desktop_links.shutil.which", lambda _: None)
        installed = fixture.folder / "my games" / "products"
        entry = installed / "share" / "applications" / "com.haylen.app.island.desktop"
        entry.parent.mkdir(parents=True)
        action = "[Desktop Action Editor]\nName=Editor\nExec=tiny-island --editor\n"
        entry.write_text(f"[Desktop Entry]\nExec=tiny-island --link %u\n\n{action}", encoding="utf-8")
        app = DesktopApp.of(AppManifest.load(self.app(fixture)))
        DesktopLinks(fixture.context).register_linux(app, ("island",), (), DesktopLayout.of("linux", app, installed))
        registered = (fixture.folder / "home" / ".local" / "share" / "applications" / entry.name).read_text(encoding="utf-8")
        assert registered == f'[Desktop Entry]\nExec="{installed}/lib/tiny-island/tiny-island" --link %u\n\n{action}'

    def files_app(self, fixture: DesktopFixture) -> Path:
        app = fixture.app({"name": "Tiny Island", "identifier": "com.haylen.app.island", "plugins": {"files": {}}}, "tiny-island")
        level = {
            "type": "fileType",
            "platforms": ["windows", "linux"],
            "identifier": "com.example.level",
            "name": "Island level",
            "extensions": [".level", ".lvl"],
            "mimeTypes": ["application/x-island-level"],
            "owned": True,
        }
        picture = {"type": "fileType", "platforms": ["windows", "linux"], "identifier": "public.png", "name": "Picture", "extensions": [".png"], "mimeTypes": ["image/png"]}
        fixture.plugin(app, "files", ["windows", "linux"], [level, picture])
        return app

    def test_the_installer_of_windows_opens_the_files_of_each_type_with_the_executable_and_their_path(self, fixture: DesktopFixture):
        app = self.files_app(fixture)
        product = fixture.resolve(app, "windows")
        script = DesktopLinks.installer_script(DesktopApp.of(AppManifest.load(app)), (), FileType.of(product.primary))

        assert 'Root: HKA; Subkey: "Software\\Classes\\com.example.level"; ValueType: string; ValueName: ""; ValueData: "Island level"; Flags: uninsdeletekey' in script
        assert 'Subkey: "Software\\Classes\\com.example.level\\shell\\open\\command"; ValueType: string; ValueName: ""; ValueData: """{app}\\tiny-island.exe"" --file ""%1"""' in script
        assert 'Root: HKA; Subkey: "Software\\Classes\\.lvl\\OpenWithProgids"; ValueType: string; ValueName: "com.example.level"; ValueData: ""; Flags: uninsdeletevalue' in script
        assert 'Root: HKA; Subkey: "Software\\Classes\\.level"; ValueType: string; ValueName: ""; ValueData: "com.example.level"; Flags: uninsdeletevalue' in script
        assert 'Subkey: "Software\\Classes\\.png\\OpenWithProgids"' in script
        assert 'Subkey: "Software\\Classes\\.png"; ValueType' not in script

    def test_linux_lists_the_mime_types_of_the_files_and_declares_the_types_that_the_app_owns(self, fixture: DesktopFixture):
        product = fixture.resolve(self.files_app(fixture), "linux")
        project = DesktopBackend(fixture.context).prepare(product, DesktopFixture.folders(product)).project
        entry = (project / "resources" / "app.desktop").read_text(encoding="utf-8").splitlines()
        assert "Exec=tiny-island --link %u" in entry
        assert "MimeType=application/x-island-level;image/png;" in entry

        package = (project / DesktopLinks.MIME_PACKAGE).read_text(encoding="utf-8")
        assert '<mime-type type="application/x-island-level">' in package
        assert '<glob pattern="*.level"/>' in package
        assert '<glob pattern="*.lvl"/>' in package
        assert "image/png" not in package
