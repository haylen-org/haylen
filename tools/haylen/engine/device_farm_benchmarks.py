import json
import shlex
import time
import zipfile
from collections.abc import Sequence
from pathlib import Path

from haylen.cmake.engine_tree import EngineTree
from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_benchmarks import AndroidBenchmarks
from haylen.engine.android_gpu_tests import AndroidGpuTests
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.pipeline.device_farm_ui_tests import DeviceFarmUiTests
from haylen.toolchains.android_ndk import AndroidNdk


class DeviceFarmBenchmarks:
    """Runs a benchmark on the Android phones of AWS Device Farm that `--device-farm` names, in one run of a project that it creates for the run and deletes afterwards, as the UI tests of apps run there. The run uploads the test app, which carries the library of a benchmark that draws, a test package with the program of any other benchmark and the package of the Lua benchmark, and a test specification of the custom environment of Device Farm, whose commands run on the host of each phone: they start the benchmark once for each graphics API through adb, as `--target android` does, and keep its rows and its exit status in the folder of the files that Device Farm keeps of the job, which the run downloads and shows in one report for each phone. The AWS command line takes the credentials from the environment, so no key reaches a file or a command line."""

    ABI = "arm64-v8a"
    PACKAGE_TYPE = "APPIUM_PYTHON_TEST_PACKAGE"
    SPEC_TYPE = "APPIUM_PYTHON_TEST_SPEC"
    TEST_TYPE = "APPIUM_PYTHON"
    # The file of the files that Device Farm keeps of a job with what the commands of the specification wrote into `$DEVICEFARM_LOG_DIR`.
    KEPT = "customer-artifacts.zip"
    # The bound of the wait of the specification for the test app to quit, in seconds between two looks.
    WAIT_SECONDS = 5

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.farm = DeviceFarmUiTests(context)
        self.app = AndroidGpuTests(context)

    def run(self, target: str, suite: str, api: str | None, every_api: bool, names: Sequence[str]) -> dict[str, object]:
        if target != "android":
            raise UnsupportedTargetError('Device Farm runs the benchmarks on Android phones. Pick them with "--target android".')
        tree = EngineTree(self.context, f"android-benchmarks-{DeviceFarmBenchmarks.ABI}-release")
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, "-G", "Ninja", *AndroidNdk(self.app.sdk).cmake_options(DeviceFarmBenchmarks.ABI), *EngineTree.ONLY_BENCHMARKS))
        benchmark = BenchmarkRuns.target(suite)
        tree.build([benchmark], BenchmarkRuns.CONFIGURATION)
        apis = BenchmarkRuns.graphics_apis(tree, api, every_api)

        drawing = suite in BenchmarkRuns.DRAWING
        apk = self.app.package(tree.folder, DeviceFarmBenchmarks.ABI, f"lib{benchmark}.so" if drawing else None)
        folder = tree.folder / "device-farm"
        Folders.remove(folder)
        folder.mkdir(parents=True)
        package = self.test_package(folder, None if drawing else tree.folder / "bin" / benchmark, suite)
        specification = folder / "benchmark.yml"
        specification.write_text(DeviceFarmBenchmarks.specification(suite, benchmark, apis, drawing), encoding="utf-8")

        listed = self.farm.aws("list-devices", "--filters", json.dumps([{"attribute": "PLATFORM", "operator": "EQUALS", "values": ["ANDROID"]}]))
        devices = DeviceFarmUiTests.selection(listed["devices"], names)
        self.context.terminal.step("Creating a project of Device Farm for the run")
        project = self.farm.aws("create-project", "--name", f"haylen-benchmarks-{int(time.time())}")["project"]["arn"]
        output = folder / "jobs"
        try:
            app_upload = self.farm.upload(project, apk, "ANDROID_APP")
            package_upload = self.farm.upload(project, package, DeviceFarmBenchmarks.PACKAGE_TYPE)
            spec_upload = self.farm.upload(project, specification, DeviceFarmBenchmarks.SPEC_TYPE)
            selection = {"filters": [{"attribute": "ARN", "operator": "IN", "values": devices}], "maxDevices": len(devices)}
            self.context.terminal.step(f'Running the "{suite}" benchmark on {len(devices)} devices of Device Farm')
            scheduled = self.farm.aws(
                "schedule-run",
                "--project-arn",
                project,
                "--app-arn",
                app_upload,
                "--device-selection-configuration",
                json.dumps(selection),
                "--test",
                json.dumps({"type": DeviceFarmBenchmarks.TEST_TYPE, "testPackageArn": package_upload, "testSpecArn": spec_upload}),
                "--execution-configuration",
                json.dumps({"jobTimeoutMinutes": DeviceFarmUiTests.JOB_MINUTES}),
            )
            jobs = self.farm.follow(scheduled["run"]["arn"], len(devices), output)
        finally:
            self.farm.delete(project)
        return {"suite": suite, "target": target, "devices": [self.report(job["device"], output, suite, apis) for job in jobs], "output": str(output)}

    def report(self, device: str, output: Path, suite: str, apis: list[str | None]) -> dict[str, object]:
        """Shows the rows that the benchmark wrote on one phone for each graphics API, from the files that Device Farm kept of its job, and fails when a run on it failed or wrote no status."""
        folder = output / DeviceFarmUiTests.folder_name(device)
        kept = folder / DeviceFarmBenchmarks.KEPT
        if not kept.is_file():
            raise BuildError(f'Device Farm kept no files of the job of "{device}", so the benchmark did not run there. The files of the job are in `{Repository.shown(folder)}`.')
        with zipfile.ZipFile(kept) as archive:
            archive.extractall(folder / "kept")

        statuses: list[tuple[str | None, int, Path]] = []
        for api in apis:
            name = api or BenchmarkRuns.DEFAULT_API
            found = sorted((folder / "kept").rglob(f"{name}/{AndroidBenchmarks.STATUS}"))
            if not found:
                raise BuildError(f'The "{suite}" benchmark ended on "{device}" before it finished on "{name}". The files of the job are in `{Repository.shown(folder)}`.')
            code = int(found[0].read_text(encoding="utf-8").strip())
            if code not in (0, BenchmarkRuns.UNAVAILABLE):
                raise BuildError(f'The "{suite}" benchmark failed with exit code {code} on "{device}" on "{name}". The files of the job are in `{Repository.shown(folder)}`.')
            statuses.append((api, code, found[0].parent / BenchmarkResults.FILE))
        runs = BenchmarkRuns(self.context, suite, f'on "{device}" of Device Farm')
        return {"device": device, **runs.report(statuses)}

    def test_package(self, folder: Path, program: Path | None, suite: str) -> Path:
        """The test package of the run: the folder `tests` with the program of a benchmark that draws nothing and the package of the Lua benchmark, and the empty requirements and wheel folder that Device Farm asks of a package of Python, whose tests the specification never runs."""
        package = folder / "benchmark-package.zip"
        with zipfile.ZipFile(package, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("requirements.txt", "")
            archive.writestr("wheelhouse/", "")
            archive.writestr("tests/", "")
            if program is not None:
                info = zipfile.ZipInfo(f"tests/{program.name}")
                info.external_attr = 0o755 << 16
                archive.writestr(info, program.read_bytes())
            if suite == "lua":
                for path in sorted(BenchmarkRuns.LUA_PACKAGE.rglob("*")):
                    if path.is_file():
                        archive.write(path, f"tests/{BenchmarkRuns.LUA_PACKAGE.name}/{path.relative_to(BenchmarkRuns.LUA_PACKAGE).as_posix()}")
        return package

    @staticmethod
    def specification(suite: str, benchmark: str, apis: list[str | None], drawing: bool) -> str:
        """The test specification of the custom environment, whose commands run the benchmark once for each graphics API and keep its rows and exit status in a folder of the API inside `$DEVICEFARM_LOG_DIR`."""
        commands = []
        for api in apis:
            kept = f"$DEVICEFARM_LOG_DIR/{api or BenchmarkRuns.DEFAULT_API}"
            commands.append(f"mkdir -p {kept}")
            commands += DeviceFarmBenchmarks.app_commands(api, kept) if drawing else DeviceFarmBenchmarks.program_commands(suite, benchmark, api, kept)
        lines = ["version: 0.1", "phases:", "  test:", "    commands:", *(f"      - {json.dumps(command)}" for command in commands), "artifacts:", "  - $DEVICEFARM_LOG_DIR", ""]
        return "\n".join(lines)

    @staticmethod
    def app_commands(api: str | None, kept: str) -> list[str]:
        """Starts the test app with the arguments of the benchmark, waits until its process ends and copies the folder of its results out of its files."""
        adb = "adb -s $DEVICEFARM_DEVICE_UDID"
        app = AndroidGpuTests.APP
        arguments = AndroidGpuTests.string_array("arguments", BenchmarkRuns.arguments(api))
        return [
            f"{adb} shell am start -S -W -n {app}/android.app.NativeActivity {' '.join(arguments)}".strip(),
            f'while [ -n "$({adb} shell pidof {app})" ]; do sleep {DeviceFarmBenchmarks.WAIT_SECONDS}; done',
            f"{adb} exec-out run-as {app} tar -c -C files/gpu-test-output . | tar -x -C {kept} || true",
        ]

    @staticmethod
    def program_commands(suite: str, benchmark: str, api: str | None, kept: str) -> list[str]:
        """Pushes the program of the benchmark into its folder on the phone, runs it there and pulls its rows and its exit status back."""
        adb = "adb -s $DEVICEFARM_DEVICE_UDID"
        folder = AndroidBenchmarks.FOLDER
        package = [BenchmarkRuns.LUA_PACKAGE.name] if suite == "lua" else []
        arguments = " ".join(shlex.quote(argument) for argument in [*package, *BenchmarkRuns.arguments(api)])
        run = f"cd {folder} && TMPDIR={folder}/tmp {BenchmarkResults.VARIABLE}={folder}/{BenchmarkResults.FILE} ./{benchmark} {arguments}".strip()
        return [
            f'{adb} shell "rm -rf {folder} && mkdir -p {folder}/tmp"',
            f"{adb} push $DEVICEFARM_TEST_PACKAGE_PATH/tests/. {folder}/",
            f"{adb} shell {shlex.quote(run + f'; echo $? > {folder}/{AndroidBenchmarks.STATUS}')}",
            f"{adb} pull {folder}/{AndroidBenchmarks.STATUS} {kept}/",
            f"{adb} pull {folder}/{BenchmarkResults.FILE} {kept}/ || true",
            f'{adb} shell "rm -rf {folder}"',
        ]
