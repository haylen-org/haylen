import functools
import re

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.development.running_app import RunningApp
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.android.android_launcher import AndroidLauncher
from tests.platforms.android.android_fixture import AndroidFixture


class AndroidLauncherTest:
    @staticmethod
    def adb(command: list[object]) -> str:
        """Answers the commands of adb that list devices and read their properties, for an emulator and a phone that waits for its authorization."""
        arguments = [str(part) for part in command]
        if arguments[1:] == ["devices"]:
            return "List of devices attached\nemulator-5554\tdevice\nR58M\tunauthorized\n\n"
        if arguments[-2:] == ["avd", "name"]:
            return "Pixel_10a\nOK\n"
        if arguments[-1] == "ro.build.version.release":
            return "17\n"
        if arguments[-1] == "ro.product.cpu.abi":
            return "x86_64\n"
        raise AssertionError(f"Unexpected command {arguments}.")

    @staticmethod
    def record(recorded: list[list[str]], command: list[object], **options: object) -> Process.Answer:
        recorded.append([str(part) for part in command[1:]])
        return Process.Answer(0, b"", b"")

    def test_the_log_shows_the_engine_as_it_writes_and_other_tags_with_their_level(self):
        assert AndroidLauncher.log_line("I/haylen  : The app started.") == "The app started."
        assert AndroidLauncher.log_line("W/camera  : No camera.") == "W/camera  : No camera."
        assert AndroidLauncher.log_line("--------- beginning of main") is None

    def test_devices_name_the_emulators_and_the_devices_that_are_not_ready(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        monkeypatch.setattr(fixture.context.process, "capture", AndroidLauncherTest.adb)

        devices = [device.describe() for device in AndroidLauncher(fixture.context).devices()]

        assert devices == [
            {"identifier": "emulator-5554", "name": "Pixel_10a", "kind": "emulator", "system": "Android", "version": "17", "state": "ready", "targets": ["android"]},
            {"identifier": "R58M", "name": "R58M", "kind": "device", "system": "Android", "version": "", "state": "unauthorized", "targets": ["android"]},
        ]

    @staticmethod
    def virtual_device(fixture: AndroidFixture, name: str, display_name: str, image: str, version: str) -> None:
        """A virtual device that Android Studio created, with its system image installed in the Android SDK of the fixture."""
        folder = fixture.tooling.folder / "home" / ".android" / "avd"
        (folder / f"{name}.avd").mkdir(parents=True)
        (folder / f"{name}.ini").write_text(f"avd.ini.encoding=UTF-8\npath={folder / f'{name}.avd'}\ntarget=android-36\n", encoding="utf-8")
        (folder / f"{name}.avd" / "config.ini").write_text(f"avd.ini.displayname={display_name}\nabi.type=x86_64\nimage.sysdir.1={image}/\n", encoding="utf-8")
        (fixture.tooling.folder / "android-sdk" / image).mkdir(parents=True)
        (fixture.tooling.folder / "android-sdk" / image / "build.prop").write_text(f"ro.build.version.release={version}\n", encoding="utf-8")

    def test_devices_list_the_virtual_devices_that_no_emulator_runs_and_the_head_unit_as_off(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        monkeypatch.setattr(fixture.context.process, "capture", AndroidLauncherTest.adb)
        AndroidLauncherTest.virtual_device(fixture, "Pixel_10a", "Pixel 10a", "system-images/android-37/google_apis/x86_64", "17")
        AndroidLauncherTest.virtual_device(fixture, "Wear_Round", "Wear OS Large Round", "system-images/android-36/android-wear/x86_64", "16")
        AndroidLauncherTest.virtual_device(fixture, "Automotive", "Automotive 1024p", "system-images/android-36/android-automotive/x86_64", "16")
        head_unit = fixture.tooling.folder / "android-sdk" / "extras" / "google" / "auto"
        head_unit.mkdir(parents=True)
        (head_unit / Host.executable("desktop-head-unit")).write_text("", encoding="utf-8")
        (head_unit / "source.properties").write_text("Pkg.Desc=Android Auto Desktop Head Unit Emulator\nPkg.Revision=2.1\n", encoding="utf-8")

        devices = [device.describe() for device in AndroidLauncher(fixture.context).devices()]

        assert devices[2:] == [
            {"identifier": "Automotive", "name": "Automotive 1024p", "kind": "emulator", "system": "Android", "version": "16", "state": "off", "targets": ["android"]},
            {"identifier": "Wear_Round", "name": "Wear OS Large Round", "kind": "emulator", "system": "Android", "version": "16", "state": "off", "targets": ["android"]},
            {"identifier": "desktop-head-unit", "name": "Desktop Head Unit", "kind": "head unit", "system": "Android Auto", "version": "2.1", "state": "off", "targets": []},
        ]
        with pytest.raises(UnsupportedTargetError, match=r'The virtual device "Wear_Round" is off. Start it from the Device Manager of Android Studio or with "emulator -avd Wear_Round"'):
            AndroidLauncher(fixture.context).architectures("Wear_Round")
        with pytest.raises(UnsupportedTargetError, match=r"The desktop head unit shows the car display of Android Auto from a connected phone, which runs the app."):
            AndroidLauncher(fixture.context).architectures("desktop-head-unit")

    def test_a_run_builds_for_the_abi_of_the_device_it_plays_on(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        monkeypatch.setattr(fixture.context.process, "capture", AndroidLauncherTest.adb)
        assert AndroidLauncher(fixture.context).architectures(None) == ("x86_64",)
        assert AndroidLauncher(fixture.context).architectures("emulator-5554") == ("x86_64",)

    def test_an_app_built_without_the_abi_of_the_device_stops_before_it_installs(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        monkeypatch.setattr(fixture.context.process, "capture", AndroidLauncherTest.adb)
        prepared = fixture.prepare(fixture.resolve(fixture.app({}), architectures=("arm64-v8a",)))
        product = BuildProduct(prepared=prepared, path=tmp_path / "app.apk", kind="apk", components=(), auxiliary=())
        launch = LaunchRequest("emulator-5554", True, "127.0.0.1", 8000, 4711, {})

        with pytest.raises(UnsupportedTargetError, match=re.escape('runs "x86_64", and the app was built for "arm64-v8a". Build it for the device with "--architecture x86_64"')):
            AndroidLauncher(fixture.context).run(product, launch)

    def test_a_run_follows_the_log_of_the_engine_the_plugins_and_the_java_crashes_and_quitting_stops_the_app(self, tmp_path, monkeypatch):
        fixture = AndroidFixture(tmp_path)
        app = fixture.app({"plugins": {"camera": {}}})
        fixture.plugin(app, "camera", {})
        prepared = fixture.prepare(fixture.resolve(app, architectures=("x86_64",)))
        product = BuildProduct(prepared=prepared, path=tmp_path / "app.apk", kind="apk", components=(), auxiliary=())
        launch = LaunchRequest("emulator-5554", False, "127.0.0.1", 8000, 4711, {}, ("--test", "PLG-030", "a,b"), server_port=7400)
        ran: list[list[str]] = []
        followed: list[list[str]] = []
        stops = []
        monkeypatch.setattr(fixture.context.process, "capture", AndroidLauncherTest.adb)
        monkeypatch.setattr(fixture.context.process, "run", lambda command, **options: ran.append([str(part) for part in command[1:]]))
        monkeypatch.setattr(AndroidLauncher, "pid", lambda self, serial, package: "4242")
        monkeypatch.setattr(AndroidLauncher, "watch", lambda self, run, serial, package, pid: None)
        monkeypatch.setattr(RunningApp, "show", lambda self, device, stop=None: stops.append(stop))
        monkeypatch.setattr(RunningApp, "follow", lambda self, command, **options: followed.append([str(part) for part in command[1:]]))
        stopped: list[list[str]] = []
        monkeypatch.setattr(fixture.context.process, "attempt", functools.partial(AndroidLauncherTest.record, stopped))

        AndroidLauncher(fixture.context).run(product, launch)

        assert followed == [["-s", "emulator-5554", "logcat", "-v", "tag", "--pid=4242", "haylen:V", "camera:V", "AndroidRuntime:E", "*:S"]]
        assert ran[0] == ["-s", "emulator-5554", "install", "-r", str(tmp_path / "app.apk")]
        assert ran[1] == ["-s", "emulator-5554", "reverse", "tcp:7400", "tcp:7400"], "The app reaches the server that plays beside it at its loopback address."
        assert ran[2][-2:] == ["dev.haylen.arguments", "'--server,127.0.0.1:7400,--test,PLG-030,a\\,b'"]

        AndroidLauncher(fixture.context).start("emulator-5554", "com.haylen.app.tests", None, (), {"KIT_KEY": "a,b", "KIT_MODE": "test"})
        assert ran[3][-3:] == ["--esa", "dev.haylen.environment", "'KIT_KEY=a\\,b,KIT_MODE=test'"]

        stops[0]()
        assert stopped == [["-s", "emulator-5554", "reverse", "--remove", "tcp:7400"], ["-s", "emulator-5554", "shell", "am", "force-stop", "com.haylen.app.tests"]]
