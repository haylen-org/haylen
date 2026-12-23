import shutil
import xml.etree.ElementTree as ElementTree
from pathlib import Path
from types import MappingProxyType

import pytest

from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.package_request import PackageRequest
from haylen.model.preparation_state import PreparationState
from haylen.model.prepared_project import PreparedProject
from haylen.platforms.desktop import desktop_msix
from haylen.platforms.desktop.desktop_app import DesktopApp
from haylen.platforms.desktop.desktop_backend import DesktopBackend
from haylen.platforms.desktop.desktop_msix import DesktopMsix
from haylen.platforms.desktop.desktop_project import DesktopProject
from tests.platforms.desktop.desktop_fixture import DesktopFixture


class DesktopMsixTest:
    """The MSIX package of a Windows app, packed from the folder of the installed app with the manifest of the template completed from `haylen.json`, the certificate and the plugins, and signed with the certificate that the environment names."""

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    def built(self, fixture: DesktopFixture) -> BuildProduct:
        app = fixture.app({"name": "Notes", "version": "1.2.3", "build": 7, "company": "Notes Studio", "plugins": {"links": {}}}, "notes")
        level = {"type": "fileType", "platforms": ["windows"], "identifier": "com.example.Note", "name": "Note", "extensions": ["note"], "mimeTypes": ["text/x-note"]}
        fixture.plugin(app, "links", ["windows"], [{"type": "urlScheme", "platforms": ["windows"], "scheme": "notes"}, level])
        product = fixture.resolve(app, "windows", Configuration.RELEASE)
        folders = DesktopFixture.folders(product)
        shutil.copytree(DesktopProject.template("windows") / "resources", folders.project / "resources")
        folders.products.mkdir(parents=True)
        (folders.products / "notes.exe").write_bytes(b"MZ")
        state = PreparationState("", DesktopBackend.NAME, "", "", "", None, "", "", MappingProxyType({}))
        return BuildProduct(prepared=PreparedProject(product, folders, folders.project, DesktopBackend.NAME, state, False), path=folders.products, kind="app", components=(), auxiliary=())

    def test_packs_the_installed_app_with_the_completed_manifest_and_signs_the_package(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        built = self.built(fixture)
        request = PackageRequest(DesktopMsix.FORMAT, fixture.folder / "packages", {})
        monkeypatch.setattr(desktop_msix.Host, "system", staticmethod(lambda: "windows"))
        monkeypatch.setattr(DesktopMsix, "makeappx", lambda msix: Path("makeappx.exe"))
        monkeypatch.setattr(fixture.context.process, "capture", lambda command, **options: "CN=Notes Studio\n")
        ran: list[list[str]] = []
        monkeypatch.setattr(fixture.context.process, "run", lambda command, **options: ran.append([str(part) for part in command]))

        with pytest.raises(InvalidOptionError, match='Name one with "HAYLEN_WINDOWS_CERTIFICATE" or "HAYLEN_WINDOWS_CERTIFICATE_THUMBPRINT"'):
            DesktopBackend(fixture.context).package(built, request)

        fixture.context.environment[DesktopMsix.THUMBPRINT] = "0123456789abcdef"
        packaged = DesktopBackend(fixture.context).package(built, request)
        package = fixture.folder / "packages" / "notes-1.2.3-x64.msix"
        staging = built.prepared.folders.root / DesktopMsix.FORMAT
        assert packaged == (str(package),)
        assert ran[0] == ["makeappx.exe", "pack", "/o", "/d", str(staging), "/p", str(package)]
        assert ran[1][:2] == ["cmake", f"-DFILE={package}"]
        staged = sorted(path.relative_to(staging).as_posix() for path in staging.rglob("*") if path.is_file())
        assert staged == [DesktopMsix.MANIFEST, "assets/square-150.png", "assets/square-44.png", "assets/store-logo.png", "notes.exe"]

        root = ElementTree.parse(staging / DesktopMsix.MANIFEST).getroot()
        names = {"m": DesktopMsix.FOUNDATION, "uap": DesktopMsix.UAP}
        identity = root.find("m:Identity", names)
        assert identity is not None
        assert identity.attrib == {"Name": built.prepared.product.app.identifier, "Publisher": "CN=Notes Studio", "Version": "1.2.3.7", "ProcessorArchitecture": "x64"}
        assert root.findtext("m:Properties/m:PublisherDisplayName", namespaces=names) == "Notes Studio"
        application = root.find("m:Applications/m:Application", names)
        assert application is not None
        assert application.get("Executable") == "notes.exe"
        protocols = root.iterfind("m:Applications/m:Application/m:Extensions/uap:Extension/uap:Protocol", names)
        assert [(protocol.get("Name"), protocol.get("Parameters")) for protocol in protocols] == [("notes", '--link "%1"')]
        assert "uap3" in (root.get("IgnorableNamespaces") or "").split()
        associations = list(root.iterfind("m:Applications/m:Application/m:Extensions/uap3:Extension/uap3:FileTypeAssociation", names | {"uap3": DesktopMsix.UAP3}))
        assert [(association.get("Name"), association.get("Parameters")) for association in associations] == [("com-example-note", '--file "%1"')]
        assert [(file_type.text, file_type.get("ContentType")) for file_type in associations[0].iterfind("uap:SupportedFileTypes/uap:FileType", names)] == [(".note", "text/x-note")]

    def test_a_manifest_of_the_app_keeps_the_namespaces_of_its_own_extensions(self, fixture: DesktopFixture):
        desktop = "http://schemas.microsoft.com/appx/manifest/desktop/windows10"
        unused = "http://schemas.microsoft.com/appx/manifest/com/windows10"
        template = (DesktopProject.template("windows") / DesktopMsix.RESOURCES / DesktopMsix.MANIFEST).read_text(encoding="utf-8")
        template = template.replace('IgnorableNamespaces="uap rescap"', f'xmlns:desktop="{desktop}" xmlns:com="{unused}" IgnorableNamespaces="uap rescap desktop com"')
        template = template.replace("</Application>", '<Extensions><desktop:Extension Category="windows.startupTask"/></Extensions></Application>')
        app = DesktopApp.of(AppManifest.load(fixture.app({}, "notes")))
        manifest = DesktopMsix.manifest(template, app, "haylen.json", "CN=Notes", "x64", "10.0.19041.0", (), ())
        assert f'xmlns:desktop="{desktop}"' in manifest
        assert '<desktop:Extension Category="windows.startupTask"' in manifest
        assert 'IgnorableNamespaces="uap rescap desktop"' in manifest

    def test_only_windows_builds_take_the_format(self, fixture: DesktopFixture):
        product = fixture.resolve(fixture.app({}, "notes"), "linux", Configuration.RELEASE)
        folders = DesktopFixture.folders(product)
        state = PreparationState("", DesktopBackend.NAME, "", "", "", None, "", "", MappingProxyType({}))
        built = BuildProduct(prepared=PreparedProject(product, folders, folders.project, DesktopBackend.NAME, state, False), path=folders.products, kind="app", components=(), auxiliary=())
        with pytest.raises(InvalidOptionError, match='packages Windows apps, and this build is for "linux"'):
            DesktopBackend(fixture.context).package(built, PackageRequest(DesktopMsix.FORMAT, fixture.folder / "packages", {}))
