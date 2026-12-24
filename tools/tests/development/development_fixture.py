import io
import json
import os
import socket
import threading
import time
from collections.abc import Callable, Mapping
from pathlib import Path
from types import MappingProxyType
from typing import ClassVar

import pytest

from haylen.content.model_tool import ModelTool
from haylen.core.clock import Clock
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext
from haylen.development.development_server import DevelopmentServer
from haylen.model.app_manifest import AppManifest
from haylen.model.build_product import BuildProduct
from haylen.model.launch_request import LaunchRequest
from haylen.model.package_layout import PackageLayout
from haylen.model.preparation_state import PreparationState
from haylen.model.prepared_project import PreparedProject
from haylen.model.product_folders import ProductFolders
from tests.content.recording_content_tool import RecordingContentTool
from tests.support.tooling_fixture import ToolingFixture


class DevelopmentFixture:
    """An app in a temporary folder with Lua modules and content, the context of the tooling with a terminal that prints into a text, the layout of its package and the hashes of its files as they ship. The build folder of the apps moves into the temporary folder, so the record of a run never reaches the build folder of the checkout."""

    # How long a test waits for what another thread or a process does.
    WAIT_SECONDS = 5
    HELLO_KEY = "dGhlIHNhbXBsZSBub25jZQ=="
    # The files of code that an app of Lua names as it says hello.
    RULES: ClassVar[list[dict[str, str]]] = [{"folder": "", "extension": ".lua"}]

    def __init__(self, folder: Path, monkeypatch: pytest.MonkeyPatch, environment: Mapping[str, str] | None = None) -> None:
        monkeypatch.setattr(Repository, "APPS", folder / "apps")
        self.tooling = ToolingFixture(folder)
        self.scratch = folder
        self.folder = self.tooling.app({}).resolve()
        self.write("source/level.lua", "return {}", later=False)
        self.write("content/data.json", "{}", later=False)
        self.output = io.StringIO()
        terminal = Terminal(self.output, self.output, environment or {}, folder / "logs" / "test.log")
        clock = Clock()
        self.context = ToolingContext(terminal, Process(terminal, clock), clock, 1, dict(os.environ))
        self.layout = PackageLayout.of(self.folder, {}, True)
        self.manifest = DevelopmentServer.hash_files(self.layout.files())

    def write(self, path: str, text: str, later: bool = True) -> Path:
        """Writes a file of the app, by default with a time later than any scan saw, as a save of the developer has."""
        file = self.folder / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(text, encoding="utf-8")
        if later:
            DevelopmentFixture.later(file)
        return file

    @staticmethod
    def later(file: Path) -> None:
        """Moves the time of a file seconds ahead, so a scan sees it changed even within the resolution of the clock of the file system."""
        status = file.stat()
        os.utime(file, ns=(status.st_atime_ns, status.st_mtime_ns + 5_000_000_000))

    def add_environment(self, variables: dict[str, str]) -> None:
        """Gives the app a plugin whose `developmentEnvironment` contribution holds the variables."""
        manifest = json.loads((self.folder / AppManifest.FILE).read_text(encoding="utf-8"))
        (self.folder / AppManifest.FILE).write_text(json.dumps({**manifest, "plugins": {"kit": {}}}), encoding="utf-8")
        self.tooling.plugin(self.folder, "kit", {"contributions": [{"type": "developmentEnvironment", "platforms": ["fake"], **variables}]})

    def server(self) -> DevelopmentServer:
        """A server that knows the rules of an app of Lua already, as after its hello."""
        server = self.new_server()
        server.take_rules({"rules": DevelopmentFixture.RULES})
        return server

    def new_server(self) -> DevelopmentServer:
        """A server that no app said hello to yet."""
        return DevelopmentServer(self.context, self.layout, self.manifest, RecordingContentTool(self.context), ModelTool(self.context, Path("haylen-model")))

    def product(self, configuration: str = "Debug") -> BuildProduct:
        """A built product of the app for the fake backend, as `app run` hands it to a backend."""
        if not self.tooling.sdks:
            self.tooling.sdk()
        resolved = self.tooling.resolve(self.folder, configuration=configuration)
        state = PreparationState("", "fake", "", "", "", None, "", "", MappingProxyType({}))
        folders = ProductFolders(self.scratch / "product")
        prepared = PreparedProject(resolved, folders, folders.project, "fake", state, False)
        return BuildProduct(prepared=prepared, path=folders.products / "app", kind="app", components=(), auxiliary=())

    @staticmethod
    def launch(development: bool, port: int = 0, follow_native: Callable[[Callable[[], None], threading.Event], None] | None = None) -> LaunchRequest:
        return LaunchRequest(device=None, development=development, host="127.0.0.1", port=port, debugger_port=0, options={}, follow_native=follow_native)

    @staticmethod
    def free_port() -> int:
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            return probe.getsockname()[1]

    @staticmethod
    def wait(condition: Callable[[], bool]) -> None:
        deadline = time.monotonic() + DevelopmentFixture.WAIT_SECONDS
        while not condition():
            assert time.monotonic() < deadline, "The condition did not hold in time."
            time.sleep(0.01)

    @staticmethod
    def masked(opcode: int, payload: bytes) -> bytes:
        """A frame as an app sends it, masked and shorter than 126 bytes."""
        mask = bytes([9, 8, 7, 6])
        return bytes([0x80 | opcode, 0x80 | len(payload)]) + mask + bytes(byte ^ mask[index % 4] for index, byte in enumerate(payload))

    @staticmethod
    def connect(port: int, token: str) -> tuple[socket.socket, io.BufferedReader, str]:
        """Opens the WebSocket of the development path as an app does, and returns the socket, its stream after the headers and the status line of the answer."""
        connection = socket.create_connection(("127.0.0.1", port), timeout=5)
        request = (
            f"GET {DevelopmentServer.PATH}?token={token} HTTP/1.1\r\nHost: localhost\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
            f"Sec-WebSocket-Key: {DevelopmentFixture.HELLO_KEY}\r\nSec-WebSocket-Version: 13\r\n\r\n"
        )
        connection.sendall(request.encode())
        stream = connection.makefile("rb")
        status = stream.readline().decode()
        while stream.readline() not in (b"\r\n", b""):
            pass
        return connection, stream, status

    @staticmethod
    def hello(session: str, revision: int) -> bytes:
        return json.dumps({"type": "hello", "session": session, "revision": revision, "rules": DevelopmentFixture.RULES}).encode()
