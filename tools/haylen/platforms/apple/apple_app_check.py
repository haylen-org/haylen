import threading
from collections import deque
from collections.abc import Callable, Mapping
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.core.tooling_context import ToolingContext
from haylen.model.build_product import BuildProduct
from haylen.model.start_check_request import StartCheckRequest
from haylen.platforms.apple.app_bundle import AppBundle


class AppleAppCheck:
    """Checks that an app quits on this Mac in every way a person quits it, as a macOS or a Mac Catalyst app. The app builds for the processor of this Mac, through the build that the pipeline hands the backend, and starts once for each way. Once its window shows and the app ran `SETTLE_SECONDS` more, the check closes the window with its close button, or quits the app with the quit event that the Dock and logging out send. The process must then end with the status 0 within `QUIT_SECONDS`. The check fails when the process ends before it is asked to, ends with another status or a crash, or keeps running, and it stops a process that it left running. It reaches the window through the accessibility of macOS, which the app that runs the check, such as the terminal, needs in Privacy & Security. Its waits take their time from the clock of the context, and `start` starts the process of the app with the launch arguments of the request as a `Run`."""

    TARGETS = ("macos", "catalyst")
    # Each way of quitting, with how the steps and the failures of the check name it.
    WAYS: ClassVar[dict[str, str]] = {"closeButton": "closing its window with the close button", "quitEvent": "quitting it as the Dock does"}
    START_SECONDS = 120
    SETTLE_SECONDS = 3
    QUIT_SECONDS = 10
    POLL_SECONDS = 0.5
    # The bound of each script that reaches the windows of the app.
    ASK_SECONDS = 30
    LOG_LINES = 40
    # The scripts take the process identifier of the app as their argument. System Events reaches the windows of any app through its accessibility, and `NSRunningApplication` sends the quit event of the Dock, which needs no scripting of the app.
    # System Events knows the process only once it registered with the window server, and until then the app counts no window.
    COUNT_WINDOWS = (
        "on run argv",
        'tell application "System Events"',
        "set found to processes whose unix id is (item 1 of argv as integer)",
        "if found is {} then return 0",
        "return count windows of (item 1 of found)",
        "end tell",
        "end run",
    )
    CLOSE_WINDOW = (
        "on run argv",
        'tell application "System Events" to click (first button of window 1 of (first process whose unix id is (item 1 of argv as integer)) whose subrole is "AXCloseButton")',
        "end run",
    )
    QUIT_EVENT = 'ObjC.import("AppKit"); function run(argv) { return $.NSRunningApplication.runningApplicationWithProcessIdentifier(Number(argv[0])).terminate; }'

    def __init__(self, context: ToolingContext, start: Callable[[Path, tuple[str, ...]], AppleAppCheck.Run]) -> None:
        self.context = context
        self.clock = context.clock
        self.start = start

    def run(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        target = request.product.target
        if target not in AppleAppCheck.TARGETS:
            raise UnsupportedTargetError(f'The start check of Apple platforms quits an app of this Mac, so it takes "--target macos" or "catalyst", not "{target}".')
        if Host.system() != "macos":
            raise UnsupportedTargetError(f'The quit check of a Mac app runs on a Mac, and this machine runs "{Host.system()}".')
        if request.device is not None:
            raise UnsupportedTargetError(f'The start check of "{target}" runs on this Mac, so it takes no "--device".')
        if request.graphics_api is not None:
            raise UnsupportedTargetError(f'A Mac app draws through Metal, so the start check of "{target}" takes no "--graphics-api".')
        if request.until_quit:
            raise UnsupportedTargetError(f'The start check of "{target}" quits the app itself in every way a person quits it, so it takes no "--until-quit".')

        product = build(None)
        bundle = AppBundle(self.context, product.path, True)
        name = product.prepared.product.app.name
        for way, description in AppleAppCheck.WAYS.items():
            self.context.terminal.step(f'Starting "{name}" and {description}')
            self.check(bundle.executable, way, request.arguments)
        self.context.terminal.success(f'The app "{name}" ended with the status 0 on "{target}" after each way of quitting it.')
        configuration = request.product.configuration.value
        return {"app": str(request.product.app_folder), "target": target, "configuration": configuration, "ways": list(AppleAppCheck.WAYS)}

    class Run:
        """The process of one start of the app with the last lines of its output, which a failure shows. The status of `poll` and `wait` is `None` while the process runs, and negative for the signal that stopped it."""

        # How long the output of an app that ended takes to reach the check at most.
        DRAIN_SECONDS = 1.0

        def __init__(self, process: Process, executable: Path, arguments: tuple[str, ...] = ()) -> None:
            self.output: deque[str] = deque(maxlen=AppleAppCheck.LOG_LINES)
            self.process = process.spawn([executable, *(["--", *arguments] if arguments else [])])
            self.pid = self.process.pid
            self.reader = threading.Thread(target=self.keep, daemon=True)
            self.reader.start()

        def keep(self) -> None:
            for line in self.process.output:
                self.output.append(line.rstrip("\n"))

        def poll(self) -> int | None:
            return self.process.poll()

        def wait(self, seconds: float) -> int | None:
            """Waits for the process to end for `seconds` at most."""
            return self.process.wait(seconds)

        def failed(self, reason: str) -> BuildError:
            """The failure with the reason and the last lines of the log of the app, all of them once the app ended."""
            if self.process.poll() is not None:
                self.reader.join(AppleAppCheck.Run.DRAIN_SECONDS)
            return BuildError(f"{reason} The last lines of its log follow.", details="\n".join(self.output))

        def stop(self) -> None:
            self.process.kill()
            self.process.wait(AppleAppCheck.QUIT_SECONDS)

    def check(self, executable: Path, way: str, arguments: tuple[str, ...] = ()) -> None:
        """Starts the app with its launch arguments, quits it in the way that `way` names once its window showed and it settled, and fails unless its process ends with the status 0. A process that is left running ends with the check."""
        run = self.start(executable, arguments)
        try:
            self.quit(run, way)
        finally:
            run.stop()

    def quit(self, run: Run, way: str) -> None:
        description = AppleAppCheck.WAYS[way]
        self.wait_for_window(run)
        self.clock.sleep(AppleAppCheck.SETTLE_SECONDS)
        if run.poll() is not None:
            raise run.failed("The app stopped before the check quit it.")

        pid = str(run.pid)
        if way == "closeButton":
            self.ask(run, ["osascript", *AppleAppCheck.lines(AppleAppCheck.CLOSE_WINDOW), pid])
        else:
            self.ask(run, ["osascript", "-l", "JavaScript", "-e", AppleAppCheck.QUIT_EVENT, pid])

        status = run.wait(AppleAppCheck.QUIT_SECONDS)
        if status is None:
            raise run.failed(f"The process of the app kept running {AppleAppCheck.QUIT_SECONDS} seconds after {description}.")
        if status < 0:
            raise run.failed(f"The app was stopped by the signal {-status} after {description}.")
        if status != 0:
            raise run.failed(f"The app ended with the status {status} after {description}.")

    def wait_for_window(self, run: Run) -> None:
        deadline = self.clock.monotonic() + AppleAppCheck.START_SECONDS
        while True:
            if run.poll() is not None:
                raise run.failed("The app stopped while it started.")
            windows = self.ask(run, ["osascript", *AppleAppCheck.lines(AppleAppCheck.COUNT_WINDOWS), str(run.pid)])
            if int(windows or "0") > 0:
                return
            if self.clock.monotonic() > deadline:
                raise run.failed(f"The app showed no window within {AppleAppCheck.START_SECONDS} seconds.")
            self.clock.sleep(AppleAppCheck.POLL_SECONDS)

    def ask(self, run: Run, command: list[str]) -> str:
        """Runs a script about the app and returns what it printed. A script that fails while the app still runs shows that macOS does not let the check reach the windows of the app."""
        answer = self.context.process.attempt(command, seconds=AppleAppCheck.ASK_SECONDS)
        if answer.code == 0:
            return answer.text.strip()
        if run.poll() is not None:
            raise run.failed("The app stopped before the check quit it.")
        raise BuildError(
            'The check cannot reach the windows of the app, because macOS does not allow it. Allow the app that runs the check, such as the terminal, in "Accessibility" of "Privacy & Security" in System Settings.'
        )

    @staticmethod
    def lines(script: tuple[str, ...]) -> list[str]:
        """The options of `osascript` that hand it a script one line after the other."""
        return [part for line in script for part in ("-e", line)]
