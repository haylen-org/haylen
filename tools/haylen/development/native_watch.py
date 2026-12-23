import contextlib
import hashlib
import threading
from collections.abc import Callable

from haylen.development.development_server import DevelopmentServer
from haylen.model.resolved_product import ResolvedProduct
from haylen.pipeline.product_inputs import ProductInputs


class NativeWatch:
    """Watches the files that a build compiles or packs into the native parts of an app during a run in development, the folders of its plugins besides what the development server reloads or runs itself, its C++ sources and its native libraries. Once one changes, it sets the event of the restart of the launch and stops the run, so `haylen app run` builds the app again and starts it with its development session."""

    def __init__(self, product: ResolvedProduct, restart: threading.Event, stop: Callable[[], None], stopped: threading.Event) -> None:
        """Takes the product of the run, the event of its restart, the function that stops the run and the event that ends the watch, which the development server sets when it closes."""
        self.product = product
        self.restart = restart
        self.stop = stop
        self.stopped = stopped

    def start(self, seen: str) -> None:
        """Watches from the stamp that the native files had before the build that the run plays."""
        threading.Thread(target=self.watch, args=(seen,), daemon=True).start()

    @staticmethod
    def digest(product: ResolvedProduct) -> str:
        """Hashes the name, the size and the time of the last change of every native file of the product, which changes when such a file is saved."""
        hashed = hashlib.sha256()
        for name, path in sorted(ProductInputs.native(product).items()):
            with contextlib.suppress(FileNotFoundError):
                status = path.stat()
                hashed.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\0".encode())
        return hashed.hexdigest()

    def watch(self, seen: str) -> None:
        while not self.stopped.wait(DevelopmentServer.WATCH_SECONDS):
            if NativeWatch.digest(self.product) != seen:
                self.restart.set()
                self.stop()
                return
