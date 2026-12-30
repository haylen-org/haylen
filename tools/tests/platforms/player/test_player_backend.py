import json
import shutil
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.model.configuration import Configuration
from haylen.model.launch_request import LaunchRequest
from haylen.model.preparation_state import PreparationState
from haylen.model.verification_check import VerificationCheck
from haylen.native.host_engine_parts import HostEngineParts
from haylen.native.host_native_libraries import HostNativeLibraries
from haylen.platforms.player import player_backend
from haylen.platforms.player.player_backend import PlayerBackend
from tests.platforms.desktop.desktop_fixture import DesktopFixture
from tests.support.native_binaries import NativeBinaries


class PlayerBackendTest:
    """The player target stages the package of a Lua app with its plugins and runs it in the desktop player of the SDK of this machine, without compiling anything."""

    class RecordedRun:
        """Stands in for the run of the development tools and records how the backend starts the player."""

        commands: ClassVar[list[tuple[list, dict | None]]] = []

        def __init__(self, context: object, product: object, launch: LaunchRequest, reach: object, shipped: Path) -> None:
            self.developing = launch.development
            self.arguments = ["--dev-server", "ws://127.0.0.1:8000/development"] if launch.development else []
            self.launch_arguments = ["--", *launch.arguments] if launch.arguments else []
            self.environment = {"KIT_KEY": "abc"} if launch.development else {}

        def __enter__(self) -> PlayerBackendTest.RecordedRun:
            return self

        def __exit__(self, *_: object) -> None:
            pass

        def show(self, device: str) -> None:
            pass

        def follow(self, command: list, *, environment: dict | None = None) -> None:
            PlayerBackendTest.RecordedRun.commands.append(([str(part) for part in command], environment))

    built: ClassVar[list[tuple[str, str]]] = []

    @staticmethod
    def build_library(libraries: HostNativeLibraries, source: Path, target: str, title: str, platform: str, package: Path, folder: Path, maps: object) -> Path:
        """Stands in for the build of a shared library and records which target it built."""
        PlayerBackendTest.built.append((target, title))
        library = folder / "out" / HostNativeLibraries.SHARED_LIBRARIES[platform].format(name=target)
        library.parent.mkdir(parents=True)
        library.write_bytes(b"library")
        return library

    @pytest.fixture
    def fixture(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> DesktopFixture:
        return DesktopFixture(tmp_path, monkeypatch)

    def app(self, fixture: DesktopFixture) -> Path:
        app = fixture.app({"plugins": {"helper": {}}}, "garden")
        fixture.plugin(app, "helper", ["macos", "windows", "linux"], [])
        return app

    def test_the_preparation_stages_the_package_with_its_plugins_and_generates_only_the_notices(self, fixture: DesktopFixture):
        product = fixture.resolve(self.app(fixture), "player")
        folders = DesktopFixture.folders(product)
        prepared = PlayerBackend(fixture.context).prepare(product, folders)

        assert (folders.package / "source" / "main.lua").is_file()
        assert (folders.package / "plugins" / "helper" / "plugin.json").is_file()
        assert {path.name for path in folders.project.iterdir()} == {PreparationState.FILE, "licenses"}
        assert prepared.project == folders.project
        assert not PlayerBackend(fixture.context).prepare(fixture.resolve(product.app.folder, "player"), folders).changed

    def test_the_player_loads_the_engine_parts_of_the_plugins_from_their_list(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        PlayerBackendTest.built = []
        monkeypatch.setattr(HostNativeLibraries, "build", PlayerBackendTest.build_library)
        monkeypatch.setattr(player_backend, "RunningApp", PlayerBackendTest.RecordedRun)
        PlayerBackendTest.RecordedRun.commands = []
        app = fixture.app({"plugins": {"camera-kit": {}}}, "camera")
        engine = {"engine": {"cmake": "engine", "entry": "haylen_plugin_camera_kit"}}
        parameters = {
            "zoom": {"type": "number", "description": "The zoom of the camera.", "default": 2},
            "key": {"type": "string", "description": "The key of the client of the service.", "secret": True, "environment": "CAMERA_KIT_KEY", "engine": True},
        }
        fixture.plugin(app, "camera-kit", ["macos", "windows", "linux"], [], {"engine/CMakeLists.txt": ""}, parameters, engine)
        monkeypatch.setitem(fixture.context.environment, "CAMERA_KIT_KEY", "client-key")
        backend = PlayerBackend(fixture.context)
        product = fixture.resolve(app, "player")

        prepared = backend.prepare(product, DesktopFixture.folders(product))
        listed = HostEngineParts.file(prepared.folders)
        library = HostNativeLibraries.SHARED_LIBRARIES[product.primary.platform].format(name="haylen-plugin-camera-kit")

        assert PlayerBackendTest.built == [("haylen-plugin-camera-kit", 'the engine part of the plugin "camera-kit"')]
        assert json.loads(listed.read_text(encoding="utf-8")) == {
            "plugins": [{"id": "camera-kit", "library": library, "entry": "haylen_plugin_camera_kit", "scope": "engine", "chooses": [], "parameters": {"zoom": 2, "key": "client-key"}}]
        }
        assert "client-key" not in "".join(path.read_text(encoding="utf-8", errors="replace") for path in prepared.folders.package.rglob("*") if path.is_file())
        assert (listed.parent / library).is_file()
        backend.run(backend.build(prepared), LaunchRequest(None, True, "127.0.0.1", 8000, 4711, {}, ("--test", "PLG-030")))
        command = PlayerBackendTest.RecordedRun.commands[0][0]
        assert command[3:7] == ["--plugins", str(listed), "--licenses", str(prepared.folders.project / "licenses")]
        assert command[-3:] == ["--", "--test", "PLG-030"]

    def test_a_library_that_the_project_of_a_part_puts_beside_its_own_goes_with_it(self, tmp_path):
        output, folder = tmp_path / "out", tmp_path / "plugins"
        output.mkdir()
        folder.mkdir()
        for name in ("libhaylen-plugin-camera.so", "libcamera-sdk.so", "camera.a"):
            (output / name).touch()
        HostEngineParts.copy_companions(output / "libhaylen-plugin-camera.so", folder)
        assert [path.name for path in folder.iterdir()] == ["libcamera-sdk.so"]

    def test_the_binaries_and_files_of_a_plugin_lie_beside_the_engine_parts_that_the_player_loads(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(player_backend, "RunningApp", PlayerBackendTest.RecordedRun)
        PlayerBackendTest.RecordedRun.commands = []
        system = Host.system()
        machine = Host.architecture() == "arm64"
        binary = {
            "macos": NativeBinaries.macho([0x0100000C if machine else 0x01000007]),
            "windows": NativeBinaries.pe(0xAA64 if machine else 0x8664),
            "linux": NativeBinaries.loaded(183 if machine else 62, 4096),
        }[system]
        app = fixture.app({"plugins": {"vendor": {}}}, "vendor-app")
        contributions = [
            {"type": "productLibrary", "platforms": [system], "name": "vendor.lib", "file": "vendor/library"},
            {"type": "helperExecutable", "platforms": [system], "name": "vendor-helper", "file": "vendor/library"},
            {"type": "productFile", "platforms": [system], "file": "vendor/servers.json", "destination": "vendor/servers.json"},
            {"type": "license", "platforms": [system], "name": "vendor-sdk", "license": "LicenseRef-Vendor", "file": "vendor/LICENSE"},
        ]
        plugin = fixture.plugin(app, "vendor", [system], contributions, {"vendor/servers.json": "{}", "vendor/LICENSE": "License."})
        (plugin / "vendor" / "library").write_bytes(binary)
        backend = PlayerBackend(fixture.context)
        product = fixture.resolve(app, "player")
        prepared = backend.prepare(product, DesktopFixture.folders(product))

        folder = HostEngineParts.folder(prepared.folders)
        assert (folder / "vendor.lib").read_bytes() == binary
        assert (folder / "vendor-helper").is_file()
        assert (folder / "vendor" / "servers.json").read_text(encoding="utf-8") == "{}"
        assert (prepared.project / "licenses" / "vendor-sdk.txt").read_text(encoding="utf-8") == "License."
        backend.run(backend.build(prepared), LaunchRequest(None, False, "127.0.0.1", 8000, 4711, {}))
        assert PlayerBackendTest.RecordedRun.commands[0][0][1:3] == ["--native", str(folder)]

    def test_the_player_has_no_release(self, fixture: DesktopFixture):
        product = fixture.resolve(self.app(fixture), "player", Configuration.RELEASE)
        with pytest.raises(UnsupportedTargetError, match='so it has no "Release" configuration'):
            PlayerBackend(fixture.context).prepare(product, DesktopFixture.folders(product))

    def test_the_verification_finds_a_plugin_that_the_staged_package_lacks(self, fixture: DesktopFixture):
        backend = PlayerBackend(fixture.context)
        product = fixture.resolve(self.app(fixture), "player")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))
        assert backend.verify(built).passed

        shutil.rmtree(built.path / "plugins" / "helper")
        failures = backend.verify(built).failures
        assert [check.name for check in failures] == ["plugins"]
        assert failures[0].outcome is VerificationCheck.Outcome.FAILED

    def test_the_verification_looks_for_the_entry_of_the_language_runtime_of_the_app(self, fixture: DesktopFixture):
        app = fixture.app({"kind": "tiny", "plugins": {"tiny": {}}}, "tiny-app")
        (app / "source" / "tiny").mkdir(parents=True)
        (app / "source" / "tiny" / "main.tiny").write_text("log Hello\n", encoding="utf-8")
        runtime = {
            "type": "languageRuntime",
            "platforms": ["macos", "windows", "linux"],
            "kind": "tiny",
            "folder": "source/tiny",
            "extensions": [".tiny"],
            "entry": "source/tiny/main.tiny",
            "modes": ["interpreted"],
        }
        fixture.plugin(app, "tiny", ["macos", "windows", "linux"], [runtime])
        backend = PlayerBackend(fixture.context)
        product = fixture.resolve(app, "player")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))
        assert backend.verify(built).passed

        (built.path / "source" / "tiny" / "main.tiny").unlink()
        failures = backend.verify(built).failures
        assert [check.name for check in failures] == ["package"]
        assert 'lacks "source/tiny/main.tiny"' in failures[0].detail

    def test_the_run_starts_the_player_of_the_sdk_in_development(self, fixture: DesktopFixture, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(player_backend, "RunningApp", PlayerBackendTest.RecordedRun)
        PlayerBackendTest.RecordedRun.commands = []
        backend = PlayerBackend(fixture.context)
        product = fixture.resolve(self.app(fixture), "player")
        built = backend.build(backend.prepare(product, DesktopFixture.folders(product)))
        backend.run(built, LaunchRequest(None, True, "127.0.0.1", 8000, 4711, {}))

        command, environment = PlayerBackendTest.RecordedRun.commands[0]
        plugins = str(HostEngineParts.file(built.prepared.folders))
        assert command == [
            str(product.primary.sdk.file("player")),
            "--dev-server",
            "ws://127.0.0.1:8000/development",
            "--plugins",
            plugins,
            "--licenses",
            str(built.prepared.folders.project / "licenses"),
            str(built.path),
        ]
        assert built.auxiliary == (product.primary.sdk.file("player"), HostNativeLibraries.folder(built.prepared.folders), HostEngineParts.file(built.prepared.folders))
        assert json.loads(HostEngineParts.file(built.prepared.folders).read_text(encoding="utf-8")) == {"plugins": []}
        capture = {"MTL_CAPTURE_ENABLED": "1"} if Host.system() == "macos" else {}
        assert environment == {"KIT_KEY": "abc", **capture}

        (HostNativeLibraries.folder(built.prepared.folders) / "libglue.so").write_bytes(b"glue")
        backend.run(built, LaunchRequest(None, True, "127.0.0.1", 8000, 4711, {}))
        assert PlayerBackendTest.RecordedRun.commands[1][0][3:5] == ["--native", str(HostNativeLibraries.folder(built.prepared.folders))]
