import contextlib
import dataclasses
import hashlib
import threading
from collections.abc import Callable

from haylen.core.errors.file_access_error import FileAccessError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.repository import Repository
from haylen.development.development_server import DevelopmentServer
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.model.operation import Operation
from haylen.model.product_request import ProductRequest
from haylen.model.resolved_product import ResolvedProduct
from haylen.model.verification_report import VerificationReport
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.product_inputs import ProductInputs
from haylen.pipeline.report_printer import ReportPrinter


class RunBuilds:
    """The builds of the app that `haylen app run` plays: the first one, and in development one more each time a native file of the app changes while it runs, a file that a build compiles or packs into its native parts, such as those of the folders of its plugins besides what the development server reloads or runs itself, its C++ sources and its native libraries. The app that runs goes on while the next build is made, in the other one of two folders that the builds take in turn, so no build replaces a file that the running app holds. A build that passes stops the app, and the command starts the new one, while a build that fails shows why, and the next save of a native file builds again."""

    # The app and the server that plays beside it build from the same files, whose imports they share, so one of them builds at a time.
    BUILDING = threading.Lock()

    def __init__(self, pipeline: AppPipeline, request: ProductRequest) -> None:
        self.pipeline = pipeline
        self.terminal = pipeline.context.terminal
        self.request = request
        # The product of the last build, whose native files the watch compares with the stamp that they had before that build, so a file saved while the app builds counts as changed.
        self.resolved: ResolvedProduct | None = None
        self.stamp = ""
        # The build that waits for the command to play it, with its verification.
        self.built: tuple[BuildProduct, VerificationReport] | None = None

    @staticmethod
    def digest(product: ResolvedProduct) -> str:
        """Hashes the name, the size and the time of the last change of every native file of the product, which changes when such a file is saved."""
        hashed = hashlib.sha256()
        for name, path in sorted(ProductInputs.native(product).items()):
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                hashed.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()

    def build(self, request: ProductRequest) -> tuple[BuildProduct, VerificationReport]:
        """Prepares, builds and verifies the app, and fails with why it cannot."""
        with RunBuilds.BUILDING:
            resolved = self.pipeline.resolve(request, build_sdk=True)
            self.pipeline.require(resolved, Operation.RUN)
            self.resolved = resolved
            self.stamp = RunBuilds.digest(resolved)
            product = self.pipeline.build(self.pipeline.prepare(resolved))
            report = self.pipeline.verify(product)
        ReportPrinter.verification(report, self.terminal, f"`{Repository.shown(product.path)}`")
        return product, report

    def play(self, product: BuildProduct, report: VerificationReport, launch: LaunchRequest) -> tuple[BuildProduct, VerificationReport]:
        """Launches the first build and then each build that a change of a native file made while the app ran, for which the run before it stopped, and returns the build that played last once the app ends."""
        while True:
            self.terminal.step(f'Launching "{product.prepared.product.app.name}" on "{self.request.target}"')
            self.pipeline.run(product, launch)
            built = self.take()
            if built is None:
                return product, report
            product, report = built

    def take(self) -> tuple[BuildProduct, VerificationReport] | None:
        """The build that was made while the app ran and that the command plays next, or nothing when the run ended without one."""
        built, self.built = self.built, None
        return built

    def follow(self, stop: Callable[[], None], stopped: threading.Event) -> None:
        """Watches the native files of a run that started, with the function that stops the run and the event that ends the watch, which the development server sets when it closes."""
        threading.Thread(target=self.watch, args=(stop, stopped), daemon=True).start()

    def watch(self, stop: Callable[[], None], stopped: threading.Event) -> None:
        while not stopped.wait(DevelopmentServer.WATCH_SECONDS):
            current = RunBuilds.digest(self.resolved)
            if current == self.stamp:
                continue
            # A file that an editor still writes builds once it stays the same for a moment.
            self.pipeline.context.clock.sleep(DevelopmentServer.SETTLE_SECONDS)
            if RunBuilds.digest(self.resolved) == current and self.rebuild(stopped):
                stop()
                return

    def rebuild(self, stopped: threading.Event) -> bool:
        """Builds the app again beside the one that runs, and tells whether a build waits for the command. A run that ended meanwhile takes no build and hears of no failure, such as the one of a tool that Ctrl+C stopped."""
        self.stamp = RunBuilds.digest(self.resolved)
        self.terminal.step("A native part of the app changed, so the app builds again while it runs")
        request = dataclasses.replace(self.request, spare=not self.request.spare)
        try:
            built = self.build(request)
        except (HaylenError, OSError) as error:
            if not stopped.is_set():
                # A file that another program holds, such as an editor on Windows, stops this build alone, so the watch goes on.
                failure = FileAccessError.of(error) if isinstance(error, OSError) else error
                self.terminal.error(failure.message, failure.details)
                self.terminal.info("The app goes on as it runs, and the next save of a native file builds it again.")
            return False
        if stopped.is_set():
            return False
        self.request = request
        self.built = built
        return True
