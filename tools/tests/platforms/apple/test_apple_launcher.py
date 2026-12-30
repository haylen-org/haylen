import contextlib
import json
import plistlib
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.development.running_app import RunningApp
from haylen.model.build_product import BuildProduct
from haylen.model.device import Device
from haylen.model.launch_request import LaunchRequest
from haylen.platforms.apple import apple_launcher
from haylen.platforms.apple.apple_launcher import AppleLauncher
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.toolchains.apple_simulators import AppleSimulators
from tests.platforms.apple.apple_fixture import AppleFixture


class AppleLauncherTest:
    """The order in which a run brings an app to the front of a simulator, and the watch app of a companion, which a run installs with the iPhone app on the watch simulator or the Apple Watch paired with it."""

    PHONE: ClassVar[dict[str, str]] = {"udid": "A", "name": "iPhone 17e"}

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    @staticmethod
    def app(folder: Path) -> Path:
        """An iPhone app that embeds the watch app "Notes Watch"."""
        (folder / "App.app" / "Watch" / "Notes Watch.app").mkdir(parents=True)
        return folder / "App.app"

    @staticmethod
    def simctl(pairs: dict, command: list[str]) -> str:
        """Answers the lists of simctl: the pairs of watch simulators with iPhone simulators, and every simulator as booted."""
        if command[:4] == ["xcrun", "simctl", "list", "pairs"]:
            return json.dumps({"pairs": pairs})
        watches = [{"udid": udid, "state": "Booted"} for udid in ("W", "U")]
        return json.dumps({"devices": {"com.apple.CoreSimulator.SimRuntime.watchOS-26-0": watches}})

    def test_a_simulator_run_installs_the_watch_app_on_the_active_watch_of_the_iphone_simulator_or_the_one_it_names(self, apple, tmp_path):
        app = AppleLauncherTest.app(tmp_path)
        watch_app = str(app / "Watch" / "Notes Watch.app")
        pairs = {
            "P": {"watch": {"udid": "U", "name": "Apple Watch SE", "state": "Booted"}, "phone": {"udid": "A"}, "state": "(inactive, disconnected)"},
            "Q": {"watch": {"udid": "W", "name": "Apple Watch Series 11", "state": "Booted"}, "phone": {"udid": "A"}, "state": "(active, connected)"},
        }
        apple.recorded.answer = lambda command: AppleLauncherTest.simctl(pairs, command)
        launcher = AppleLauncher(apple.context)
        simulators = AppleSimulators(apple.context)

        with launcher.watch_on_simulator(simulators, AppleLauncherTest.PHONE, app, None):
            assert ["xcrun", "simctl", "install", "W", watch_app] in apple.recorded.commands
        with launcher.watch_on_simulator(simulators, AppleLauncherTest.PHONE, app, "Apple Watch SE"):
            assert ["xcrun", "simctl", "install", "U", watch_app] in apple.recorded.commands
        with (
            pytest.raises(UnsupportedTargetError, match=r'No watch simulator paired with the iPhone simulator "iPhone 17e" has the name or identifier "Z".'),
            launcher.watch_on_simulator(simulators, AppleLauncherTest.PHONE, app, "Z"),
        ):
            pass

        apple.recorded.answer = lambda command: AppleLauncherTest.simctl({}, command)
        installs = len([command for command in apple.recorded.commands if command[2] == "install"])
        with launcher.watch_on_simulator(simulators, AppleLauncherTest.PHONE, app, None):
            pass
        assert len([command for command in apple.recorded.commands if command[2] == "install"]) == installs
        assert 'pairs with no watch simulator, so the watch app "Notes Watch" stays out.' in apple.recorded.output.getvalue()

    @pytest.mark.parametrize(
        ("name", "runtime", "device", "home"),
        [("tvos-simulator", "tvOS-27-0", "Apple TV 4K", [["launch", "S", "com.apple.HeadBoard"]]), ("ios-simulator", "iOS-27-0", "iPhone 17e", [])],
    )
    def test_a_simulator_run_shows_the_home_screen_of_the_apple_tv_then_installs_the_app_and_then_launches_it(self, apple, tmp_path, monkeypatch, name, runtime, device, home):
        """A tvOS whose app in front ends returns to its home screen a moment later, over an app that launched meanwhile, so the old app ends behind the home screen before the new one launches."""
        simulator = {"udid": "S", "name": device, "state": "Booted", "deviceTypeIdentifier": f"com.apple.CoreSimulator.SimDeviceType.{device.replace(' ', '-')}"}
        apple.recorded.answer = lambda command: json.dumps({"devices": {f"com.apple.CoreSimulator.SimRuntime.{runtime}": [simulator]}})
        monkeypatch.setattr(RunningApp, "follow", lambda run, command, **options: apple.recorded.run(command, **options))
        monkeypatch.setattr(apple_launcher, "UnifiedLog", lambda *arguments: contextlib.nullcontext())
        app = tmp_path / "App.app"
        app.mkdir()
        (app / "Info.plist").write_bytes(plistlib.dumps({"CFBundleIdentifier": "com.haylen.app.notes", "CFBundleExecutable": "App"}))
        prepared = apple.prepare(apple.app({"identifier": "com.haylen.app.notes"}), name)
        product = BuildProduct(prepared=prepared, path=app, kind="app", components=(), auxiliary=())
        apple.recorded.commands.clear()

        AppleLauncher(apple.context).run(product, LaunchRequest("S", False, None, 8000, 4711, {}), ApplePlatform.named(name))

        changes = [command[2:] for command in apple.recorded.commands if command[:2] == ["xcrun", "simctl"] and command[2] != "list"]
        assert changes == [*home, ["install", "S", str(app)], ["launch", "--console-pty", "--terminate-running-process", "S", "com.haylen.app.notes"]]

    @staticmethod
    def devicectl(command: list[str]) -> str:
        """Writes what devicectl reports into the file that its command names: an iPhone paired with two watches, of which the second is active, and the watches that this Mac reaches."""
        output = Path(command[command.index("--json-output") + 1])
        if command[2:4] == ["list", "devices"]:
            watches = [("W1", "Work Watch"), ("W2", "Home Watch")]
            devices = [{"properties": {"hardware": {"fidelity": "physical", "osPlatform": "watchOS", "udid": udid}, "state": {"name": name}}} for udid, name in watches]
            output.write_text(json.dumps({"result": {"devices": devices}}), encoding="utf-8")
        else:
            pairs = [{"active": False, "connected": True, "device": {"udid": "W1"}}, {"active": True, "connected": True, "device": "W2"}]
            output.write_text(json.dumps({"result": {"properties": {"pairing": {"companionDevicePairingInfo": {"role": "phone", "pairs": pairs}}}}}), encoding="utf-8")
        return ""

    def test_a_device_run_installs_the_watch_app_on_the_active_watch_of_the_iphone_or_the_one_it_names(self, apple, tmp_path):
        app = AppleLauncherTest.app(tmp_path)
        watch_app = str(app / "Watch" / "Notes Watch.app")
        apple.recorded.answer = AppleLauncherTest.devicectl
        phone = Device(identifier="P", name="Notes iPhone", kind="device", system="iOS", version="27.0", state="connected", targets=("ios",))
        launcher = AppleLauncher(apple.context)

        launcher.watch_on_device(phone, app, None)
        assert apple.recorded.commands[-1] == ["xcrun", "devicectl", "device", "install", "app", "--device", "W2", watch_app]
        launcher.watch_on_device(phone, app, "Work Watch")
        assert apple.recorded.commands[-1] == ["xcrun", "devicectl", "device", "install", "app", "--device", "W1", watch_app]
        with pytest.raises(UnsupportedTargetError, match=r'No Apple Watch paired with "Notes iPhone" has the name or identifier "W3".'):
            launcher.watch_on_device(phone, app, "W3")
