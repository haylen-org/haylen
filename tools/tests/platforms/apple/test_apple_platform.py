import json
from pathlib import Path

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.model.app_colors import AppColors
from haylen.model.app_kind import AppKind
from haylen.platforms.apple.apple_platform import ApplePlatform
from haylen.platforms.apple.apple_port import ApplePort
from haylen.platforms.apple.apple_project import AppleProject
from haylen.platforms.apple.splash_catalog import SplashCatalog
from haylen.toolchains.apple_sdk import AppleSdk
from haylen.toolchains.apple_simulators import AppleSimulators
from haylen.toolchains.simulator_diagnostics import SimulatorDiagnostics
from tests.platforms.apple.apple_fixture import AppleFixture
from tests.support.phone_simulator import PhoneSimulator
from tests.support.recorded_commands import RecordedCommands


class ApplePlatformTest:
    """The targets of the Apple backend and the slices of its engine port, which match by what they describe, the template of the targets and the splash of their launch screens."""

    @pytest.fixture
    def apple(self, tmp_path, monkeypatch) -> AppleFixture:
        return AppleFixture(tmp_path, monkeypatch)

    def test_every_target_has_the_slice_of_the_engine_port_that_serves_it(self, apple):
        for target in ApplePlatform.ALL:
            port, port_target = apple.registry.port_for(apple.registry.target(target.name))
            assert (port.name, port_target.name) == ("apple", target.slice)

    def test_the_mac_target_is_the_default_of_cpp_apps_on_macos(self, apple, monkeypatch):
        monkeypatch.setattr("haylen.core.host.Host.system", staticmethod(lambda: "macos"))
        assert apple.registry.default_target(AppKind.CPP).name == "macos"

    def test_visionos_builds_its_own_slices_and_takes_the_platform_visionos(self):
        device = AppleSdk.cmake_options("xros", "arm64")
        assert "-DCMAKE_SYSTEM_NAME=visionOS" in device
        assert "-DCMAKE_OSX_SYSROOT=xros" in device
        assert "-DCMAKE_OSX_SYSROOT=xrsimulator" in AppleSdk.cmake_options("xros-simulator", "arm64")
        assert (ApplePlatform.named("visionos").slice, ApplePlatform.named("visionos-simulator").slice) == ("xros", "xros-simulator")
        assert ApplePlatform.named("visionos-simulator").platform == "visionos"
        assert tuple(ApplePlatform.named("visionos-simulator").target.architectures) == ("arm64",)

    @pytest.mark.parametrize(
        ("name", "library"),
        [
            ("macos", "msl-macos=macosx,air64-apple-macos{macOS}"),
            ("catalyst", "msl-ios=macosx,air64-apple-ios{catalyst}-macabi"),
            ("ios", "msl-ios=iphoneos,air64-apple-ios{iOS}"),
            ("ios-simulator", "msl-ios-simulator=iphonesimulator,air64-apple-ios{iOS}-simulator"),
            ("tvos", "msl-ios=appletvos,air64-apple-tvos{tvOS}"),
            ("visionos", "msl-ios=xros,air64-apple-xros{visionOS}"),
            ("visionos-simulator", "msl-ios-simulator=xrsimulator,air64-apple-xros{visionOS}-simulator"),
        ],
    )
    def test_the_shaders_of_an_app_take_the_metal_libraries_of_the_kind_of_device_of_the_target(self, apple, name, library):
        versions = {**AppleSdk.MINIMUM_VERSIONS, "catalyst": ApplePlatform.named("catalyst").target.minimum_system_version}
        assert apple.registry.target(name).metal_library == library.format(**versions)

    def test_a_request_builds_the_architectures_of_a_slice_that_it_names(self):
        simulator = ApplePlatform.of_slice("ios-simulator")
        assert ApplePort.architectures(simulator, None) == ("arm64", "x86_64")
        assert ApplePort.architectures(simulator, ("arm64",)) == ("arm64",)
        with pytest.raises(UnsupportedTargetError, match='"xros-simulator" builds "arm64"'):
            ApplePort.architectures(ApplePlatform.of_slice("xros-simulator"), ("x86_64",))

    def test_simulators_and_this_mac_build_the_architecture_of_this_mac(self):
        assert ApplePlatform.named("ios-simulator").default_architectures("x86_64") == ("x86_64",)
        assert ApplePlatform.named("visionos-simulator").default_architectures("x86_64") == ("arm64",)
        assert ApplePlatform.named("ios").default_architectures("x86_64") == ("arm64",)

    def test_extensions_build_for_every_apple_platform_but_mac_catalyst(self, apple):
        app = apple.app({"plugins": {"shelf": {}}})
        extension = {"type": "apple.appExtension", "platforms": ["catalyst"], "name": "Shelf", "kind": "appExtension", "point": "com.apple.tv-top-shelf", "sources": "shelf"}
        apple.plugin(app, "shelf", {"platforms": ["catalyst"], "contributions": [extension]})
        with pytest.raises(UnsupportedTargetError, match=r'"apple.appExtension" .* no backend of "catalyst" reads'):
            apple.resolve(app, "catalyst")

    def test_a_missing_runtime_names_the_platform_that_xcodebuild_downloads(self, tmp_path):
        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps({"devices": {}}))
        with pytest.raises(UnsupportedTargetError, match='"xcodebuild -downloadPlatform visionOS"'):
            AppleSimulators(recorded.context).find("xrOS", None)

    def test_a_simulator_that_is_off_boots_then_waits_and_shuts_down_afterwards(self, tmp_path, monkeypatch):
        # The flag of `bootstatus` that boots fails with "Invalid argument" on the foldable iPhone, so booting and waiting are two commands.
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch)
        with AppleSimulators(recorded.context).booted("iOS", "PHONE"):
            pass
        boot = [["xcrun", "simctl", "boot", "PHONE"], ["xcrun", "simctl", "bootstatus", "PHONE"]]
        assert recorded.commands[2:4] == boot
        assert recorded.commands[4][:6] == ["xcrun", "simctl", "spawn", "PHONE", "log", "show"]
        assert recorded.commands[4][-1] == AppleSimulators.NOTIFICATION_SOURCES
        assert recorded.commands[-1] == ["xcrun", "simctl", "shutdown", "PHONE"]

    def test_a_booted_ios_simulator_waits_for_its_notification_center_and_shuts_down_when_it_never_loads(self, tmp_path, monkeypatch):
        # An app that installs before the notification center loaded its apps never shows a notification, which a runner of CI that builds while the simulator boots showed for minutes.
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch, "")
        monkeypatch.setattr(AppleSimulators, "NOTIFICATION_SECONDS", 0)
        with pytest.raises(BuildError, match=r'did not load its apps .* The simulator is "Booted"'), AppleSimulators(recorded.context).booted("iOS", "PHONE"):
            pass
        assert recorded.commands[-1] == ["xcrun", "simctl", "shutdown", "PHONE"]
        tvs = {"udid": "TV", "name": "Apple TV", "state": "Shutdown"}
        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps({"devices": {"com.apple.CoreSimulator.SimRuntime.tvOS-27-0": [tvs]}}))
        with AppleSimulators(recorded.context).booted("tvOS", "TV"):
            pass
        assert not any("log" in command for command in recorded.commands)

    def test_a_simulator_that_stops_during_the_wait_says_so_keeps_its_logs_and_is_not_shut_down_again(self, tmp_path, monkeypatch):
        # A runner of CI shut the simulator down during the wait, and shutting it down again failed with "Unable to shutdown device in current state: Shutdown", which hid why the wait ended.
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch, "", stops=True)
        (tmp_path / "CoreSimulator.log").write_text("Before the run.\n", encoding="utf-8")
        simulators = AppleSimulators(recorded.context)
        simulator = simulators.find("iOS", "PHONE")
        kept = tmp_path / "results"
        with pytest.raises(BuildError, match=r'"iPhone 18 Pro" stopped \d+ seconds after its boot, .* the Mac lists it as "Shutdown"') as failure, simulators.use(simulator, "iOS", kept):
            pass
        assert failure.value.details == "Unable to lookup in current state: Shutdown"
        assert ["xcrun", "simctl", "shutdown", "PHONE"] not in recorded.commands
        assert json.loads((kept / SimulatorDiagnostics.SIMULATOR_FILE).read_text(encoding="utf-8"))["stateAtTheEnd"] == "Shutdown"
        log = next(command for command in recorded.commands if command[:2] == ["log", "show"])
        assert log[:4] == ["log", "show", "-D", str(tmp_path / "data" / "var" / "db" / "diagnostics")]
        assert (kept / SimulatorDiagnostics.LOG_FILE).read_text(encoding="utf-8") == "The log of the store of the simulator."
        assert (kept / SimulatorDiagnostics.SERVICE_FILE).read_bytes() == b""

    def test_the_output_of_a_run_whose_simulator_stopped_keeps_the_last_lines_of_its_logs(self, tmp_path, monkeypatch):
        # The kept folder of a run of CI lasts three days, so the log of the job, which lasts longer, holds why the simulator stopped.
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch, "", stops=True)
        simulators = AppleSimulators(recorded.context)
        with pytest.raises(BuildError), simulators.use(simulators.find("iOS", "PHONE"), "iOS", tmp_path / "results"):
            pass
        assert 'The last lines of the unified log of the simulator "iPhone 18 Pro", which end where it stopped:\nThe log of the store of the simulator.\n' in recorded.output.getvalue()

    def test_the_lines_of_a_stop_are_the_end_of_a_log_without_its_clients_and_with_repeats_folded(self, monkeypatch):
        service = (
            b"Dec 16 18:45:43 host com.apple.CoreSimulator.simctl[39678] <Notice>: Connecting to the service.\n"
            b"Dec 16 18:45:44 host CoreSimulatorService[2015] <Error>: Failed to get a device identity.\n"
            b"Dec 16 18:45:45 host CoreSimulatorService[2015] <Error>: Failed to get a device identity.\n"
            b"Dec 16 18:53:41 host CoreSimulatorService[2015] <Notice>: Device PHONE moved to the state Shutting Down.\n"
        )
        assert SimulatorDiagnostics.stop_lines(service, SimulatorDiagnostics.CLIENT_LINE) == [
            "Dec 16 18:45:45 host CoreSimulatorService[2015] <Error>: Failed to get a device identity. (and 1 lines more like it)",
            "Dec 16 18:53:41 host CoreSimulatorService[2015] <Notice>: Device PHONE moved to the state Shutting Down.",
        ]
        unified = "".join(f"2026-12-16 19:09:{second:02}.809 Df launchd_sim[1:2] Line {second}.\n" for second in range(60)).encode()
        assert SimulatorDiagnostics.stop_lines(unified)[0].endswith("Line 20.")
        assert len(SimulatorDiagnostics.stop_lines(unified)) == SimulatorDiagnostics.STOP_LINES
        monkeypatch.setattr(SimulatorDiagnostics, "STOP_BYTES", 100)
        assert SimulatorDiagnostics.stop_lines(unified) == ["2026-12-16 19:09:59.809 Df launchd_sim[1:2] Line 59."]

    def test_a_failure_of_a_simulator_that_stopped_stays_the_error_of_the_run(self, tmp_path, monkeypatch):
        stopped = {"now": False}
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch, stopped=stopped)
        simulators = AppleSimulators(recorded.context)
        with pytest.raises(BuildError, match=r"The UI tests failed\.$"), simulators.use(simulators.find("iOS", "PHONE"), "iOS"):
            stopped["now"] = True
            raise BuildError("The UI tests failed.")
        assert ["xcrun", "simctl", "shutdown", "PHONE"] not in recorded.commands

    def test_a_simulator_that_booted_since_it_was_found_is_neither_booted_nor_shut_down_again(self, tmp_path):
        # The UI tests build their runner between finding a simulator and using it, and another run may boot it meanwhile.
        phone = {"udid": "PHONE", "name": "iPhone 18 Pro", "state": "Booted", "dataPath": str(tmp_path / "data")}
        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps({"devices": {"com.apple.CoreSimulator.SimRuntime.iOS-27-2": [phone]}}))
        with AppleSimulators(recorded.context).use({**phone, "state": "Shutdown"}, "iOS"):
            pass
        assert recorded.commands == [["xcrun", "simctl", "list", "devices", "--json"]]

    @staticmethod
    def refuse_install(command: list, **options: object) -> None:
        raise BuildError('The command "xcrun" failed with exit code 149, and its output above shows why.')

    def test_an_install_on_a_simulator_that_stopped_names_the_simulator_and_its_state_and_boots_nothing(self, tmp_path, monkeypatch):
        # A simulator may shut down before the app installs, such as on a runner of CI, and the install then fails with "Unable to lookup in current state: Shutdown" alone.
        stopped = {"now": False}
        recorded = PhoneSimulator.recorded(tmp_path, monkeypatch, stopped=stopped)
        simulators = AppleSimulators(recorded.context)
        with simulators.use(simulators.find("iOS", "PHONE"), "iOS") as simulator:
            recorded.context.process.run = ApplePlatformTest.refuse_install
            with pytest.raises(BuildError, match=r"exit code 149, and its output above shows why\.$"):
                simulators.install(simulator, "iOS", tmp_path / "Tests.app")
            stopped["now"] = True
            with pytest.raises(BuildError, match=r'^The simulator "iPhone 18 Pro" stopped before the app installed on it, and the Mac lists it as "Shutdown"\. Run the command again'):
                simulators.install(simulator, "iOS", tmp_path / "Tests.app")
        assert [command for command in recorded.commands if command[2] in ("boot", "shutdown")] == [["xcrun", "simctl", "boot", "PHONE"]]

    def test_an_install_on_an_apple_tv_simulator_brings_the_home_screen_to_the_front_before_it_ends_the_app_that_runs(self, tmp_path):
        # An app of the Apple TV that ended in front queued a return to the home screen, which covered the app that launched next in 4 of 10 runs.
        booted = {"udid": "TV", "name": "Apple TV", "state": "Booted"}
        recorded = RecordedCommands(tmp_path, answer=lambda command: json.dumps({"devices": {"com.apple.CoreSimulator.SimRuntime.tvOS-27-0": [booted]}}))
        simulators = AppleSimulators(recorded.context)
        app = tmp_path / "Tests.app"

        simulators.install(booted, "tvOS", app)
        assert recorded.commands == [["xcrun", "simctl", "launch", "TV", "com.apple.HeadBoard"], ["xcrun", "simctl", "install", "TV", str(app)]]
        recorded.commands.clear()
        simulators.install({**booted, "udid": "PHONE"}, "iOS", app)
        assert recorded.commands == [["xcrun", "simctl", "install", "PHONE", str(app)]]

        recorded.context.process.run = ApplePlatformTest.refuse_install
        with pytest.raises(BuildError, match=r'^The home screen of the simulator "Apple TV" did not come to the front, .* Restart the simulator and run the command again\.$'):
            simulators.install(booted, "tvOS", app)

    def test_the_diagnostics_keep_what_the_service_wrote_during_the_run_and_the_crash_reports_of_the_simulator(self, tmp_path):
        assert SimulatorDiagnostics.service_log(b"before\nduring\n", 7) == b"during\n"
        assert SimulatorDiagnostics.service_log(b"new log\n", 100) == b"new log\n"
        reports = tmp_path / "reports"
        reports.mkdir()
        (reports / "SpringBoard.ips").write_text("/Devices/PHONE/data/Containers", encoding="utf-8")
        (reports / "Other.ips").write_text("/Devices/OTHER/data/Containers", encoding="utf-8")
        assert [path.name for path in SimulatorDiagnostics.crash_reports(reports, "PHONE", 0.0)] == ["SpringBoard.ips"]
        assert SimulatorDiagnostics.crash_reports(reports, "PHONE", 4102444800.0) == []
        assert SimulatorDiagnostics.log_command(Path("/data"), 1764190000.4) == ["log", "show", "-D", str(Path("/data/var/db/diagnostics")), "--start", "@1764190000", "--style", "compact"]

    def test_storyboards_of_apple_tv_are_documents_of_apple_tv(self):
        # The interface compiler of tvOS fails without a message on a storyboard of the iOS document type.
        for path in AppleProject.TEMPLATE.rglob("*.storyboard"):
            text = path.read_text(encoding="utf-8")
            assert ('targetRuntime="AppleTV"' in text) == ('type="com.apple.InterfaceBuilder.AppleTV.Storyboard"' in text), path

    def test_launch_screens_center_the_logo_in_the_whole_view(self):
        # The engine covers the window with the same storyboard, whose safe area differs from the one of the system launch screen on an iPad, so a logo placed by the safe area would move as the cover takes over.
        for path in AppleProject.TEMPLATE.rglob("*.storyboard"):
            text = path.read_text(encoding="utf-8")
            assert 'secondItem="safe"' not in text, path
            assert 'firstItem="logo" firstAttribute="centerY" secondItem="root" secondAttribute="centerY"' in text, path

    def test_the_dark_background_becomes_the_dark_appearance(self):
        colorset = SplashCatalog.colorset((16, 20, 24, 255), (0, 0, 0, 255))
        assert len(colorset["colors"]) == 2
        assert "appearances" not in colorset["colors"][0]
        assert colorset["colors"][1]["appearances"] == [{"appearance": "luminosity", "value": "dark"}]
        assert colorset["colors"][1]["color"]["components"]["red"] == "0.000"
        assert len(SplashCatalog.colorset((16, 20, 24, 255), None)["colors"]) == 1
        assert AppColors.components("#80102030") == (16, 32, 48, 128)
        assert AppColors.components("#102030") == (16, 32, 48, 255)

    def test_launch_screens_show_the_logo_and_background_of_the_splash(self, apple):
        app = apple.app({"splash": {"background": "#FF101418"}, "clearColor": "#FF000000"})
        project = apple.prepare(app).folders.project
        background = json.loads((project / "Splash.xcassets" / "splash-background.colorset" / "Contents.json").read_text(encoding="utf-8"))
        assert background["colors"][0]["color"]["components"]["green"] == "0.078"
        assert (project / "Splash.xcassets" / "splash-logo.imageset" / "splash-logo.svg").is_file()
        assert not (apple.prepare(app, "macos").folders.project / "Splash.xcassets").exists()
