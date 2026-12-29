import json
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.device import Device
from haylen.platforms.apple.apple_launcher import AppleLauncher
from haylen.toolchains.apple_simulators import AppleSimulators
from tests.platforms.apple.apple_fixture import AppleFixture


class AppleLauncherTest:
    """The watch app of a companion, which a run installs with the iPhone app on the watch simulator or the Apple Watch paired with it."""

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
