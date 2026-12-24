import contextlib
import json
import socket
import threading
from pathlib import Path
from typing import BinaryIO

from haylen.core.errors.development_error import DevelopmentError
from haylen.core.terminal import Terminal
from haylen.development.debug_message import DebugMessage
from haylen.development.development_client import DevelopmentClient
from haylen.development.websocket import WebSocket
from haylen.model.package_layout import PackageLayout


class DebugRelay:
    """Carries the messages of the Debug Adapter Protocol between one editor, which attaches to a TCP port of this machine, and the app that connected last to the development server, whose engine runs the debugger. The paths of the editor become package paths, such as `source/main.lua`, and back. The relay keeps the requests that configure the debugger and sends them again to an app that connects later, such as one that restarted, answering none of them twice, and holds the requests of the editor while no app is connected. When the app that the editor debugs leaves, or another one takes its place, the relay tells the editor that its halt ended and which of its requests nobody answers any more."""

    # The requests that configure the debugger, which the relay sends again to an app that connects after them.
    CONFIGURATION = ("initialize", "attach", "setBreakpoints", "setExceptionBreakpoints", "configurationDone")
    # The requests whose answer says that a halted app goes on.
    RESUMING = ("continue", "next", "stepIn", "stepOut")
    # The sequence numbers of the requests that the relay sends again start here, so the answers of the app to them never reach the editor.
    REPLAY_SEQUENCE = 1 << 40

    def __init__(self, layout: PackageLayout, port: int, terminal: Terminal) -> None:
        self.layout = layout
        self.terminal = terminal
        try:
            self.listener = socket.create_server(("127.0.0.1", port))
        except OSError as error:
            raise DevelopmentError(f'The debugger cannot listen on port {port}: {error.strerror}. Stop what uses the port, or pick another one with "--debugger-port".') from error
        self.port = self.listener.getsockname()[1]
        self.lock = threading.Lock()
        self.editor: socket.socket | None = None
        self.app: DevelopmentClient | None = None
        self.configuration: dict[tuple[str, str | None], dict] = {}
        self.pending: list[dict] = []
        self.replayed = DebugRelay.REPLAY_SEQUENCE
        # The events "initialized" that the app still sends for the requests that the relay sent it again.
        self.silenced = 0
        # Whether the editor shows the app halted, and the requests of the editor that the app has not answered, by their sequence numbers.
        self.halted = False
        self.unanswered: dict[int, dict] = {}

    def start(self) -> None:
        threading.Thread(target=self.accept, daemon=True).start()

    def close(self) -> None:
        # Linux keeps the port of a listener that a thread waits on until that wait ends, which the shutdown does, while macOS and Windows end the wait with the close and refuse the shutdown of a listener.
        with contextlib.suppress(OSError):
            self.listener.shutdown(socket.SHUT_RDWR)
        self.listener.close()
        with self.lock:
            editor, self.editor = self.editor, None
        if editor is not None:
            editor.close()

    def accept(self) -> None:
        """Takes one editor at a time, and turns away another one while an editor is attached."""
        while True:
            try:
                connection, _ = self.listener.accept()
            except OSError:
                return
            with self.lock:
                busy = self.editor is not None
                if not busy:
                    self.editor = connection

            if busy:
                connection.close()
                self.terminal.warning(f"An editor tried to attach to port {self.port} while another one is attached, so it was turned away.")
                continue
            self.terminal.info(f"An editor attached to the debugger on port {self.port}.")
            threading.Thread(target=self.read, args=(connection,), daemon=True).start()

    def read(self, connection: socket.socket) -> None:
        """Hands every message of the editor to the app until the editor leaves or sends a message that the protocol cannot read, which it reports, and then lets the app forget the editor, as a request "disconnect" does. A failure of the relay itself reaches the log of the thread instead of reading as an editor that left."""
        stream = connection.makefile("rb")
        try:
            self.relay(stream)
        finally:
            self.forget(connection)

    def relay(self, stream: BinaryIO) -> None:
        while True:
            try:
                message = DebugMessage.read(stream)
            except OSError:
                message = None
            except DevelopmentError as error:
                self.terminal.error(f"{error.message} The debugger closed the connection of the editor.")
                return
            if message is None:
                self.terminal.info("The editor left the debugger.")
                return
            self.from_editor(message)

    def forget(self, connection: socket.socket) -> None:
        with self.lock:
            if self.editor is connection:
                self.editor = None
            self.configuration.clear()
            self.pending.clear()
            self.unanswered.clear()
            self.halted = False
            app = self.app
        if app is not None:
            self.send_app(app, self.replay_request("disconnect"))
        connection.close()

    def to_package(self, path: str) -> str:
        return self.layout.to_package(Path(path)) or path

    def to_editor(self, path: str) -> str:
        return path if Path(path).is_absolute() else str(self.layout.to_disk(path))

    def replay_request(self, command: str, arguments: dict | None = None) -> dict:
        self.replayed += 1
        return {"seq": self.replayed, "type": "request", "command": command, "arguments": arguments or {}}

    def from_editor(self, message: dict) -> None:
        converted = DebugMessage.source_paths(message, self.to_package)
        with self.lock:
            app = self.app
            if app is None:
                self.pending.append(converted)
                return
            self.hand_over(converted)
        self.send_app(app, converted)

    def hand_over(self, message: dict) -> None:
        """Keeps a message of the editor that goes to the app: a request until the app answers it, and one that configures the debugger also for the apps that connect later."""
        self.remember(message)
        if message.get("type") == "request":
            self.unanswered[message.get("seq")] = message

    def remember(self, message: dict) -> None:
        """Keeps a request that configures the debugger, the last one of its kind, and of the breakpoints the last one of each file."""
        command = message.get("command")
        if message.get("type") != "request" or command not in DebugRelay.CONFIGURATION:
            return
        path = message.get("arguments", {}).get("source", {}).get("path") if command == "setBreakpoints" else None
        self.configuration[(command, path)] = message

    def send_app(self, app: DevelopmentClient, message: dict) -> None:
        app.send(WebSocket.TEXT, json.dumps({"type": "debug", "message": message}).encode())

    def from_app(self, client: DevelopmentClient, message: object) -> None:
        """Hands a message of the app to the editor, except the answers to the requests the relay sent again and the event that their initialization sends."""
        if not isinstance(message, dict):
            return
        with self.lock:
            if client is not self.app:
                return
            if message.get("type") == "response" and message.get("request_seq", 0) > DebugRelay.REPLAY_SEQUENCE:
                return
            if message.get("type") == "event" and message.get("event") == "initialized" and self.silenced > 0:
                self.silenced -= 1
                return
            self.follow(message)
            if self.editor is None:
                return
            editor = self.editor

        converted = DebugMessage.source_paths(message, self.to_editor)
        with contextlib.suppress(OSError):
            editor.sendall(DebugMessage.frame(converted))

    def follow(self, message: dict) -> None:
        """Notes the halt that the app tells of or ends, and the request that it answers."""
        if message.get("type") == "response":
            self.unanswered.pop(message.get("request_seq"), None)
            if message.get("success") and message.get("command") in DebugRelay.RESUMING:
                self.halted = False
        elif message.get("event") in ("stopped", "continued"):
            self.halted = message["event"] == "stopped"

    def end_app(self) -> None:
        """Ends what the editor waits for from an app that it debugs no more. The next app gets and answers a request that configures the debugger, every other request fails, and a halt ends. The editor hears it before anything of the next app, so the caller holds the lock."""
        halted, self.halted = self.halted, False
        configuration = list(self.configuration.values())
        lost = [request for request in self.unanswered.values() if request not in configuration]
        self.unanswered = {number: request for number, request in self.unanswered.items() if request in configuration}
        if self.editor is None:
            return

        messages = [{"type": "response", "request_seq": request["seq"], "success": False, "command": request.get("command"), "message": "The app left before it answered."} for request in lost]
        if halted:
            messages.append({"type": "event", "event": "continued", "body": {"threadId": 1, "allThreadsContinued": True}})

        with contextlib.suppress(OSError):
            for message in messages:
                self.replayed += 1
                self.editor.sendall(DebugMessage.frame({"seq": self.replayed, **message}))

    def app_connected(self, client: DevelopmentClient) -> None:
        """Makes the app that connected last the one the editor debugs, sends it the configuration of the editor again and then what the editor sent while no app was connected. The app that it replaces forgets the editor, so it goes on when it halts."""
        with self.lock:
            replaced, self.app = self.app, client
            self.end_app()
            release = self.replay_request("disconnect") if replaced is not None and self.editor is not None else None
            # An app that left before it answered the configuration never sends the event that the relay would have kept from the editor.
            self.silenced = 0
            if self.editor is None:
                return

            unanswered = list(self.unanswered.values())
            replay = [request if request in unanswered else self.replay_request(request["command"], request.get("arguments")) for request in self.configuration.values()]
            self.silenced = sum(1 for request in replay if request["command"] == "initialize" and request not in unanswered)
            pending, self.pending = self.pending, []
            for message in pending:
                self.hand_over(message)

        if release is not None:
            self.send_app(replaced, release)
        for message in [*replay, *pending]:
            self.send_app(client, message)

    def app_left(self, client: DevelopmentClient) -> None:
        with self.lock:
            if self.app is client:
                self.app = None
                self.end_app()
