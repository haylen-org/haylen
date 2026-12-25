import functools
import json
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import ClassVar

import pytest

from haylen.core.host import Host
from haylen.core.repository import Repository
from haylen.engine.apple_device_gpu_tests import AppleDeviceGpuTests
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmarks import Benchmarks
from haylen.toolchains.shader_compiler import ShaderCompiler
from tests.support.recorded_commands import RecordedCommands


class AppleBenchmarksTest:
    """The benchmarks of Apple simulators and devices, with the tools of Xcode recorded: a simulator runs the program and a device the test app, each built for the SDK of its system, and the rows come back from the file that each one can write."""

    ROW: ClassVar[dict[str, object]] = {"name": "1000 bodies", "average": 1.5, "p50": 1.25, "p95": 2.0, "p99": 3.0, "runs": 40, "columns": {}}

    @pytest.fixture(autouse=True)
    def mac(self, tmp_path: Path, monkeypatch: pytest.MonkeyPatch):
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        monkeypatch.setattr(Host, "architecture", staticmethod(lambda: "arm64"))
        monkeypatch.setattr(ShaderCompiler, "found", {"compiler": tmp_path / "haylen-shaderc"})
        monkeypatch.setattr(Repository, "ENGINE_BUILDS", tmp_path / "engine")

    @staticmethod
    def simulators(listing: str, command: list[str]) -> str:
        return listing if "simctl" in command else ""

    @staticmethod
    def spawn(launched: list[list[str]], command: Sequence[object], env: Mapping[str, str], seconds: float) -> int:
        """A program in a simulator, which writes its rows into the file of this Mac that its environment names."""
        launched.append([str(part) for part in command])
        Path(env[f"SIMCTL_CHILD_{BenchmarkResults.VARIABLE}"]).write_text(json.dumps(AppleBenchmarksTest.ROW), encoding="utf-8")
        return 0

    @staticmethod
    def launch(launched: list[list[str]], command: Sequence[object], seconds: float) -> int:
        launched.append([str(part) for part in command])
        return 0

    @staticmethod
    def copy(output: Path, command: list[str]) -> str:
        """The copy of the files of the test app from the device, which brings the rows."""
        if "copy" in command:
            output.mkdir(parents=True)
            (output / BenchmarkResults.FILE).write_text(json.dumps(AppleBenchmarksTest.ROW), encoding="utf-8")
        return ""

    def test_a_simulator_of_each_system_runs_the_program_and_writes_its_rows_on_this_mac(self, tmp_path: Path):
        for target, family, sdk in (("ios-simulator", "iOS", "iphonesimulator"), ("tvos-simulator", "tvOS", "appletvsimulator")):
            simulator = {"udid": "SIMULATOR-ID", "name": "Bench", "state": "Booted", "deviceTypeIdentifier": "com.apple.CoreSimulator.SimDeviceType.iPhone-18"}
            listing = json.dumps({"devices": {f"com.apple.CoreSimulator.SimRuntime.{family}-27-2": [simulator]}})
            recorded = RecordedCommands(tmp_path, {"HOME": "/Users/me"}, functools.partial(AppleBenchmarksTest.simulators, listing))
            launched: list[list[str]] = []
            recorded.context.process.stream = functools.partial(AppleBenchmarksTest.spawn, launched)
            result = Benchmarks(recorded.context).run("core", None, False, [], target, "Bench", [])

            assert result == {"suite": "core", "graphicsApis": [None], "results": [{"graphicsApi": None, "rows": [AppleBenchmarksTest.ROW]}], "target": target, "device": "Bench"}
            tree = tmp_path / "engine" / f"{target}-benchmarks-release"
            assert launched == [["xcrun", "simctl", "spawn", "SIMULATOR-ID", str(tree / "bin" / "haylen-core-benchmark")]]
            configured = next(command for command in recorded.commands if "-S" in command)
            assert {f"-DCMAKE_SYSTEM_NAME={family}", f"-DCMAKE_OSX_SYSROOT={sdk}", "-DCMAKE_BUILD_TYPE=Release", "-DHAYLEN_BUILD_BENCHMARKS=ON"} <= set(configured)

    def test_a_device_of_each_system_runs_the_test_app_whose_rows_come_back_from_its_caches(self, tmp_path: Path):
        for target, system, sdk in (("ios", "iOS", "iphoneos"), ("tvos", "tvOS", "appletvos")):
            tree = tmp_path / "engine" / f"{target}-benchmarks-release"
            recorded = RecordedCommands(tmp_path, {"HAYLEN_APPLE_TEAM": "TEAM123456"}, functools.partial(AppleBenchmarksTest.copy, tree / "gpu-test-output"))
            launched: list[list[str]] = []
            recorded.context.process.stream = functools.partial(AppleBenchmarksTest.launch, launched)
            result = Benchmarks(recorded.context).run("render3d", "metal", False, [], target, "Living room", [])

            assert result["results"] == [{"graphicsApi": "metal", "rows": [AppleBenchmarksTest.ROW]}]
            assert (result["target"], result["device"]) == (target, "Living room")
            launch = ["xcrun", "devicectl", "device", "process", "launch", "--console", "--terminate-existing", "--device", "Living room", AppleDeviceGpuTests.APP]
            assert launched == [[*launch, "--graphics-api", "metal"]]
            configured = next(command for command in recorded.commands if "-S" in command)
            assert {f"-DCMAKE_SYSTEM_NAME={system}", f"-DCMAKE_OSX_SYSROOT={sdk}", "-DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM=TEAM123456"} <= set(configured)
            device = [command[3:5] for command in recorded.commands if command[:3] == ["xcrun", "devicectl", "device"]]
            assert device == [["install", "app"], ["copy", "from"], ["uninstall", "app"]]
            assert str(tree / "bin" / "haylen-render3d-benchmark.app") in next(command for command in recorded.commands if "install" in command)
            assert "Library/Caches/gpu-test-output" in next(command for command in recorded.commands if "copy" in command)
