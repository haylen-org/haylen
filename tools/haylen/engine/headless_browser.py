import contextlib
import os
import signal
import subprocess
import tempfile
import time
from collections.abc import Sequence
from pathlib import Path
from typing import IO

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.folders import Folders
from haylen.core.host import Host
from haylen.core.tooling_context import ToolingContext
from haylen.toolchains.chrome import Chrome


class HeadlessBrowser:
    """A headless Chrome of its own with a profile that goes away with it, whose debugging protocol the drivers of the web checks and the GPU tests of the web talk to. The browser picks the port of the protocol itself and names it in the file `DevToolsActivePort` of its profile, so no other program takes the port between its choice and the start. The browser runs in a process group of its own, so the profile goes away only once the browser and every helper process it started have ended. The tooling asks the browser alone to end, as the system asks a program that quits, and the browser ends its helpers itself. A request to every process of the group ends the helpers under the browser, which then takes seconds to end and starts a crash dump of itself, and the debugger that the dump attaches can leave the browser stopped for good."""

    # A browser whose files are in memory starts within a second. Its first start on a machine reads the browser from the disk page by page, which took from under a second to more than 30 seconds on the runners of continuous integration, so the jobs there read the browser in one pass before their first page, as the action `.github/actions/browser` describes.
    START_SECONDS = 30
    # The browser and the helpers that write its profile end within this time of the request to end, and a browser that has not ended by then is killed with every helper, and the check fails.
    EXIT_SECONDS = 30
    # A driver of the browser bounds each command of the debugging protocol and each step that it follows, so it ends within this time, after the seconds of its page where it takes them.
    DRIVER_SECONDS = 900
    # The browser writes the port of its debugging protocol and the path of its target into this file of its profile once it listens on the port.
    ACTIVE_PORT = "DevToolsActivePort"
    # The lines of the output of a browser that did not start, or whose page failed, which the error shows.
    OUTPUT_LINES = 20
    # The flags that keep the browser from downloading and running what Chrome fetches in the background, such as the models of its optimization guide, whose inference takes the processor from the pages under check and opens a WebGPU device of its own.
    NO_BACKGROUND_WORK = ("--disable-background-networking", "--disable-component-update", "--disable-features=OptimizationHints,OptimizationGuideModelDownloading")
    # Chrome draws WebGL2 through SwiftShader on a machine without a GPU only for a browser that opts in with this flag, and a page in a browser without it finds neither WebGPU nor WebGL2 there, so its app cannot start. Every browser of the tooling opts in.
    SOFTWARE_WEBGL = "--enable-unsafe-swiftshader"
    # The flags that make WebGPU draw through SwiftShader too, so the pages that need WebGPU start on a machine without a GPU for it.
    SOFTWARE_GPU = ("--enable-unsafe-webgpu", "--use-angle=swiftshader")
    # The flag that makes the SwiftShader that ships with Chrome the Vulkan driver of its compositor and of WebGPU.
    SWIFTSHADER_VULKAN = "--use-vulkan=swiftshader"
    # Chrome on Linux presents a WebGPU canvas only while it composites through Vulkan, so ANGLE and the compositor run on the Vulkan of SwiftShader there. The flag "--disable-vulkan-surface" stays out, since headless Chrome then leaves a WebGPU canvas out of every frame of the page after the first.
    LINUX_SOFTWARE_GPU = ("--enable-unsafe-webgpu", "--use-angle=vulkan", SWIFTSHADER_VULKAN, "--enable-features=Vulkan")
    # The manifest of the SwiftShader Vulkan driver that ships next to the executable of Chrome.
    SWIFTSHADER_DRIVER = "vk_swiftshader_icd.json"
    # The variable of the Vulkan loader that names the only drivers it loads.
    VULKAN_DRIVERS = "VK_DRIVER_FILES"

    @staticmethod
    def software_gpu() -> tuple[str, ...]:
        """The flags that make WebGPU draw through SwiftShader on this machine, next to the WebGL2 of SwiftShader that every browser of the tooling has."""
        return HeadlessBrowser.LINUX_SOFTWARE_GPU if Host.system() == "linux" else HeadlessBrowser.SOFTWARE_GPU

    def __init__(self, context: ToolingContext, arguments: Sequence[str], purpose: str) -> None:
        self.context = context
        self.arguments = list(arguments)
        self.purpose = purpose
        self.process: subprocess.Popen | None = None
        self.profile: Path | None = None
        self.output: IO[bytes] | None = None
        self.last_lines = ""

    def __enter__(self) -> int:
        """Starts the browser and returns the port of its debugging protocol once it listens on it."""
        chrome = Chrome.require(self.context.environment)
        variables = self.environment(chrome)
        self.profile = Path(tempfile.mkdtemp())
        self.output = tempfile.TemporaryFile()
        command = [
            chrome,
            "--headless=new",
            "--remote-debugging-port=0",
            f"--user-data-dir={self.profile}",
            "--no-first-run",
            *HeadlessBrowser.NO_BACKGROUND_WORK,
            HeadlessBrowser.SOFTWARE_WEBGL,
            *self.arguments,
            "about:blank",
        ]
        self.process = subprocess.Popen(command, env=variables, stdout=self.output, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            return self.wait_until_it_listens(self.process, self.profile / HeadlessBrowser.ACTIVE_PORT)
        except BaseException:
            self.__exit__()
            raise

    def environment(self, chrome: Path) -> dict[str, str]:
        """The environment of the browser. The flag "--use-vulkan=swiftshader" points only the compositor and WebGPU at the SwiftShader of Chrome, while the Vulkan back end of ANGLE loads the Vulkan drivers of the system, so on a machine without one the GPU process of Chrome fails to start and the GPU process that Chrome starts instead takes the device of every page that presents WebGPU away. So the Vulkan loader of a browser on SwiftShader loads only the SwiftShader of Chrome, and ANGLE runs on it too."""
        variables = dict(self.context.environment)
        if HeadlessBrowser.SWIFTSHADER_VULKAN not in self.arguments:
            return variables

        driver = chrome.resolve().parent / HeadlessBrowser.SWIFTSHADER_DRIVER
        if not driver.is_file():
            raise MissingToolchainError(
                f'The Chrome of `{chrome}` has no SwiftShader Vulkan driver "{HeadlessBrowser.SWIFTSHADER_DRIVER}" next to it, which the checks of the web draw through on Linux. Install Google Chrome, or name a Chrome that has it with "{Chrome.VARIABLE}".'
            )
        variables[HeadlessBrowser.VULKAN_DRIVERS] = str(driver)
        return variables

    def wait_until_it_listens(self, process: subprocess.Popen, active_port: Path) -> int:
        """Returns the port that the browser listens on, and fails at once when the browser ends before it listens."""
        deadline = time.monotonic() + HeadlessBrowser.START_SECONDS
        while True:
            port = HeadlessBrowser.read_port(active_port)
            if port is not None:
                return port

            code = process.poll()
            if code is not None:
                raise self.failure(f"The headless browser of {self.purpose} ended with the code {code} before it listened for its driver.")
            if time.monotonic() > deadline:
                raise self.failure(f"The headless browser of {self.purpose} did not start within {HeadlessBrowser.START_SECONDS} seconds.")
            time.sleep(0.05)

    @staticmethod
    def read_port(active_port: Path) -> int | None:
        """The port that the first line of the file names, once the browser wrote the file with its second line, the path of its target."""
        try:
            lines = active_port.read_text(encoding="utf-8").splitlines()
        except FileNotFoundError:
            return None
        if len(lines) < 2:
            return None
        return int(lines[0])

    def failure(self, sentence: str) -> BuildError:
        """The error of a start that failed, with the last lines of the output of the browser when it wrote any."""
        output = self.read_last_lines()
        if not output:
            return BuildError(f"{sentence} It wrote no output.")
        return BuildError(f"{sentence} The last lines of its output follow.", details=output)

    def read_last_lines(self) -> str:
        """The last lines that the browser and its helper processes wrote, once they ended, or an empty text when they wrote none."""
        self.output.seek(0)
        lines = self.output.read().decode("utf-8", errors="replace").splitlines()
        return "\n".join(lines[-HeadlessBrowser.OUTPUT_LINES :])

    def __exit__(self, *_: object) -> None:
        """Ends the browser and keeps the last lines of its output in `last_lines`, which tell what its GPU process reported when a page failed."""
        try:
            if self.process is not None:
                process = self.process
                self.process = None
                self.end_process_tree(process)
        finally:
            if self.profile is not None:
                Folders.remove(self.profile)
                self.profile = None
            if self.output is not None:
                self.last_lines = self.read_last_lines()
                self.output.close()
                self.output = None

    def end_process_tree(self, process: subprocess.Popen) -> None:
        """Asks the browser to end, and returns once none of the processes it started is left. On Windows the processes are the tree of the browser, which "taskkill" ends as a whole. A browser or a helper that is still running `EXIT_SECONDS` after the request to end is killed with every process of the browser, and fails with the last lines of its output."""
        if Host.system() == "windows":
            if process.poll() is None:
                self.context.process.run(["taskkill", "/PID", str(process.pid), "/T", "/F"])
            try:
                process.wait(HeadlessBrowser.EXIT_SECONDS)
            except subprocess.TimeoutExpired as error:
                raise self.lingered() from error
            return

        with contextlib.suppress(ProcessLookupError):
            process.send_signal(signal.SIGTERM)
        deadline = time.monotonic() + HeadlessBrowser.EXIT_SECONDS
        try:
            process.wait(HeadlessBrowser.EXIT_SECONDS)
        except subprocess.TimeoutExpired as error:
            self.kill_group(process)
            raise self.lingered() from error

        while True:
            try:
                os.killpg(process.pid, 0)
            except ProcessLookupError:
                return
            except PermissionError:
                # The kernel of macOS answers a group whose processes all ended and wait for their parent to collect them with EPERM instead of ESRCH.
                if Host.system() != "macos":
                    raise
                return
            if time.monotonic() > deadline:
                self.kill_group(process)
                raise self.lingered()
            time.sleep(0.1)

    @staticmethod
    def kill_group(process: subprocess.Popen) -> None:
        """Kills every process of the group of the browser, which a signal of the kind ends at once, and collects the browser."""
        with contextlib.suppress(ProcessLookupError):
            os.killpg(process.pid, signal.SIGKILL)
        process.wait()

    def lingered(self) -> BuildError:
        return self.failure(f"The processes of the headless browser of {self.purpose} were still running {HeadlessBrowser.EXIT_SECONDS} seconds after the request to end, so they were killed.")
