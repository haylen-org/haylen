import re
from collections.abc import Callable, Mapping
from itertools import pairwise

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.tooling_context import ToolingContext
from haylen.engine.android_test_device import AndroidTestDevice
from haylen.engine.web_start_report import WebStartReport
from haylen.model.build_product import BuildProduct
from haylen.model.start_check_request import StartCheckRequest
from haylen.platforms.android.android_launcher import AndroidLauncher
from haylen.toolchains.android_debug_bridge import AndroidDebugBridge
from haylen.toolchains.android_sdk import AndroidSdk


class AndroidAppCheck:
    """Checks that an app starts on Android: the app builds for the ABI of the device that the request names, the only one connected or an emulator that the check starts without a window, through the build that the pipeline hands the backend, installs and starts from its launcher intent, while the check reads the log of the engine and the crashes of Java. The check fails when the process of the app ends, Java reports a crash, such as a native method that the library of the app lacks, the engine logs an error, such as the report of the error screen, or the app does not log the graphics API it draws through within `START_SECONDS`, and it passes once the app has run `SETTLE_SECONDS` after that line without any of those. It uninstalls the app, and shuts down an emulator that it started."""

    START_SECONDS = 180
    SETTLE_SECONDS = 10
    POLL_SECONDS = 1.0
    # A line of logcat in its "tag" format, with its level, its tag, which logcat pads, and its message.
    LINE = re.compile(r"([VDIWEF])/(\S+)\s*: (.*)")
    # The line that the engine logs once its GPU device started, with the name of its graphics API.
    DRAWS_THROUGH = re.compile(r'The app draws through "([^"]+)"\.')
    # The levels of logcat at which a line of the engine fails the check.
    FAILURES = ("E", "F")
    # The line of a crash of Java that names the process that crashed, which the exception follows.
    CRASHED = re.compile(r"Process: (\S+), PID: \d+")
    FILTERS = (f"{AndroidLauncher.LOG_TAG}:V", f"{AndroidLauncher.CRASH_TAG}:E", "*:S")

    def __init__(self, context: ToolingContext) -> None:
        self.context = context
        self.sdk = AndroidSdk(context.environment)
        self.bridge = AndroidDebugBridge(context, self.sdk)
        self.launcher = AndroidLauncher(context)

    def run(self, request: StartCheckRequest, build: Callable[[tuple[str, ...] | None], BuildProduct]) -> Mapping[str, object]:
        if request.graphics_api is not None:
            raise UnsupportedTargetError('An Android app draws through the first graphics API of its order that starts, so its start check takes no "--graphics-api".')
        if request.until_quit:
            raise UnsupportedTargetError('Android tells no one the status that an app quits with, so its start check takes no "--until-quit".')
        device = AndroidTestDevice(self.context, self.sdk, request.device)
        product = build((device.abi(),))
        package = product.prepared.product.app.identifier
        configuration = request.product.configuration.value

        with device as serial:
            name = self.bridge.name(serial)
            self.context.terminal.step(f'Installing the app on "{name}"')
            self.context.process.run(self.bridge.command(serial, "install", "-r", product.path))
            try:
                self.context.process.run(self.bridge.command(serial, "logcat", "-b", "all", "-c"))
                self.context.terminal.step(f'Starting "{package}" in the "{configuration}" configuration on "{name}"')
                self.launcher.start(serial, package, None, request.arguments, {})
                api = self.follow(serial, package)
            finally:
                self.bridge.uninstall(serial, package)
        self.context.terminal.success(f'The app "{package}" started on "{name}" and drew through "{api}" for {AndroidAppCheck.SETTLE_SECONDS} seconds without an error.')
        return {"app": str(request.product.app_folder), "target": request.product.target, "configuration": configuration, "device": name, "graphicsApi": api}

    def follow(self, serial: str, package: str) -> str:
        """Reads the log of the app until it settles after it logged its graphics API, and returns that API, or fails with the first reason of a start that went wrong and the last lines of the log."""
        deadline = self.context.clock.monotonic() + AndroidAppCheck.START_SECONDS
        settled: float | None = None
        while True:
            lines = self.context.process.capture(self.bridge.command(serial, "logcat", "-d", "-b", "main", "-b", "crash", "-v", "tag", *AndroidAppCheck.FILTERS)).splitlines()
            details = "\n".join(lines[-WebStartReport.LOG_LINES :])
            entries = [entry.groups() for entry in map(AndroidAppCheck.LINE.fullmatch, lines) if entry is not None]
            failure = next((message for level, tag, message in entries if tag == AndroidLauncher.LOG_TAG and level in AndroidAppCheck.FAILURES), None)
            failure = failure or AndroidAppCheck.crash([message for _, tag, message in entries if tag == AndroidLauncher.CRASH_TAG], package)
            if failure is not None:
                raise BuildError(f'The app "{package}" logged an error while it started: {failure} The last lines of its log follow.', details=details)
            if not self.launcher.pid(serial, package):
                raise BuildError(f'The app "{package}" stopped while it started. The last lines of its log follow.', details=details)

            drawn = next((found[1] for _, tag, message in entries if tag == AndroidLauncher.LOG_TAG and (found := AndroidAppCheck.DRAWS_THROUGH.search(message))), None)
            now = self.context.clock.monotonic()
            if drawn is not None and settled is None:
                settled = now + AndroidAppCheck.SETTLE_SECONDS
            if settled is not None and now >= settled:
                return drawn
            if settled is None and now > deadline:
                raise BuildError(
                    f'The app "{package}" did not log the graphics API it draws through within {AndroidAppCheck.START_SECONDS} seconds. The last lines of its log follow.', details=details
                )
            self.context.clock.sleep(AndroidAppCheck.POLL_SECONDS)

    @staticmethod
    def crash(lines: list[str], package: str) -> str | None:
        """The exception of the first crash of Java in a process of the app, or nothing when the log holds only the crashes of other apps of the device."""
        for line, exception in pairwise(lines):
            crashed = AndroidAppCheck.CRASHED.fullmatch(line)
            if crashed is not None and crashed[1].split(":")[0] == package:
                return exception
        return None
