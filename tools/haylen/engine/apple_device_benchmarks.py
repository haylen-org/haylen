import functools
import shutil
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


class AppleDeviceBenchmarks:
    """Builds a benchmark of an iOS device in Release as the test app of the GPU tests, which Xcode signs for the development team that `HAYLEN_APPLE_TEAM` names, since a device starts no plain executable. The run installs the app and launches it once for each graphics API with devicectl, which hands over the exit status of the benchmark, copies back the rows that the app writes into the caches of its container and uninstalls the app. The Lua benchmark reads its package from a folder of this machine, which an app on a device cannot reach, so it runs on the simulator and on Android alone."""

    def __init__(self, context: ToolingContext) -> None:
        self.context = context

    def run(self, suite: str, api: str | None, every_api: bool, device: str | None) -> dict[str, object]:
        if Host.system() != "macos":
            raise UnsupportedTargetError(f'The benchmarks of "ios" build only on macOS, and this machine runs "{Host.system()}".')
        if not device:
            raise UnsupportedTargetError(f'Name the device with "--device". {UnsupportedTargetError.DEVICES_HINT}')
        if suite == "lua":
            raise UnsupportedTargetError(
                'The Lua benchmark reads its package from a folder of this machine, which an app on an iOS device cannot reach. Run it with "--target ios-simulator" or "--target android".'
            )
        tests = AppleDeviceGpuTests(self.context)
        tree = EngineTree(self.context, "ios-benchmarks-release")
        options = AppleSdk.cmake_options(AppleDeviceGpuTests.SLICES["ios"], "arm64")
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, "-G", "Xcode", *options, f"-DCMAKE_XCODE_ATTRIBUTE_DEVELOPMENT_TEAM={tests.team()}", *EngineTree.ONLY_BENCHMARKS))
        target = BenchmarkRuns.target(suite)
        tree.build([target], BenchmarkRuns.CONFIGURATION, "-allowProvisioningUpdates")
        apis = BenchmarkRuns.graphics_apis(tree, api, every_api)

        devices = AppleDevices(self.context)
        self.context.terminal.step(f'Installing the test app with the "{suite}" benchmark on "{device}"')
        self.context.process.run(["xcrun", "devicectl", "device", "install", "app", "--device", device, tree.folder / "bin" / f"{target}.app"])
        try:
            runs = BenchmarkRuns(self.context, suite, f'on "{device}"')
            result = runs.run(apis, tree.folder / "benchmark-results", functools.partial(self.launch, device, tree.folder / "gpu-test-output"))
        finally:
            devices.uninstall(device, AppleDeviceGpuTests.APP)
        return {**result, "target": "ios", "device": device}

    def launch(self, device: str, output: Path, api: str | None, results: Path) -> int:
        """Launches the app with the arguments of the benchmark, waits for it to quit and copies its rows back, and returns its exit status."""
        Folders.remove(output)
        command = ["xcrun", "devicectl", "device", "process", "launch", "--console", "--terminate-existing", "--device", device, AppleDeviceGpuTests.APP, *BenchmarkRuns.arguments(api)]
        code = self.context.process.stream(command, seconds=BenchmarkRuns.RUN_SECONDS)
        AppleDevices(self.context).copy_from_app(device, AppleDeviceGpuTests.APP, AppleDeviceGpuTests.DEVICE_OUTPUT, output)
        rows = output / BenchmarkResults.FILE
        if rows.is_file():
            shutil.copyfile(rows, results)
        return code
