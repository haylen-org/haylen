import functools
import shutil
from collections.abc import Sequence
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.engine.apple_device_gpu_tests import AppleDeviceGpuTests
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.toolchains.apple_devices import AppleDevices
from haylen.toolchains.apple_sdk import AppleSdk
from haylen.toolchains.xcode_provisioning import XcodeProvisioning


class AppleDeviceBenchmarks:
    """Builds a benchmark of an iOS or tvOS device in Release as the test app of the GPU tests, which Xcode signs for the development team that `HAYLEN_APPLE_TEAM` names, since a device starts no plain executable. The run installs the app and launches it once for each graphics API with devicectl, which hands over the exit status of the benchmark, copies back the rows that the app writes into the caches of its container, the one folder that tvOS lets an app write, and uninstalls the app. The app of the Lua benchmark carries its package in its resources, where the app runs the benchmark, so the run names the package by its folder alone."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, target: str, suite: str, api: str | None, every_api: bool, options: Sequence[str], device: str | None) -> dict[str, object]:
        if not device:
            raise UnsupportedTargetError(f'Name the device with "--device". {UnsupportedTargetError.DEVICES_HINT}')
        tree, program, apis = self.build(target, suite, api, every_api)

        devices = AppleDevices(self.context)
        self.context.terminal.step(f'Installing the test app with the "{suite}" benchmark on "{device}"')
        self.context.process.run(["xcrun", "devicectl", "device", "install", "app", "--device", device, AppleDeviceBenchmarks.app(tree, program)])
        try:
            runs = BenchmarkRuns(self.context, suite, f'on "{device}"')
            result = runs.run(apis, tree.folder / "benchmark-results", functools.partial(self.launch, device, tree.folder / "gpu-test-output", suite, options))
        finally:
            devices.uninstall(device, AppleDeviceGpuTests.APP)
        return {**result, "target": target, "device": device}

    def build(self, target: str, suite: str, api: str | None, every_api: bool) -> tuple[EngineTree, str, list[str | None]]:
        """Builds the test app of the benchmark for any device of the target and returns its tree, its program and the graphics APIs it runs on."""
        if Host.system() != "macos":
            raise UnsupportedTargetError(f'The benchmarks of "{target}" build only on macOS, and this machine runs "{Host.system()}".')
        tests = AppleDeviceGpuTests(self.context)
        tree = EngineTree(self.context, f"{target}-benchmarks-release")
        options = AppleSdk.cmake_options(AppleDeviceGpuTests.SLICES[target], "arm64")
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, "-G", "Xcode", *options, f"-DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM={tests.team()}", *EngineTree.ONLY_BENCHMARKS))
        program = BenchmarkRuns.target(suite)
        tree.build([program], BenchmarkRuns.CONFIGURATION, *XcodeProvisioning(self.context).options(tests.team()))
        return tree, program, BenchmarkRuns.graphics_apis(tree, api, every_api)

    @staticmethod
    def app(tree: EngineTree, program: str) -> Path:
        return tree.folder / "bin" / f"{program}.app"

    def launch(self, device: str, output: Path, suite: str, options: Sequence[str], api: str | None, results: Path) -> int:
        """Launches the app with the arguments of the benchmark, waits for it to quit and copies its rows back, and returns its exit status."""
        Folders.remove(output)
        launch = ["xcrun", "devicectl", "device", "process", "launch", "--console", "--terminate-existing", "--device", device]
        command = [*launch, AppleDeviceGpuTests.APP, *BenchmarkRuns.device_arguments(suite, api, options)]
        code = self.context.process.stream(command, seconds=BenchmarkRuns.RUN_SECONDS)
        AppleDevices(self.context).copy_from_app(device, AppleDeviceGpuTests.APP, AppleDeviceGpuTests.DEVICE_OUTPUT, output)
        rows = output / BenchmarkResults.FILE
        if rows.is_file():
            shutil.copyfile(rows, results)
        return code
