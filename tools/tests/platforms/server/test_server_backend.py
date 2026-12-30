from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.invalid_manifest_error import InvalidManifestError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.model.build_product import BuildProduct
from haylen.model.configuration import Configuration
from haylen.model.launch_request import LaunchRequest
from haylen.model.package_request import PackageRequest
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.pipeline.product_files import ProductFiles
from haylen.platforms.server import server_launcher
from haylen.platforms.server.server_backend import ServerBackend
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.native_binaries import NativeBinaries


class ServerBackendTest:
    """The server target builds a Lua or C++ app as the dedicated server of this machine from a CMake project that links the server of the desktop SDK, runs it in development and packages the Release of a Linux server as a container image."""

    class RecordedRun:
        """Stands in for the run of the development tools and records how the backend starts the server."""

        commands: ClassVar[list[tuple[list[str], dict[str, str]]]] = []

        def __init__(self, context: object, product: object, launch: LaunchRequest, reach: object, shipped: Path) -> None:
            self.arguments = ["--dev-server", "ws://127.0.0.1:8000/development"] if launch.development else []
            self.launch_arguments = ["--", *launch.arguments] if launch.arguments else []
            self.environment = {"KIT_KEY": "abc"} if launch.development else {}

        def __enter__(self) -> ServerBackendTest.RecordedRun:
            return self

        def __exit__(self, *_: object) -> None:
            pass

        def show(self, device: str) -> None:
            pass

        def follow(self, command: list, *, cwd: Path, environment: dict[str, str]) -> None:
            ServerBackendTest.RecordedRun.commands.append(([str(part) for part in command], environment))

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    def built(self, fixture: DesktopFixture, app: Path, configuration: Configuration = Configuration.DEBUG) -> BuildProduct:
        """Prepares the server of an app and stands in for its build with an empty folder of products."""
        product = fixture.resolve(app, ServerBackend.TARGET, configuration)
        folders = DesktopFixture.folders(product)
        prepared = ServerBackend(fixture.context).prepare(product, folders)
        folders.products.mkdir(parents=True, exist_ok=True)
        return BuildProduct(prepared=prepared, path=folders.products, kind="app", components=(), auxiliary=())

    def test_the_project_builds_the_app_as_a_server_and_the_image_starts_its_executable(self, fixture: DesktopFixture):
        project = self.built(fixture, fixture.app({}, "Sky Garden")).prepared.project

        values = (project / "app.cmake").read_text(encoding="utf-8")
        assert "haylen_add_app(main LUA SERVER CONTENT" in values
        assert "set(HAYLEN_APP_EXECUTABLE [[sky-garden-server]])" in values
        assert 'ENTRYPOINT ["/opt/server/sky-garden-server"]' in (project / "Dockerfile").read_text(encoding="utf-8")

    def test_a_cpp_server_compiles_its_sources_and_takes_the_executable_that_its_section_names(self, fixture: DesktopFixture):
        app = fixture.cpp_app({"platforms": {"server": {"executableName": "match"}}})
        project = self.built(fixture, app).prepared.project

        values = (project / "app.cmake").read_text(encoding="utf-8")
        assert "haylen_add_app(main CPP SERVER SOURCES" in values
        assert 'ENTRYPOINT ["/opt/server/match"]' in (project / "Dockerfile").read_text(encoding="utf-8")

    @pytest.mark.parametrize("name", ["app", "licenses"])
    def test_a_server_takes_no_name_of_the_folders_next_to_it(self, fixture: DesktopFixture, name: str):
        app = fixture.app({"platforms": {"server": {"executableName": name}}}, "garden")
        with pytest.raises(InvalidManifestError, match=f'gives the executable "{name}", which is the name of a folder next to the executable of a server'):
            self.built(fixture, app)

    @pytest.mark.parametrize(("system", "library", "runtime"), [("linux", "libvendor.so", False), ("windows", "vendor.dll", True)])
    def test_a_server_ships_the_binaries_files_and_licenses_of_its_plugins(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch, system: str, library: str, runtime: bool):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: system))
        monkeypatch.setattr(Host, "architecture", staticmethod(lambda: "x86_64"))
        fixture = DesktopFixture(tmp_path, monkeypatch)
        app = fixture.app({"plugins": {"vendor": {}}}, "garden")
        contributions = [
            {"type": "productLibrary", "platforms": [system], "name": library, "file": library},
            {"type": "productFile", "platforms": [system], "file": "regions.json", "destination": "vendor/regions.json"},
            {"type": "license", "platforms": [system], "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "LICENSE"},
        ]
        plugin = fixture.plugin(app, "vendor", [system], contributions, {"regions.json": "{}", "LICENSE": "License."})
        (plugin / library).write_bytes(NativeBinaries.pe(0x8664) if runtime else NativeBinaries.loaded(62, 4096))

        prepared = self.built(fixture, app).prepared
        files = ProductFiles.folder(prepared.folders)
        assert (HostNativeLibraries.folder(prepared.folders) / library).is_file()
        assert (files / "vendor" / "regions.json").is_file()
        assert (files / "licenses" / "vendor-sdk.txt").read_text(encoding="utf-8") == "License."
        # The engine SDK of the default configuration links the C runtime of a Release, which the Debug server has to link too.
        assert ("set(CMAKE_MSVC_RUNTIME_LIBRARY [[MultiThreadedDLL]])" in (prepared.project / "app.cmake").read_text(encoding="utf-8")) is runtime

    def test_an_image_of_the_app_replaces_the_dockerfile_of_the_template(self, fixture: DesktopFixture):
        app = fixture.app({"platforms": {"server": {"files": {"Dockerfile": "server/Dockerfile"}}}}, "garden")
        (app / "server").mkdir()
        (app / "server" / "Dockerfile").write_text("FROM scratch\n", encoding="utf-8")

        assert (self.built(fixture, app).prepared.project / "Dockerfile").read_text(encoding="utf-8") == "FROM scratch\n"

    def test_only_linux_builds_the_release_of_a_server(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        fixture = DesktopFixture(tmp_path, monkeypatch)

        with pytest.raises(UnsupportedTargetError, match="only a Linux machine builds the Release"):
            self.built(fixture, fixture.app({}, "garden"), Configuration.RELEASE)

    def test_the_server_runs_in_development_with_the_development_server(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(server_launcher, "RunningApp", ServerBackendTest.RecordedRun)
        ServerBackendTest.RecordedRun.commands = []
        product = self.built(fixture, fixture.app({}, "garden"))

        ServerBackend(fixture.context).run(product, LaunchRequest(device=None, development=True, host="127.0.0.1", port=8000, debugger_port=4711, options={}))

        executable = "garden-server.exe" if Host.system() == "windows" else "garden-server"
        assert ServerBackendTest.RecordedRun.commands == [([str(product.path / executable), "--dev-server", "ws://127.0.0.1:8000/development"], {"KIT_KEY": "abc"})]

    def test_the_container_image_ships_a_release(self, fixture: DesktopFixture, tmp_path: Path):
        product = self.built(fixture, fixture.app({}, "garden"))
        request = PackageRequest(format="container", output=tmp_path / "packages", options={})

        with pytest.raises(InvalidOptionError, match='Build it with "--config Release" first'):
            ServerBackend(fixture.context).package(product, request)
