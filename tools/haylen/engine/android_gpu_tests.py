import io
import shlex
import shutil
import tarfile
import threading
import zipfile
from collections.abc import Mapping, Sequence
from pathlib import Path
from typing import TextIO

from haylen.cmake.engine_tree import EngineTree
from haylen.core.child import Child
from haylen.core.errors.build_error import BuildError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_test_device import AndroidTestDevice
from haylen.engine.desktop_gpu_tests import DesktopGpuTests
from haylen.engine.gpu_test_results import GpuTestResults
from haylen.engine.skipped_tests import SkippedTests
from haylen.engine.suite_shard import SuiteShard
from haylen.toolchains.android_debug_bridge import AndroidDebugBridge
from haylen.toolchains.android_ndk import AndroidNdk
from haylen.toolchains.android_sdk import AndroidSdk
from haylen.toolchains.java import Java


class AndroidGpuTests:
    """Builds the GPU tests for the ABI of an Android device as the library of a NativeActivity, since a program that adb starts reaches the Vulkan driver of some devices only from an app. An APK carries the library with the reference images as assets, runs the tests once it starts, writes their output to the log and their results into its files, and quits with their status. The run installs it, prints what the tests print, copies their results and the images of the scenes that differ into the tree and uninstalls it. The machine that builds the APK and those that run its shards may be others."""

    APP = "com.haylen.app.gputests"
    LOG_TAG = "haylen-gpu-tests"
    # The tag that the engine logs under, `core::Log::kPlatformName`, whose workarounds and warnings the run shows next to what the tests print.
    ENGINE_LOG_TAG = "haylen"
    MANIFEST = Repository.ENGINE / "tests" / "gpu" / "android" / "AndroidManifest.xml"
    REFERENCES = Repository.ENGINE / "tests" / "data" / "gpu"
    LIBRARY = "libhaylen-gpu-tests.so"
    APK = "haylen-gpu-tests.apk"
    # The key only signs the test app of a build tree, so its password keeps nothing secret.
    KEY_PASSWORD = "haylen-gpu-tests"
    KEY_SIZE = 2048
    KEY_DAYS = 10000
    LOG_BEGINNING = "--------- beginning of"
    # What GoogleTest prints before the name of a test that it starts.
    STARTED = "[ RUN      ]"
    # The bound of a run of the tests on a device, which ends far sooner, and of the end of the stream of its log.
    RUN_SECONDS = 3600
    STOP_SECONDS = 10
    # The bound of each command that copies the results from the device.
    COPY_SECONDS = 300

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.sdk = AndroidSdk(context.environment)
        self.bridge = AndroidDebugBridge(context, self.sdk)

    def configure_command(self, tree: EngineTree, abi: str, configuration: str) -> list[object]:
        """The configure command of the tree of an ABI, which builds the library of the test app alone."""
        return tree.command(configuration, "-G", "Ninja", *AndroidNdk(self.sdk).cmake_options(abi), *EngineTree.ONLY_TESTS)

    def tree(self, configuration: str, abi: str) -> EngineTree:
        return EngineTree(self.context, f"android-gpu-tests-{abi}-{configuration.lower()}")

    def build(self, configuration: str, requested: str | None, targets: Sequence[str] = ()) -> EngineTree:
        """Builds the APK of the test app for the ABI of the device that the tests will run on, without starting an emulator, or only the CMake targets that are named, such as the shader packages, without the APK."""
        abi = AndroidTestDevice(self.context, self.sdk, requested).abi()
        tree = self.tree(configuration, abi)
        tree.ensure(self.configure_command(tree, abi, configuration))
        tree.build(targets or [DesktopGpuTests.TARGET], configuration)
        if not targets:
            self.package(tree.folder, abi)
        return tree

    def run(self, configuration: str, api: str | None, requested: str | None, shard: SuiteShard | None = None) -> dict[str, object]:
        self.build(configuration, requested)
        return self.run_built(configuration, api, requested, shard)

    def run_built(self, configuration: str, api: str | None, requested: str | None, shard: SuiteShard | None = None) -> dict[str, object]:
        """Runs the test app whose APK a build left in the tree, or that another machine built and handed over."""
        device = AndroidTestDevice(self.context, self.sdk, requested)
        abi = device.abi()
        tree = self.tree(configuration, abi)
        apk = tree.folder / "apk" / AndroidGpuTests.APK
        if not apk.is_file():
            raise BuildError(
                f'The GPU tests of Android are not at `{Repository.shown(apk)}`. Build them with "haylen engine test --gpu --target android --build-only", or take that file from the machine that built them.'
            )
        environment = {**self.context.environment, **(shard.google_test_variables() if shard else {})}

        output = tree.folder / "gpu-test-output"
        Folders.remove(output)
        with device as serial:
            self.context.terminal.step(f'Installing the GPU test app on "{serial}"')
            self.bridge.install_test_app(serial, AndroidGpuTests.APP, apk)
            self.print_renderer(serial)
            try:
                tests = f'the shard "{shard.describe()}" of the GPU tests of Android' if shard else "the GPU tests of Android"
                where = f'on "{api}" on "{serial}"' if api else f'on every device of the build on "{serial}"'
                self.context.terminal.step(f"Running {tests} {where}")
                self.context.process.run(self.bridge.command(serial, "logcat", "-b", "crash", "-c"))
                self.context.process.run(self.launch_command(serial, api, environment))
                self.follow(serial)
                self.print_crash(serial)
            finally:
                self.copy_results(serial, output)
                self.context.process.run(self.bridge.command(serial, "uninstall", AndroidGpuTests.APP))

        problem = GpuTestResults.problem(output / SkippedTests.RESULTS)
        skipped = SkippedTests.read(output)
        skipped.show(self.context.terminal)
        GpuTestResults.show_images(output, self.context.terminal)
        if problem:
            raise BuildError(problem)
        self.context.terminal.success("The GPU tests of Android passed.")
        return {"tree": str(tree.folder), "abi": abi, "graphicsApi": api, "shard": shard.describe() if shard else None, "output": str(output), "skipped": skipped.describe()}

    def package(self, folder: Path, abi: str, library: str | None = LIBRARY) -> Path:
        """Packages the library of the program of the test app, the GPU tests or a benchmark that draws, without its debug information, which the build strips, the reference images and the shader packages of 3D of the tree into the APK of the test app, aligned and signed with a key that the tree keeps. The manifest names the library of the GPU tests, so the library of another program goes into the APK under that name, and an APK without a library, which installs and never starts, stands for the app of a run that only pushes programs, as Device Farm asks for one."""
        apk = folder / "apk"
        assets = apk / "assets"
        Folders.remove(assets)
        shutil.copytree(AndroidGpuTests.REFERENCES, assets / "gpu")
        shutil.copytree(folder / "share" / "haylen" / "shaders" / "haylen-shaders", assets / "shaders" / "haylen-shaders")
        jar, level = self.sdk.platform_jar()
        unsigned = apk / "unsigned.apk"
        link = [self.sdk.build_tool("aapt2"), "link", "--manifest", AndroidGpuTests.MANIFEST, "-I", jar, "--min-sdk-version", str(AndroidNdk.MINIMUM_API), "--target-sdk-version", str(level)]
        self.context.process.run([*link, "-A", assets, "-o", unsigned])
        if library:
            with zipfile.ZipFile(unsigned, "a", compression=zipfile.ZIP_DEFLATED) as archive:
                archive.write(folder / "bin" / "stripped" / library, f"lib/{abi}/{AndroidGpuTests.LIBRARY}")
        aligned = apk / "aligned.apk"
        self.context.process.run([self.sdk.build_tool("zipalign"), "-f", "-p", "4", unsigned, aligned])

        # The password reaches the tools through the environment, as for the keys of apps.
        key = apk / "debug.jks"
        environment = {**self.context.environment, "HAYLEN_KEY_PASSWORD": AndroidGpuTests.KEY_PASSWORD}
        if not key.is_file():
            keytool = Java(self.context.environment).tool("keytool")
            generate = [keytool, "-genkeypair", "-keystore", key, "-storetype", "PKCS12", "-alias", "haylen-gpu-tests", "-keyalg", "RSA"]
            self.context.process.run(
                [*generate, "-keysize", str(AndroidGpuTests.KEY_SIZE), "-validity", str(AndroidGpuTests.KEY_DAYS), "-dname", "CN=Haylen GPU Tests", "-storepass:env", "HAYLEN_KEY_PASSWORD"],
                env=environment,
            )
        signed = apk / AndroidGpuTests.APK
        self.context.process.run([self.sdk.build_tool("apksigner"), "sign", "--ks", key, "--ks-pass", "env:HAYLEN_KEY_PASSWORD", "--out", signed, aligned], env=environment)
        return signed

    def launch_command(self, serial: str, api: str | None, environment: Mapping[str, str], arguments: Sequence[str] = ()) -> list[object]:
        """The command that stops the test app if it runs, starts it again and waits for its activity, with the variables of the tests as the string array extra `environment` and the arguments of its program as the string array extra `arguments`, whose items `am` splits at the commas they do not escape."""
        variables = GpuTestResults.variables(environment)
        if api:
            variables[DesktopGpuTests.API_VARIABLE] = api
        items = [f"{name}={value}" for name, value in sorted(variables.items())]
        extras = [*AndroidGpuTests.string_array("environment", items), *AndroidGpuTests.string_array("arguments", arguments)]
        return self.bridge.command(serial, "shell", "am", "start", "-S", "-W", "-n", f"{AndroidGpuTests.APP}/android.app.NativeActivity", *extras)

    @staticmethod
    def string_array(name: str, items: Sequence[str]) -> list[str]:
        """The option of `am` that hands the items as a string array extra, or none without items."""
        joined = ",".join(item.replace(",", "\\,") for item in items)
        return ["--esa", name, shlex.quote(joined)] if joined else []

    def process_id(self, serial: str) -> str:
        """The id of the process of the test app on the device, or an empty text when it does not run."""
        return self.context.process.capture(self.bridge.command(serial, "shell", f"pidof {AndroidGpuTests.APP} || true")).strip()

    def follow(self, serial: str) -> None:
        """Prints the output of the test app from the log of the device while it runs and returns once its process ends, with the lines that the log took after the last one it printed."""
        process = self.process_id(serial)
        if not process:
            return
        log = [str(part) for part in self.log_command(serial, process)]
        printed: list[str] = []
        reader = self.context.process.spawn(log, errors=Child.Errors.DISCARDED)
        follower = threading.Thread(target=self.forward, args=(reader.output, printed), daemon=True)
        follower.start()
        deadline = self.context.clock.monotonic() + AndroidGpuTests.RUN_SECONDS
        try:
            while self.process_id(serial) == process:
                if self.context.clock.monotonic() > deadline:
                    raise BuildError(f"The GPU tests did not end on the device within {AndroidGpuTests.RUN_SECONDS // 60} minutes. {AndroidGpuTests.last_test(printed)}")
                self.context.clock.sleep(1)
        finally:
            reader.stop(AndroidGpuTests.STOP_SECONDS)
            follower.join(AndroidGpuTests.STOP_SECONDS)
        dumped = self.context.process.capture([*log[:4], "-d", *log[4:]]).splitlines()
        lines = [line for line in dumped if not line.startswith(AndroidGpuTests.LOG_BEGINNING)]
        for line in lines[len(printed) :]:
            self.context.terminal.verbatim(line)

    @staticmethod
    def last_test(printed: Sequence[str]) -> str:
        """The sentence that names the test that GoogleTest started last, which still ran when the time was over."""
        started = next((line for line in reversed(printed) if line.startswith(AndroidGpuTests.STARTED)), None)
        if started is None:
            return "No test started."
        return f'The test "{started.removeprefix(AndroidGpuTests.STARTED).strip()}" started last.'

    def log_command(self, serial: str, process: str) -> list[object]:
        """The command that reads the log of the process of the test app: what the tests print and what the engine logs."""
        return self.bridge.command(serial, "logcat", "-v", "raw", f"--pid={process}", "-s", f"{AndroidGpuTests.LOG_TAG}:I", f"{AndroidGpuTests.ENGINE_LOG_TAG}:I")

    def forward(self, lines: TextIO, printed: list[str]) -> None:
        for line in lines:
            if not line.startswith(AndroidGpuTests.LOG_BEGINNING):
                printed.append(line.rstrip("\n"))
                self.context.terminal.verbatim(printed[-1])

    def print_renderer(self, serial: str) -> None:
        """Prints the OpenGL ES renderer that the system of the device reports, so the results of a run name the driver they come from."""
        surfaces = self.context.process.capture(self.bridge.command(serial, "shell", "dumpsys", "SurfaceFlinger")).splitlines()
        renderer = next((line.strip() for line in surfaces if line.strip().startswith("GLES:")), None)
        if renderer:
            self.context.terminal.info(f'The device draws OpenGL ES through "{renderer.removeprefix("GLES:").strip()}".')

    def print_crash(self, serial: str) -> None:
        """Prints the crash log of the device when the test app crashed during the run, which names the signal and the native frames of the crash."""
        crash = self.context.process.capture(self.bridge.command(serial, "logcat", "-d", "-b", "crash")).splitlines()
        lines = [line for line in crash if not line.startswith(AndroidGpuTests.LOG_BEGINNING)]
        if not lines:
            return
        self.context.terminal.warning("The GPU test app crashed. The crash log of the device follows.")
        self.context.terminal.verbatim("\n".join(lines[-80:]))

    def copy_results(self, serial: str, output: Path) -> None:
        """Copies the results of the test app and the images of the scenes that differ into the tree through `run-as`, since the files of an app are its own. A run that wrote nothing, such as one that crashed first, leaves nothing to copy."""
        test = [str(part) for part in self.bridge.run_as(serial, "shell", AndroidGpuTests.APP, "test", "-d", f"files/{output.name}")]
        if self.context.process.attempt(test, seconds=AndroidGpuTests.COPY_SECONDS).code != 0:
            return
        # The command `exec-out` ends with the status 0 even when the command on the device fails, and hands its error text as the output.
        archive = self.context.process.attempt(self.bridge.run_as(serial, "exec-out", AndroidGpuTests.APP, "tar", "-c", "-C", "files", output.name), seconds=AndroidGpuTests.COPY_SECONDS)
        if archive.code != 0 or not archive.output:
            return
        with tarfile.open(fileobj=io.BytesIO(archive.output)) as files:
            files.extractall(output.parent, filter="data")
