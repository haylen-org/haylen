import argparse
import functools
import http.server
import json
import os
import threading
from unittest import mock

import pytest

from haylen.cli.command_session import CommandSession
from haylen.cli.commands.app_capture import AppCaptureCommand
from haylen.core.errors.development_error import DevelopmentError
from haylen.development.development_handler import DevelopmentHandler
from haylen.development.development_record import DevelopmentRecord
from haylen.development.local_server import LocalServer
from tests.development.development_fixture import DevelopmentFixture


class AppCaptureTest:
    class Site(http.server.SimpleHTTPRequestHandler):
        """Another server of the developer, which answers a request that it does not know with a page."""

        def log_message(self, *_: object) -> None:
            """Keeps the output of the test free of the requests."""

    @staticmethod
    def send(server: object, app: mock.Mock, written: dict, opcode: int, payload: bytes) -> bool:
        """Stands in for the connection of the app, which answers the capture request on a thread of its own."""
        message = json.loads(payload)
        threading.Thread(target=AppCaptureTest.answer, args=(server, app, written, message)).start()
        return True

    @staticmethod
    def answer(server: object, app: mock.Mock, written: dict, message: dict) -> None:
        server.receive(app, {"type": "consoleResult", "id": message["id"], "ok": True, "output": "Capturing the next frame."})
        server.receive(app, {"type": "report", "gpuCapture": written})

    def test_the_capture_reaches_the_run_through_the_record_of_its_server_and_its_token(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        server = fixture.server()
        written = {"ok": True, "path": "/captures/one.gputrace", "tool": "metalFrameCapture", "frames": 1}
        app = mock.Mock()
        app.send = functools.partial(AppCaptureTest.send, server, app, written)
        server.clients.append(app)
        listener = LocalServer(("127.0.0.1", 0), functools.partial(DevelopmentHandler, development=server))
        threading.Thread(target=listener.serve_forever, daemon=True).start()
        command = AppCaptureCommand()
        arguments = argparse.Namespace(app=str(fixture.folder), frames=1, port=None)
        session = CommandSession(fixture.context, structured=False)

        try:
            with pytest.raises(DevelopmentError, match="No run of the app"):
                command.run(arguments, session)

            port = listener.server_address[1]
            server.start("0.0.0.0", port, None)
            [record] = DevelopmentRecord.read_all(fixture.folder)
            if os.name == "posix":
                assert record.stat().st_mode & 0o777 == 0o600
            assert [run.address for run in DevelopmentRecord.running(fixture.folder)] == [f"http://127.0.0.1:{port}"]
            assert command.run(arguments, session) == {"results": [written]}
            assert 'The app wrote the GPU capture of 1 frame with "metalFrameCapture" to /captures/one.gputrace.' in fixture.output.getvalue()

            # A second run of the app, such as one on a device, has a record of its own.
            second = fixture.server()
            other = LocalServer(("127.0.0.1", 0), functools.partial(DevelopmentHandler, development=second))
            second.start("127.0.0.1", other.server_address[1], None)
            with pytest.raises(DevelopmentError, match=r"More than one run of the app .* Name the one that captures with"):
                command.run(arguments, session)
            assert command.run(argparse.Namespace(app=str(fixture.folder), frames=1, port=port), session) == {"results": [written]}
            second.close()
            other.server_close()
            assert command.run(arguments, session) == {"results": [written]}

            server.close()
            assert not record.exists()
            with pytest.raises(DevelopmentError, match="No run of the app"):
                command.run(arguments, session)
        finally:
            listener.shutdown()
            listener.server_close()

    def test_a_run_whose_port_another_server_took_has_ended(self, tmp_path, monkeypatch):
        fixture = DevelopmentFixture(tmp_path, monkeypatch)
        listener = LocalServer(("127.0.0.1", 0), functools.partial(AppCaptureTest.Site, directory=str(tmp_path)))
        threading.Thread(target=listener.serve_forever, daemon=True).start()
        DevelopmentRecord.write(fixture.folder, "killed", "127.0.0.1", listener.server_address[1], "token")
        try:
            with pytest.raises(DevelopmentError, match="does not answer, so its run has ended"):
                AppCaptureCommand().run(argparse.Namespace(app=str(fixture.folder), frames=1, port=None), CommandSession(fixture.context, structured=False))
        finally:
            listener.shutdown()
            listener.server_close()

    def test_a_number_of_frames_is_a_whole_number_of_at_least_one(self):
        assert AppCaptureCommand.frames("3") == 3
        for text in ("0", "-1", "two"):
            with pytest.raises(argparse.ArgumentTypeError, match="is no number of frames"):
                AppCaptureCommand.frames(text)
