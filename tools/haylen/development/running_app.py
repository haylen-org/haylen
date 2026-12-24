import dataclasses
import functools
import threading
from collections.abc import Callable, Mapping, Sequence
from pathlib import Path

from haylen.content.content_tool import ContentTool
from haylen.content.model_tool import ModelTool
from haylen.core.child import Child
from haylen.core.errors.development_error import DevelopmentError
from haylen.core.tooling_context import ToolingContext
from haylen.development.development_address import DevelopmentAddress
from haylen.development.development_handler import DevelopmentHandler
from haylen.development.development_reach import DevelopmentReach
from haylen.development.development_server import DevelopmentServer
from haylen.development.local_server import LocalServer
from haylen.development.run_session import RunSession
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.pipeline.tool_assets import ToolAssets


class RunningApp:
    """A built app that a backend runs from `PlatformBackend.run` on this machine, a simulator, an emulator or a device, outside a browser. The backend installs and starts the app and follows its log while it runs, and this class brings what every target shares: the summary and the keys of the terminal and, in development, the development server that the app connects to with hot reload of the app and its plugins, the developer console, GPU captures and the debugger of an editor. The backend tells how its app reaches this machine, since only it knows, and this class never names a platform.

    Use it as a context manager. In development, entering it starts the server on the port of the launch, the debugger relay on the debugger port and the record that `haylen app capture` reads, and leaving it stops all of them. A failure or a signal inside the block also stops the process that the run follows. Without development, such as for a release, it starts nothing and offers only the keys that need no server.

    ```python
    with RunningApp(self.context, product, launch, DevelopmentReach.LOOPBACK, package) as run:
        run.show("This Mac, in the player")
        run.follow([player, *run.arguments, package, *run.launch_arguments])
    ```
    """

    def __init__(self, context: ToolingContext, product: BuildProduct, launch: LaunchRequest, reach: DevelopmentReach, shipped: Path, peer: str | None = None) -> None:
        """Takes the built product, the launch that `app run` asks for, how the app reaches this machine, with the address of the device on its tunnel for `DevelopmentReach.TUNNEL`, and the package folder as the build ships it, whose files the server compares the saved files with, so the app catches up on what changed since the build."""
        # A run that plays beside another prints into the terminal that the launch names for it.
        self.context = dataclasses.replace(context, terminal=launch.terminal) if launch.terminal is not None else context
        self.product = product
        self.launch = launch
        self.reach = reach
        self.peer = peer
        self.shipped = shipped
        self.development: DevelopmentServer | None = None
        self.listener: LocalServer | None = None
        self.host = DevelopmentAddress.LOOPBACK
        self.session = RunSession(self.context, attended=launch.terminal is None)

    def __enter__(self) -> RunningApp:
        if not self.launch.development:
            return self

        resolved = self.product.prepared.product
        address = DevelopmentAddress.of(self.reach, self.launch.host, self.peer)
        self.host = address.reached
        development = DevelopmentServer(
            self.context,
            resolved.package,
            DevelopmentServer.folder_manifest(self.shipped),
            ContentTool(self.context, resolved.content_tool),
            ModelTool(self.context, resolved.model_tool),
            resolved.primary.sdk,
            ToolAssets(self.context, resolved),
            resolved.primary.development_environment(),
        )
        handler = functools.partial(DevelopmentHandler, development=development)
        try:
            listener = LocalServer((address.listen, self.launch.port), handler)
        except OSError as error:
            raise DevelopmentError(
                f'The development server cannot listen on port {self.launch.port} of "{address.listen}": {error.strerror}. Stop what uses the port, or pick another one with "--port".'
            ) from error

        port = listener.server_address[1]
        threading.Thread(target=listener.serve_forever, daemon=True).start()
        try:
            # Only an app that runs Lua has a debugger, of its Lua.
            development.start(address.listen, port, self.launch.debugger_port if resolved.app.serves_debugger else None, recorded=self.launch.terminal is None)
        except DevelopmentError:
            listener.shutdown()
            listener.server_close()
            raise

        self.development = development
        self.listener = listener
        self.session = RunSession(self.context, development, address.websocket(port, development.token), attended=self.launch.terminal is None)
        if self.launch.follow_native is not None:
            self.launch.follow_native(self.session.quit, development.stopped)
        return self

    def __exit__(self, failure: type[BaseException] | None, *_: object) -> None:
        self.session.end(failure is not None)
        if self.development is not None:
            self.development.close()
        if self.listener is not None:
            self.listener.shutdown()
            self.listener.server_close()

    @property
    def developing(self) -> bool:
        """Whether the app plays in development, connected to the development server of the run."""
        return self.development is not None

    @property
    def environment(self) -> dict[str, str]:
        """The variables that the `developmentEnvironment` contributions of the plugins give the process of the app in development, which the backend adds to its own, or none without development."""
        return self.development.environment if self.development is not None else {}

    @property
    def address(self) -> str | None:
        """The WebSocket address of the development server as the app reaches it, which a backend hands to an app that takes no command line, such as in an extra of an Android intent."""
        return self.session.address

    @property
    def arguments(self) -> list[str]:
        """The arguments that connect the app to the development server on its command line, or none without development."""
        return self.session.arguments

    @property
    def app_arguments(self) -> tuple[str, ...]:
        """The launch arguments of the app, which it reads as `haylen.launchArguments`, with the address of the server that plays beside it when one does, for a backend whose app takes no command line."""
        return self.launch.arguments_at(self.host)

    @property
    def launch_arguments(self) -> list[str]:
        """The launch arguments of the app that follow "--" at the end of its command line, or none without them."""
        return ["--", *self.app_arguments] if self.app_arguments else []

    @property
    def ports(self) -> tuple[int, ...]:
        """The ports of this machine that the app reaches: the one of the development server and the one of the server that plays beside it, which a backend forwards to an emulator or a device that reaches this machine through its loopback address."""
        return tuple(port for port in (self.port, self.launch.server_port) if port is not None)

    @property
    def port(self) -> int | None:
        """The port that the development server listens on, or nothing without development."""
        return self.listener.server_address[1] if self.listener is not None else None

    @property
    def process(self) -> Child | None:
        """The process that the run follows, for a stop that signals it."""
        return self.session.process

    @property
    def quitting(self) -> threading.Event:
        """Set once the developer quits or the run ends, for a backend that watches its app on the side, such as whether its process still runs."""
        return self.session.quitting

    def rows(self, device: str) -> list[tuple[str, str]]:
        """The summary of the running app: its name and identifier, the device it runs on, its configuration and, in development, how its files reach it and where an editor attaches its debugger."""
        resolved = self.product.prepared.product
        configuration = f'"{resolved.configuration.value}", with the engine in "{resolved.request.engine_configuration.value}"'
        rows = [("App", f'{resolved.app.name} ("{resolved.app.identifier}")'), ("Device", device), ("Configuration", configuration)]
        if self.development is not None:
            rows.append(("Hot reload", "Every file saved in the app reloads in it"))
        if self.development is not None and self.development.debugger is not None:
            rows.append(("Debugger", f"Attach an editor to port {self.development.debugger.port} of this machine"))
        server = self.launch.server_address(self.host)
        if server is not None:
            rows.append(("Server", f'Plays beside the app, which reaches it at "{server}"'))
        return rows

    def show(self, device: str, stop: Callable[[], None] | None = None) -> None:
        """Prints the summary of the app on the device, as the backend names it, and the keys, and takes the keys from then on. The key "q" calls the stop of the backend, such as one that ends the app on a simulator, or else ends the process that the run follows."""
        self.session.show(self.rows(device), stop)

    def follow(
        self,
        command: Sequence[object],
        *,
        cwd: Path | None = None,
        line: Callable[[str], str | None] | None = None,
        environment: Mapping[str, str] | None = None,
    ) -> None:
        """Starts the process that runs the app, or that relays its log, and streams its output above the line of the console until it ends. The function of the line rewrites each line or leaves it out by returning nothing, and the variables of the environment add to those of the command. A process that fails is a `BuildError`, unless the developer quit."""
        self.session.follow(command, cwd=cwd, line=line, environment=environment)

    def quit(self) -> None:
        self.session.quit()
