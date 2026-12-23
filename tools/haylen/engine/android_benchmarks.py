import functools
import shlex
import shutil
from collections.abc import Sequence
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_gpu_tests import AndroidGpuTests
from haylen.engine.android_test_device import AndroidTestDevice
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.toolchains.android_ndk import AndroidNdk


class AndroidBenchmarks:
    """Builds a benchmark for the ABI of an Android device in Release and runs it there, on the device that `--device` names, the only one connected or an emulator that it starts. A benchmark that draws runs in the test app of the GPU tests, whose APK carries its library in place of the library of the tests, since a program that adb starts reaches the Vulkan driver of some devices only from an app, and the app writes the rows and the exit status of the benchmark into its files, which the run copies back. Every other benchmark runs as a program that adb pushes into a folder of its own on the device and starts there, with the package of the Lua benchmark next to it, and the run pulls the rows back and removes the folder."""

    FOLDER = "/data/local/tmp/haylen-benchmarks"
    # The name of the file of the exit status of a benchmark in the test app, `BenchmarkShell::kStatus`.
    STATUS = "benchmark-status"
    # The bound of each command that pushes or pulls files.
    COPY_SECONDS = 300

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.app = AndroidGpuTests(context)

    def run(self, suite: str, api: str | None, every_api: bool, options: Sequence[str], requested: str | None) -> dict[str, object]:
        device = AndroidTestDevice(self.context, self.app.sdk, requested)
        abi = device.abi()
        tree = EngineTree(self.context, f"android-benchmarks-{abi}-release")
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, "-G", "Ninja", *AndroidNdk(self.app.sdk).cmake_options(abi), *EngineTree.ONLY_BENCHMARKS))
        target = BenchmarkRuns.target(suite)
        tree.build([target], BenchmarkRuns.CONFIGURATION)
        apis = BenchmarkRuns.graphics_apis(tree, api, every_api)

        with device as serial:
            runs = BenchmarkRuns(self.context, suite, f'on "{serial}"')
            if suite not in BenchmarkRuns.DRAWING:
                result = runs.run(apis, tree.folder / "benchmark-results", functools.partial(self.run_program, serial, tree.folder / "bin" / target, suite, options))
                return {**result, "target": "android", "device": serial, "abi": abi}

            apk = self.app.package(tree.folder, abi, f"lib{target}.so")
            self.context.terminal.step(f'Installing the test app with the "{suite}" benchmark on "{serial}"')
            self.app.bridge.install_test_app(serial, AndroidGpuTests.APP, apk)
            try:
                result = runs.run(apis, tree.folder / "benchmark-results", functools.partial(self.run_app, serial, tree.folder / "gpu-test-output", options))
            finally:
                self.app.bridge.uninstall(serial, AndroidGpuTests.APP)
        return {**result, "target": "android", "device": serial, "abi": abi}

    def run_app(self, serial: str, output: Path, options: Sequence[str], api: str | None, results: Path) -> int:
        """Runs the benchmark in the test app and returns the exit status that it wrote into the files of the app, which it copies back with its rows."""
        Folders.remove(output)
        bridge = self.app.bridge
        try:
            self.context.process.run(bridge.command(serial, "logcat", "-b", "crash", "-c"))
            self.context.process.run(self.app.launch_command(serial, None, {}, BenchmarkRuns.arguments(api, options)))
            self.app.follow(serial)
            self.app.print_crash(serial)
        finally:
            self.app.copy_results(serial, output)

        status = output / AndroidBenchmarks.STATUS
        if not status.is_file():
            raise BuildError(f'The benchmark ended on "{serial}" before it finished, so it crashed or the system stopped it. Its output above and the crash log of the device tell why.')
        rows = output / BenchmarkResults.FILE
        if rows.is_file():
            shutil.copyfile(rows, results)
        return int(status.read_text(encoding="utf-8").strip())

    def run_program(self, serial: str, executable: Path, suite: str, options: Sequence[str], api: str | None, results: Path) -> int:
        """Pushes the program of the benchmark into its folder on the device, runs it there with that folder as its temporary folder and pulls its rows back, and returns its exit status, which adb hands over."""
        bridge = self.app.bridge
        folder = AndroidBenchmarks.FOLDER
        self.context.process.run(bridge.command(serial, "shell", f"rm -rf {folder} && mkdir -p {folder}/tmp"))
        try:
            self.context.process.run(bridge.command(serial, "push", executable, f"{folder}/{executable.name}"), seconds=AndroidBenchmarks.COPY_SECONDS)
            package = []
            if suite == "lua":
                self.context.process.run(bridge.command(serial, "push", BenchmarkRuns.LUA_PACKAGE, f"{folder}/{BenchmarkRuns.LUA_PACKAGE.name}"), seconds=AndroidBenchmarks.COPY_SECONDS)
                package = [BenchmarkRuns.LUA_PACKAGE.name]
            arguments = shlex.join([*package, *BenchmarkRuns.arguments(api, options)])
            script = f"cd {folder} && TMPDIR={folder}/tmp {BenchmarkResults.VARIABLE}={folder}/{BenchmarkResults.FILE} ./{executable.name} {arguments}"
            code = self.context.process.stream(bridge.command(serial, "shell", script.strip()), seconds=BenchmarkRuns.RUN_SECONDS)
            # A program that stopped before its first row leaves no file to pull.
            self.context.process.attempt(bridge.command(serial, "pull", f"{folder}/{BenchmarkResults.FILE}", results), seconds=AndroidBenchmarks.COPY_SECONDS)
        finally:
            self.context.process.run(bridge.command(serial, "shell", f"rm -rf {folder}"))
        return code
