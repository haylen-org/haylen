import io
import json
import socket

import pytest

from haylen.core.errors.development_error import DevelopmentError
from haylen.development.debug_message import DebugMessage
from haylen.development.debug_relay import DebugRelay
from haylen.model.package_layout import PackageLayout
from tests.development.development_fixture import DevelopmentFixture


class DebugRelayTest:
    class App:
        """An app connected to the development server, which keeps the messages of the debugger that the relay sends it."""

        def __init__(self) -> None:
            self.messages: list[dict] = []

        def send(self, opcode: int, payload: bytes) -> bool:
            self.messages.append(json.loads(payload)["message"])
            return True

    @staticmethod
    def broken(message: dict) -> None:
        """Stands in for the handling of a message of the editor that fails with a defect of the relay."""
        raise ValueError("A defect of the relay.")

    def test_messages_keep_their_framing_and_source_paths_turn_into_package_paths_and_back(self):
        message = {"seq": 1, "type": "request", "command": "setBreakpoints", "arguments": {"source": {"path": "/app/source/main.lua"}}}
        assert DebugMessage.read(io.BytesIO(DebugMessage.frame(message))) == message
        assert DebugMessage.read(io.BytesIO(b"Content-Length: 10\r\n\r\n{}")) is None

        frames = {"body": {"stackFrames": [{"source": {"name": "main.lua", "path": "source/main.lua"}}, {"name": "[C]"}]}}
        converted = DebugMessage.source_paths(frames, lambda path: "/app/" + path)
        assert converted["body"]["stackFrames"][0]["source"]["path"] == "/app/source/main.lua"
        assert converted["body"]["stackFrames"][1] == {"name": "[C]"}

    def test_the_relay_holds_requests_until_an_app_connects_and_configures_every_app_that_connects_later(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        relay = DebugRelay(PackageLayout.of(fixture.folder, {}, True), 0, fixture.context.terminal)
        relay.start()
        editor = socket.create_connection(("127.0.0.1", relay.port), timeout=5)
        stream = editor.makefile("rb")
        script = str(fixture.folder / "source" / "main.lua")

        try:
            editor.sendall(DebugMessage.frame({"seq": 1, "type": "request", "command": "initialize", "arguments": {}}))
            editor.sendall(DebugMessage.frame({"seq": 2, "type": "request", "command": "setBreakpoints", "arguments": {"source": {"path": script}, "breakpoints": [{"line": 3}]}}))
            DevelopmentFixture.wait(lambda: len(relay.pending) == 2)

            # The first app receives what the editor sent, with package paths, and its answers reach the editor with the paths of this machine.
            first = DebugRelayTest.App()
            relay.app_connected(first)
            assert [message["command"] for message in first.messages] == ["initialize", "setBreakpoints"]
            assert first.messages[1]["arguments"]["source"]["path"] == "source/main.lua"
            answer = {
                "seq": 1,
                "type": "response",
                "request_seq": 2,
                "success": True,
                "command": "setBreakpoints",
                "body": {"breakpoints": [{"verified": True, "source": {"path": "source/main.lua"}}]},
            }
            relay.from_app(first, {"seq": 1, "type": "response", "request_seq": 1, "success": True, "command": "initialize"})
            relay.from_app(first, answer)
            relay.from_app(first, {"seq": 2, "type": "event", "event": "initialized"})
            assert DebugMessage.read(stream)["command"] == "initialize"
            assert DebugMessage.read(stream)["body"]["breakpoints"][0]["source"]["path"] == script
            assert DebugMessage.read(stream)["event"] == "initialized"

            # An app that connects later, such as one that restarted, gets the configuration again, and the editor hears none of its answers to it.
            relay.app_left(first)
            second = DebugRelayTest.App()
            relay.app_connected(second)
            assert [message["command"] for message in second.messages] == ["initialize", "setBreakpoints"]
            assert all(message["seq"] > DebugRelay.REPLAY_SEQUENCE for message in second.messages)
            relay.from_app(second, {"seq": 1, "type": "response", "request_seq": second.messages[1]["seq"], "success": True, "command": "setBreakpoints"})
            relay.from_app(second, {"seq": 2, "type": "event", "event": "initialized"})
            relay.from_app(first, {"seq": 3, "type": "event", "event": "output", "body": {"output": "From an app that left."}})
            relay.from_app(second, {"seq": 3, "type": "event", "event": "stopped", "body": {"reason": "breakpoint"}})
            assert DebugMessage.read(stream)["event"] == "stopped"

            # A second editor waits for the first to leave, and an editor that leaves lets the app forget it.
            intruder = socket.create_connection(("127.0.0.1", relay.port), timeout=5)
            assert intruder.recv(1) == b""
            intruder.close()
            stream.close()
            editor.close()
            DevelopmentFixture.wait(lambda: second.messages[-1]["command"] == "disconnect")
            assert relay.configuration == {}
        finally:
            stream.close()
            editor.close()
            relay.close()

    def test_the_next_build_of_a_run_listens_on_the_port_of_the_debugger_again(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        relay = DebugRelay(fixture.layout, 0, fixture.context.terminal)
        relay.start()
        # The listener waits for an editor once it turned one away or took one.
        socket.create_connection(("127.0.0.1", relay.port), timeout=5).close()
        DevelopmentFixture.wait(lambda: "The editor left the debugger." in fixture.output.getvalue())
        relay.close()

        again = DebugRelay(fixture.layout, relay.port, fixture.context.terminal)
        assert again.port == relay.port
        again.close()

    def test_the_editor_hears_that_a_halted_app_left_and_goes_on_with_the_next_one(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        relay = DebugRelay(fixture.layout, 0, fixture.context.terminal)
        editor, connection = socket.socketpair()
        editor.settimeout(5)
        stream = editor.makefile("rb")
        relay.editor = connection
        try:
            first = DebugRelayTest.App()
            relay.app_connected(first)
            relay.from_editor({"seq": 1, "type": "request", "command": "initialize", "arguments": {}})
            relay.from_app(first, {"seq": 1, "type": "response", "request_seq": 1, "success": True, "command": "initialize"})
            relay.from_app(first, {"seq": 2, "type": "event", "event": "stopped", "body": {"reason": "breakpoint", "threadId": 1}})
            assert [DebugMessage.read(stream)["command"], DebugMessage.read(stream)["event"]] == ["initialize", "stopped"]
            relay.from_editor({"seq": 2, "type": "request", "command": "evaluate", "arguments": {"expression": "score"}})
            relay.from_editor({"seq": 3, "type": "request", "command": "setExceptionBreakpoints", "arguments": {"filters": []}})

            # The app that another one replaces goes on without the editor, which hears how its requests ended.
            second = DebugRelayTest.App()
            relay.app_connected(second)
            assert first.messages[-1]["command"] == "disconnect"
            failed = DebugMessage.read(stream)
            assert (failed["request_seq"], failed["success"], failed["message"]) == (2, False, "The app left before it answered.")
            assert DebugMessage.read(stream)["event"] == "continued"

            # The next app answers the request that configures the debugger, which the first one left without an answer.
            assert [message["command"] for message in second.messages] == ["initialize", "setExceptionBreakpoints"]
            relay.from_app(second, {"seq": 1, "type": "response", "request_seq": second.messages[1]["seq"], "success": True, "command": "setExceptionBreakpoints"})
            assert DebugMessage.read(stream)["request_seq"] == 3

            # An app that went on before it left has no halt to end.
            relay.from_app(second, {"seq": 2, "type": "event", "event": "stopped", "body": {"reason": "step", "threadId": 1}})
            relay.from_editor({"seq": 4, "type": "request", "command": "continue", "arguments": {"threadId": 1}})
            relay.from_app(second, {"seq": 3, "type": "response", "request_seq": 4, "success": True, "command": "continue"})
            relay.app_left(second)
            third = DebugRelayTest.App()
            relay.app_connected(third)
            relay.from_app(third, {"seq": 1, "type": "event", "event": "output", "body": {"output": "Ready."}})
            assert [DebugMessage.read(stream).get("event") for _ in range(3)] == ["stopped", None, "output"]
        finally:
            stream.close()
            editor.close()
            relay.close()

    def test_an_app_that_stops_before_it_answers_never_keeps_a_later_editor_waiting(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        relay = DebugRelay(PackageLayout.of(fixture.folder, {}, True), 0, fixture.context.terminal)
        first, connection = socket.socketpair()
        relay.editor = connection
        app = DebugRelayTest.App()
        relay.app_connected(app)
        relay.from_editor({"seq": 1, "type": "request", "command": "initialize", "arguments": {}})
        for _ in range(2):
            relay.app_left(app)
            app = DebugRelayTest.App()
            relay.app_connected(app)
        relay.forget(connection)
        relay.from_app(app, {"seq": 1, "type": "event", "event": "initialized"})
        first.close()

        second, connection = socket.socketpair()
        second.settimeout(5)
        relay.editor = connection
        try:
            relay.from_editor({"seq": 1, "type": "request", "command": "initialize", "arguments": {}})
            relay.from_app(app, {"seq": 2, "type": "event", "event": "initialized"})
            assert DebugMessage.read(second.makefile("rb"))["event"] == "initialized"
        finally:
            second.close()
            relay.close()

    def test_a_message_that_the_protocol_cannot_read_is_reported_and_a_failure_of_the_relay_is_never_an_editor_that_left(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        with pytest.raises(DevelopmentError, match='header "Content-Length" is "ten"'):
            DebugMessage.read(io.BytesIO(b"Content-Length: ten\r\n\r\n{}"))
        with pytest.raises(DevelopmentError, match="not a JSON object"):
            DebugMessage.read(io.BytesIO(DebugMessage.frame([])))

        relay = DebugRelay(PackageLayout.of(fixture.folder, {}, True), 0, fixture.context.terminal)
        try:
            editor, connection = socket.socketpair()
            relay.editor = connection
            editor.sendall(b"Content-Length: 2\r\n\r\n{]")
            editor.close()
            relay.read(connection)
            printed = fixture.output.getvalue()
            assert "The editor sent a message whose body is not JSON" in printed
            assert "The debugger closed the connection of the editor." in printed
            assert "The editor left the debugger." not in printed
            assert relay.editor is None

            monkeypatch.setattr(relay, "from_editor", DebugRelayTest.broken)
            editor, connection = socket.socketpair()
            relay.editor = connection
            editor.sendall(DebugMessage.frame({"seq": 1, "type": "request", "command": "threads"}))
            editor.close()
            with pytest.raises(ValueError, match="A defect of the relay"):
                relay.read(connection)
            assert "The editor left the debugger." not in fixture.output.getvalue()
            assert relay.editor is None
        finally:
            relay.close()
