import json
import re
import shlex
import shutil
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
from haylen.engine.apple_device_benchmarks import AppleDeviceBenchmarks
from haylen.engine.apple_device_gpu_tests import AppleDeviceGpuTests
from haylen.engine.benchmark_results import BenchmarkResults
from haylen.engine.benchmark_runs import BenchmarkRuns
from haylen.pipeline.apple_ui_runner import AppleUiRunner
from haylen.pipeline.device_farm_ui_tests import DeviceFarmUiTests
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.xcode_provisioning import XcodeProvisioning


class DeviceFarmBenchmarks:
    """Runs a benchmark on the Android phones or the iPhones and iPads of AWS Device Farm that `--device-farm` names, in one run of a project that it creates for the run and deletes afterwards, as the UI tests of apps run there. The AWS command line takes the credentials from the environment, so no key reaches a file or a command line.

    On Android the run uploads the test app, which carries the library of a benchmark that draws, a test package with the program of any other benchmark and the package of the Lua benchmark, and a test specification of the custom environment of Device Farm, whose commands run on the host of each phone: they start the benchmark once for each graphics API through adb, as `--target android` does, and keep its rows and its exit status in the folder of the files that Device Farm keeps of the job. On iOS, whose hosts start apps only through XCTest, the run uploads the test app of the benchmark and the XCUITest runner of the UI tests of apps with the test of `engine/bench/support/apple/BenchmarkTests.swift`, which launches the app for each graphics API, reads the exit status and the rows that the app shows and prints them into the log of the test. The run downloads the files of every job and shows the rows of each device in one report."""

    ABI = "arm64-v8a"
    ANDROID_TYPES = ("ANDROID_APP", "APPIUM_PYTHON_TEST_PACKAGE", "APPIUM_PYTHON")
    SPEC_TYPE = "APPIUM_PYTHON_TEST_SPEC"
    # The file of the files that Device Farm keeps of an Android job with what the commands of the specification wrote into `$DEVICEFARM_LOG_DIR`.
    KEPT = "customer-artifacts.zip"
    # The bound of the wait of the specification for the test app to quit, in seconds between two looks.
    WAIT_SECONDS = 5
    IOS_TEST = Repository.ENGINE / "bench" / "support" / "apple" / "BenchmarkTests.swift"
    # The file of the runs that the iOS test reads from its bundle, and the lines that it prints into the log of the test.
    IOS_RUNS = "benchmark-runs.json"
    IOS_LINE = re.compile(r"haylen-benchmark-(?P<kind>status|row) (?P<index>\d+) (?P<value>.*)$")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.farm = DeviceFarmUiTests(context)

    def run(self, target: str, suite: str, api: str | None, every_api: bool, options: Sequence[str], names: Sequence[str]) -> dict[str, object]:
        if target == "android":
            folder, apis, uploads, kinds = self.prepare_android(suite, api, every_api, options)
        elif target == "ios":
            folder, apis, uploads, kinds = self.prepare_ios(suite, api, every_api, options)
        else:
            raise UnsupportedTargetError('Device Farm runs the benchmarks on Android phones and on iPhones and iPads. Pick them with "--target android" or "--target ios".')

        listed = self.farm.aws("list-devices", "--filters", json.dumps([{"attribute": "PLATFORM", "operator": "EQUALS", "values": [DeviceFarmUiTests.PLATFORMS[target]]}]))
        devices = DeviceFarmUiTests.selection(listed["devices"], names)
        self.context.terminal.step("Creating a project of Device Farm for the run")
        project = self.farm.aws("create-project", "--name", f"haylen-benchmarks-{int(time.time())}")["project"]["arn"]
        output = folder / "jobs"
        try:
            arns = {kind: self.farm.upload(project, path, kind) for kind, path in uploads.items()}
            app_type, package_type, spec_type, test_type = kinds
            schedule = {"type": test_type, "testPackageArn": arns[package_type], **({"testSpecArn": arns[spec_type]} if spec_type else {})}
            selection = {"filters": [{"attribute": "ARN", "operator": "IN", "values": devices}], "maxDevices": len(devices)}
            self.context.terminal.step(f'Running the "{suite}" benchmark on {len(devices)} devices of Device Farm')
            scheduled = self.farm.aws(
                "schedule-run",
                "--project-arn",
                project,
                "--app-arn",
                arns[app_type],
                "--device-selection-configuration",
                json.dumps(selection),
                "--test",
                json.dumps(schedule),
                "--execution-configuration",
                json.dumps({"jobTimeoutMinutes": DeviceFarmUiTests.JOB_MINUTES}),
            )
            jobs = self.farm.follow(scheduled["run"]["arn"], len(devices), output)
            self.download_tests(scheduled["run"]["arn"], output)
        finally:
            self.farm.delete(project)

        reports = []
        for job in jobs:
            statuses = self.android_statuses if target == "android" else self.ios_statuses
            reports.append(self.report(job["device"], output, suite, statuses(job["device"], output / DeviceFarmUiTests.folder_name(job["device"]), apis)))
        return {"suite": suite, "target": target, "devices": reports, "output": str(output)}

    def prepare_android(self, suite: str, api: str | None, every_api: bool, options: Sequence[str]) -> tuple[Path, list[str | None], dict[str, Path], tuple[str, str, str, str]]:
        """Builds the benchmark for the ABI of the phones of Device Farm and writes the test app, the test package and the test specification of the run."""
        app = AndroidGpuTests(self.context)
        tree = EngineTree(self.context, f"android-benchmarks-{DeviceFarmBenchmarks.ABI}-release")
        tree.ensure(tree.command(BenchmarkRuns.CONFIGURATION, "-G", "Ninja", *AndroidNdk(app.sdk).cmake_options(DeviceFarmBenchmarks.ABI), *EngineTree.ONLY_BENCHMARKS))
        benchmark = BenchmarkRuns.target(suite)
        tree.build([benchmark], BenchmarkRuns.CONFIGURATION)
        apis = BenchmarkRuns.graphics_apis(tree, api, every_api)

        drawing = suite in BenchmarkRuns.DRAWING
        apk = app.package(tree.folder, DeviceFarmBenchmarks.ABI, f"lib{benchmark}.so" if drawing else None)
        folder = DeviceFarmBenchmarks.folder(tree)
        package = self.test_package(folder, None if drawing else tree.folder / "bin" / benchmark, suite)
        specification = folder / "benchmark.yml"
        specification.write_text(DeviceFarmBenchmarks.specification(suite, benchmark, apis, options, drawing), encoding="utf-8")
        app_type, package_type, test_type = DeviceFarmBenchmarks.ANDROID_TYPES
        uploads = {app_type: apk, package_type: package, DeviceFarmBenchmarks.SPEC_TYPE: specification}
        return folder, apis, uploads, (app_type, package_type, DeviceFarmBenchmarks.SPEC_TYPE, test_type)

    def prepare_ios(self, suite: str, api: str | None, every_api: bool, options: Sequence[str]) -> tuple[Path, list[str | None], dict[str, Path], tuple[str, str, str, str]]:
        """Builds the test app of the benchmark and the runner of its test for any iOS device and packs both into IPA files."""
        tree, program, apis = AppleDeviceBenchmarks(self.context).build("ios", suite, api, every_api)
        folder = DeviceFarmBenchmarks.folder(tree)
        runner = folder / "runner"
        tests = runner / "tests"
        tests.mkdir(parents=True)
        shutil.copyfile(DeviceFarmBenchmarks.IOS_TEST, tests / DeviceFarmBenchmarks.IOS_TEST.name)
        runs = {"results": BenchmarkResults.FILE, "runs": [BenchmarkRuns.device_arguments(suite, api, options) for api in apis]}
        (tests / DeviceFarmBenchmarks.IOS_RUNS).write_text(json.dumps(runs), encoding="utf-8")

        self.context.terminal.step(f"Generating the UI test runner in `{Repository.shown(runner)}`")
        AppleUiRunner.generate(self.context, runner, AppleUiRunner.environment(self.context.environment, tests, runner, AppleDeviceGpuTests.APP, ""))
        built = AppleUiRunner.build_for_any_device(self.context, runner, AppleDeviceGpuTests(self.context).team(), XcodeProvisioning(self.context))
        packages = AppleUiRunner.packages(runner)
        app = AppleUiRunner.package(AppleDeviceBenchmarks.app(tree, program), packages / "app.ipa")
        package = AppleUiRunner.package(built, packages / "runner.ipa")
        app_type, package_type, test_type = DeviceFarmUiTests.TYPES["ios"]
        return folder, apis, {app_type: app, package_type: package}, (app_type, package_type, "", test_type)

    @staticmethod
    def folder(tree: EngineTree) -> Path:
        """The empty folder of the files of a run of the tree on Device Farm."""
        folder = tree.folder / "device-farm"
        Folders.remove(folder)
        folder.mkdir(parents=True)
        return folder

    def download_tests(self, run: str, output: Path) -> None:
        """Copies the files that Device Farm keeps of every test of every job, such as the log of the test, into the folder of the device of the job."""
        for job in self.farm.aws("list-jobs", "--arn", run)["jobs"]:
            folder = output / DeviceFarmUiTests.folder_name(job["device"]["name"]) / "tests"
            for suite in self.farm.aws("list-suites", "--arn", job["arn"])["suites"]:
                for test in self.farm.aws("list-tests", "--arn", suite["arn"])["tests"]:
                    self.farm.download(test["arn"], folder / DeviceFarmUiTests.folder_name(test["name"]))

    def report(self, device: str, output: Path, suite: str, statuses: list[tuple[str | None, int, Path]]) -> dict[str, object]:
        """Shows the rows that the benchmark wrote on one device for each graphics API, and fails on a run that failed there."""
        folder = output / DeviceFarmUiTests.folder_name(device)
        for api, code, _ in statuses:
            if code not in (0, BenchmarkRuns.UNAVAILABLE):
                raise BuildError(
                    f'The "{suite}" benchmark failed with exit code {code} on "{device}" on "{api or BenchmarkRuns.DEFAULT_API}". The files of the job are in `{Repository.shown(folder)}`.'
                )
        runs = BenchmarkRuns(self.context, suite, f'on "{device}" of Device Farm')
        return {"device": device, **runs.report(statuses)}

    @staticmethod
    def android_statuses(device: str, folder: Path, apis: list[str | None]) -> list[tuple[str | None, int, Path]]:
        """The exit status and the file of the rows of each graphics API, which the commands of the specification kept with the files of the job of a phone."""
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
                raise BuildError(f'The benchmark ended on "{device}" before it finished on "{name}". The files of the job are in `{Repository.shown(folder)}`.')
            statuses.append((api, int(found[0].read_text(encoding="utf-8").strip()), found[0].parent / BenchmarkResults.FILE))
        return statuses

    @staticmethod
    def ios_statuses(device: str, folder: Path, apis: list[str | None]) -> list[tuple[str | None, int, Path]]:
        """The exit status and the file of the rows of each graphics API, from the lines that the test printed into its log, which go into a file of rows for each API."""
        codes: dict[int, int] = {}
        rows: dict[int, list[str]] = {}
        for path in sorted(folder.rglob("*")):
            if not path.is_file() or path.suffix in (".zip", ".mp4", ".png"):
                continue
            for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
                match = DeviceFarmBenchmarks.IOS_LINE.search(line)
                if match is None:
                    continue
                index = int(match["index"])
                if match["kind"] == "status":
                    codes[index] = int(match["value"].strip())
                else:
                    rows.setdefault(index, []).append(match["value"].strip())

        statuses: list[tuple[str | None, int, Path]] = []
        for index, api in enumerate(apis):
            name = api or BenchmarkRuns.DEFAULT_API
            if index not in codes:
                raise BuildError(f'The benchmark ended on "{device}" before it finished on "{name}". The files of the job are in `{Repository.shown(folder)}`.')
            results = folder / f"{name}.jsonl"
            results.write_text("".join(f"{row}\n" for row in rows.get(index, [])), encoding="utf-8")
            statuses.append((api, codes[index], results))
        return statuses

    def test_package(self, folder: Path, program: Path | None, suite: str) -> Path:
        """The test package of an Android run: the folder `tests` with the program of a benchmark that draws nothing and the package of the Lua benchmark, and the empty requirements and wheel folder that Device Farm asks of a package of Python, whose tests the specification never runs."""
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
    def specification(suite: str, benchmark: str, apis: list[str | None], options: Sequence[str], drawing: bool) -> str:
        """The test specification of the custom environment of Android, whose commands run the benchmark once for each graphics API and keep its rows and exit status in a folder of the API inside `$DEVICEFARM_LOG_DIR`."""
        commands = []
        for api in apis:
            kept = f"$DEVICEFARM_LOG_DIR/{api or BenchmarkRuns.DEFAULT_API}"
            commands.append(f"mkdir -p {kept}")
            commands += DeviceFarmBenchmarks.app_commands(api, options, kept) if drawing else DeviceFarmBenchmarks.program_commands(suite, benchmark, api, options, kept)
        lines = ["version: 0.1", "phases:", "  test:", "    commands:", *(f"      - {json.dumps(command)}" for command in commands), "artifacts:", "  - $DEVICEFARM_LOG_DIR", ""]
        return "\n".join(lines)

    @staticmethod
    def app_commands(api: str | None, options: Sequence[str], kept: str) -> list[str]:
        """Starts the test app with the arguments of the benchmark, waits until its process ends and copies the folder of its results out of its files."""
        adb = "adb -s $DEVICEFARM_DEVICE_UDID"
        app = AndroidGpuTests.APP
        arguments = AndroidGpuTests.string_array("arguments", BenchmarkRuns.arguments(api, options))
        start = " ".join(["am", "start", "-S", "-W", "-n", f"{app}/android.app.NativeActivity", *arguments])
        return [
            f"{adb} shell {shlex.quote(start)}",
            f'while [ -n "$({adb} shell pidof {app})" ]; do sleep {DeviceFarmBenchmarks.WAIT_SECONDS}; done',
            f"{adb} exec-out run-as {app} tar -c -C files/gpu-test-output . | tar -x -C {kept} || true",
        ]

    @staticmethod
    def program_commands(suite: str, benchmark: str, api: str | None, options: Sequence[str], kept: str) -> list[str]:
        """Pushes the program of the benchmark into its folder on the phone, runs it there and pulls its rows and its exit status back."""
        adb = "adb -s $DEVICEFARM_DEVICE_UDID"
        folder = AndroidBenchmarks.FOLDER
        arguments = " ".join(shlex.quote(argument) for argument in BenchmarkRuns.device_arguments(suite, api, options))
        run = f"cd {folder} && chmod 755 ./{benchmark} && TMPDIR={folder}/tmp {BenchmarkResults.VARIABLE}={folder}/{BenchmarkResults.FILE} ./{benchmark} {arguments}".strip()
        return [
            f'{adb} shell "rm -rf {folder} && mkdir -p {folder}/tmp"',
            f"{adb} push $DEVICEFARM_TEST_PACKAGE_PATH/tests/. {folder}/",
            f"{adb} shell {shlex.quote(run + f'; echo $? > {folder}/{AndroidBenchmarks.STATUS}')}",
            f"{adb} pull {folder}/{AndroidBenchmarks.STATUS} {kept}/",
            f"{adb} pull {folder}/{BenchmarkResults.FILE} {kept}/ || true",
            f'{adb} shell "rm -rf {folder}"',
        ]
